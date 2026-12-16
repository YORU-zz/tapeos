#!/usr/bin/env python3
# toslink.py -- the TapeOS linker (roadmap 77).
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
#   toslink.py --out out.bin [--map map.txt] [--sym sym.txt]
#              [--base ADDR] [--at ADDR mod.obj]... mod.obj...
#
# Relocation semantics: for REL off TYPE SYM ADDEND the linker
# computes V = value(SYM) + ADDEND and writes A16 (16-bit little
# endian), H8 (high byte) or L8 (low byte) at the module's placed
# base + off.  The pseudo-symbol @SEG names the module's own
# placed base.  See OBJECT.md for the format.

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
    def __init__(self, path):
        self.path = path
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
        for lineno, raw in enumerate(
                open(self.path, encoding="utf-8"), 1):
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
        for path, at, bs in jobs:
            mod = Module(path)
            modules.append(mod)
            if bs is not None:
                pointer = bs
            if at is not None:
                if mod.base is not None and at != mod.base:
                    raise LinkError(
                        "%s: absolute module (base 0x%x) placed "
                        "at 0x%x" % (path, mod.base, at))
                addr = at
            elif mod.base is not None:
                addr = mod.base
            elif pointer is not None:
                addr = pointer
            else:
                raise LinkError("%s: relocatable module with no "
                                "placement (use --base/--at)" % path)
            placements[id(mod)] = addr
            if pointer is None or addr >= pointer:
                pointer = addr + len(mod.data)
        image, globals_ = link(modules, placements)
    except LinkError as e:
        sys.stderr.write("toslink: %s\n" % e)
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
            f.write("; toslink symbol file for %s\n" % out)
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
