#!/usr/bin/env python3
# tlink.py -- the TapeOS linker (roadmap 77).
#
# Links TOSOBJ modules (objasm.py / bin2obj.py) into one flat
# binary: places each module's segment, resolves PUBLIC symbols
# across modules, and applies the relocations the object
# assembler recorded.  The output image spans the lowest placed
# address to the highest, gaps zero-filled -- the same image
# semantics as the flat assembler's output, so a linked build
# can be compared byte-for-byte with the conventional one.
#
# Layout is given on the command line, in order:
#   --base ADDR   set the packing pointer
#   --at ADDR f   place module f at ADDR
#   f             a BASE (absolute) module goes to its own base;
#                 a REL module goes to the packing pointer, which
#                 then advances past it (an absolute module placed
#                 at or above the pointer advances it too)
#
# Usage:
#   tlink.py --out out.bin [--map map.txt] [--sym sym.txt]
#              [--base ADDR] [--at ADDR mod.obj]... mod.obj...
#
# Relocation semantics: for REL off TYPE SYM ADDEND the linker
# computes V = value(SYM) + ADDEND and writes A16 (16-bit little
# endian), H8 (high byte) or L8 (low byte) at the module's placed
# base + off.  The pseudo-symbol @SEG names the module's own
# placed base.  The linker also defines __end (the first
# address past the highest placed module) unless a module
# defines it; the C library heap starts there.  See
# OBJECT.md for the format.

import sys


class LinkError(Exception):
    pass


def parse_num(text):
    text = text.strip()
    neg = text.startswith("-")
    if neg:
        text = text[1:]
    v = int(text, 16) if text.lower().startswith("0x") else \
        int(text, 10)
    return -v if neg else v


class Module:
    def __init__(self, path, text=None):
        self.path = path
        self._text = text
        self.name = None
        self.base = None          # None = REL
        self.data = bytearray()
        self.symbols = {}         # name -> (value, kind)
        self.externs = []
        self.relocs = []          # (off, type, sym, addend)
        self.placed = None
        self._parse()

    def _parse(self):
        seen_end = False
        lines = (self._text.splitlines(True)
                 if self._text is not None else
                 open(self.path, encoding="utf-8"))
        for lineno, raw in enumerate(lines, 1):
            line = raw.strip()
            if not line:
                continue
            parts = line.split()
            head = parts[0]
            if head == "TOSOBJ":
                if parts != ["TOSOBJ", "1"]:
                    raise LinkError("%s:%d: unsupported object "
                                    "version" % (self.path, lineno))
            elif head == "MODULE":
                self.name = parts[1]
            elif head == "BASE":
                self.base = None if parts[1] == "REL" else \
                    parse_num(parts[1])
            elif head == "SIZE":
                self.size = parse_num(parts[1])
            elif head == "DATA":
                self.data.extend(bytes.fromhex(parts[1]))
            elif head == "SYM":
                self.symbols[parts[1]] = (parse_num(parts[2]),
                                          parts[3])
            elif head == "EXT":
                self.externs.append(parts[1])
            elif head == "REL":
                self.relocs.append((parse_num(parts[1]), parts[2],
                                    parts[3], parse_num(parts[4])))
            elif head == "END":
                seen_end = True
            else:
                raise LinkError("%s:%d: unknown line: %s"
                                % (self.path, lineno, line))
        if not seen_end or self.name is None:
            raise LinkError("%s: truncated object" % self.path)
        if len(self.data) != self.size:
            raise LinkError("%s: DATA is %d bytes, SIZE says %d"
                            % (self.path, len(self.data), self.size))


def link(modules, placements):
    """placements: {id(module): address}.  Returns (image dict,
    globals dict)."""
    image = {}
    owner = {}
    for mod in modules:
        addr = placements[id(mod)]
        mod.placed = addr
        for i, b in enumerate(mod.data):
            a = addr + i
            if a in image:
                raise LinkError(
                    "modules %s and %s overlap at 0x%x"
                    % (owner[a], mod.name, a))
            image[a] = b
            owner[a] = mod.name
    globals_ = {}
    for mod in modules:
        for name, (val, kind) in mod.symbols.items():
            if kind == "PUB":
                if name in globals_:
                    raise LinkError("duplicate public symbol %s"
                                    % name)
                globals_[name] = mod.placed + val
            elif kind == "ABS":
                if name in globals_:
                    raise LinkError("duplicate public symbol %s"
                                    % name)
                globals_[name] = val

    if "__end" not in globals_:
        ends = [placements[id(mod)] + len(mod.data)
                for mod in modules if mod.data]
        globals_["__end"] = max(ends) if ends else max(
            placements[id(mod)] for mod in modules)

    def resolve(mod, sym):
        if sym == "@SEG":
            return mod.placed
        if sym in mod.symbols:
            val, kind = mod.symbols[sym]
            return val if kind == "ABS" else mod.placed + val
        if sym in globals_:
            return globals_[sym]
        raise LinkError("module %s: undefined symbol %s"
                        % (mod.name, sym))

    for mod in modules:
        for sym in mod.externs:
            resolve(mod, sym)
        for off, typ, sym, addend in mod.relocs:
            v = resolve(mod, sym) + addend
            a = mod.placed + off
            if typ == "A16":
                image[a] = v & 0xFF
                image[a + 1] = (v >> 8) & 0xFF
            elif typ == "H8":
                image[a] = (v >> 8) & 0xFF
            elif typ == "L8":
                image[a] = v & 0xFF
            else:
                raise LinkError("unknown relocation type %s" % typ)
    return image, globals_


# TOSAR 1 archives (the .a form, docs/programs/sar.md):
#   TOSAR 1
#   MEMBER <name> <size>
#   <size bytes of TOSOBJ 1 text>
#   ...
#   END
# An archive operand contributes only the members that
# define a currently-undefined symbol (the UNIX ar rule);
# the archive is rescanned until a pass pulls nothing, so
# member order inside one archive does not matter.  Plain
# object operands are always included whole.
def read_archive(path):
    """-> [(member name, member text)] or None if the file
    is not a TOSAR 1 archive."""
    data = open(path, "rb").read()
    if not data.startswith(b"TOSAR "):
        return None
    lines = data.split(b"\n", 1)
    if lines[0].strip() != b"TOSAR 1" or len(lines) < 2:
        raise LinkError("%s: unsupported archive version"
                        % path)
    rest = lines[1]
    members = []
    while True:
        if rest.startswith(b"END"):
            tail = rest[3:].strip(b"\r\n")
            if tail:
                raise LinkError("%s: junk after END" % path)
            return members
        head, sep, rest = rest.partition(b"\n")
        parts = head.strip().split()
        if len(parts) != 3 or parts[0] != b"MEMBER":
            raise LinkError("%s: bad archive member header"
                            % path)
        name = parts[1].decode("utf-8", "replace")
        try:
            size = int(parts[2])
        except ValueError:
            raise LinkError("%s: bad member size" % path)
        if size < 0 or size > len(rest):
            raise LinkError("%s: member %s truncated"
                            % (path, name))
        body, rest = rest[:size], rest[size:]
        members.append((name,
                        body.decode("utf-8", "replace")))


def module_refs(mod):
    refs = set(mod.externs)
    for _off, _typ, sym, _add in mod.relocs:
        if sym != "@SEG" and sym not in mod.symbols:
            refs.add(sym)
    return refs


def module_defs(mod):
    return {name for name, (_v, kind) in mod.symbols.items()
            if kind in ("PUB", "ABS")}


def main(argv):
    out = None
    map_path = None
    sym_path = None
    jobs = []            # (path, at-or-None) in order
    base = None
    i = 1
    pending_at = None
    while i < len(argv):
        a = argv[i]
        if a == "--out" and i + 1 < len(argv):
            out = argv[i + 1]; i += 2
        elif a == "--map" and i + 1 < len(argv):
            map_path = argv[i + 1]; i += 2
        elif a == "--sym" and i + 1 < len(argv):
            sym_path = argv[i + 1]; i += 2
        elif a == "--base" and i + 1 < len(argv):
            base = parse_num(argv[i + 1]); i += 2
        elif a == "--at" and i + 1 < len(argv):
            pending_at = parse_num(argv[i + 1]); i += 2
        else:
            jobs.append((a, pending_at, base))
            pending_at = None
            base = None
            i += 1
    if out is None or not jobs:
        sys.stderr.write(__doc__)
        return 2
    try:
        modules = []
        placements = {}
        pointer = None
        defined = set()
        undefined = set()

        def add_module(mod, at, bs):
            nonlocal pointer
            modules.append(mod)
            if bs is not None:
                pointer = bs
            if at is not None:
                if mod.base is not None and at != mod.base:
                    raise LinkError(
                        "%s: absolute module (base 0x%x) placed "
                        "at 0x%x" % (mod.path, mod.base, at))
                addr = at
            elif mod.base is not None:
                addr = mod.base
            elif pointer is not None:
                addr = pointer
            else:
                raise LinkError("%s: relocatable module with no "
                                "placement (use --base/--at)"
                                % mod.path)
            placements[id(mod)] = addr
            if pointer is None or addr >= pointer:
                pointer = addr + len(mod.data)
            defined.update(module_defs(mod))
            undefined.update(module_refs(mod))
            undefined.difference_update(defined)

        for path, at, bs in jobs:
            members = read_archive(path)
            if members is None:
                add_module(Module(path), at, bs)
                continue
            if at is not None:
                raise LinkError(
                    "%s: --at cannot place an archive" % path)
            cands = [(name, Module("%s(%s)" % (path, name),
                                   text))
                     for name, text in members]
            pulled = [False] * len(cands)
            while True:
                progress = False
                for k, (_name, mod) in enumerate(cands):
                    if pulled[k]:
                        continue
                    if module_defs(mod) & undefined:
                        pulled[k] = True
                        progress = True
                        add_module(mod, None, bs)
                        bs = None
                if not progress:
                    break
        if not modules:
            raise LinkError("no modules included")
        image, globals_ = link(modules, placements)
    except LinkError as e:
        sys.stderr.write("tlink: %s\n" % e)
        return 1
    lo, hi = min(image), max(image)
    blob = bytes(image.get(a, 0) for a in range(lo, hi + 1))
    with open(out, "wb") as f:
        f.write(blob)
    if map_path:
        with open(map_path, "w", encoding="utf-8") as f:
            for mod in modules:
                f.write("%-16s 0x%04x..0x%04x  %d bytes  %s\n"
                        % (mod.name, mod.placed,
                           mod.placed + len(mod.data) - 1,
                           len(mod.data), mod.path))
    if sym_path:
        with open(sym_path, "w", encoding="utf-8") as f:
            f.write("; tlink symbol file for %s\n" % out)
            for name in sorted(globals_):
                f.write("%s = 0x%04x\n" % (name, globals_[name]))
            for mod in modules:
                for name in sorted(mod.symbols):
                    val, kind = mod.symbols[name]
                    if kind == "PUB":
                        continue
                    v = val if kind == "ABS" else mod.placed + val
                    f.write("%s.%s = 0x%04x\n" % (mod.name, name, v))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
