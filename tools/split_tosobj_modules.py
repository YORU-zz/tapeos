#!/usr/bin/env python3
"""split_tosobj_modules.py - split a pasmo Z80 program into
NEWASM TOSOBJ modules for on-machine self-rebuild.

Stage-3 self-build (q-20261222-061338-197), TLINK side.
The engine is program-independent (the NEWASM side can reuse
it with its own boundary table); only --src/--bounds/--prefix
are per-program data.

What it does
------------
1. Flatten `include "..."` recursively (paths relative to
   --root, the tapeos tree) and evaluate the pasmo conditionals
   that actually occur in these sources:
       IF [NOT] DEFINED name / ELSE / ENDIF
   (DEFINED = an EQU or label defined earlier in the flattened
   stream, matching pasmo for the include guards / optional
   bodies in fs1prog.inc and arglib.inc).  Any other IF form is
   a hard error, never a guess.
2. Evaluate every EQU.  All EQU in scope are numeric (possibly
   derived from earlier EQU); the name is then expanded to a
   decimal literal at every use site, so EQU names never enter
   NEWASM's symbol arena.  An EQU referencing a label is a hard
   error (it would need @SEG+addend handling; none occur in
   TLINK - see RESULT.md matrix).
3. Drop ORG (TOSOBJ modules are relocatable; TLINK BASE 4000
   places the first module at the original seat).  The entry
   `jp lk_main` at offset 0 of module 0 is preserved.
4. Partition the flattened stream contiguously at the given
   boundary labels.  Modules must be linked in the generated
   order: TLINK packs BASE REL modules sequentially with no
   alignment, so fall-through and data adjacency across a
   boundary are preserved byte-for-byte, and no boundary jump
   is inserted (the TLINK image has only 48 bytes of headroom
   before DIRBUF at 0x6100, so inserted bytes are budgeted).
   Comment/blank lines immediately above a boundary label move
   with it (routine headers stay with their routine).
5. Cross-module references: EXT in the referencing module,
   PUB in the defining module (only labels actually referenced
   from another module become PUB).  Original label spellings
   are kept.
6. Cross-module JR -> JP (same condition), cross-module DJNZ
   -> DJNZ to a local trampoline `JP ext` placed after the
   first unconditional RET/JP in the module (DEC B / JP NZ
   would clobber flags; the trampoline preserves them exactly).
   Same-module JR/DJNZ are untouched.
7. Validate the TOSOBJ/TLINK/NEWASM limits and the expression
   forms NEWASM can relocate:
     - modules <= 12, PUB total <= 320
     - defined labels per module <= 256 and
       defined + EXT <= 256 (conservative TLINK local cap)
     - arena estimate sum(len(name)+7) over defined + EXT
       (+ trampolines) <= 4352 (NEWASM shared pool; TOSOBJ
       relocation records do not use the pool)
     - a label reference must be `label`, `label +/- const`,
       `label / 256` (H8) or `label % 256` (L8); label-label
       arithmetic must stay inside one module; a bare label in
       a DB (byte) context is rejected (NEWASM requires the
       explicit /256 or %256 form)
     - a label starting with a register-pair name (de/hl/bc/
       sp/af/ix/iy) used as a bare immediate operand is
       rejected: NEWASM's operand parser reads the register
       first (ld hl, def_count -> BAD OPERAND, measured
       2026-12-24; (def_count) / call / jp / dw forms are
       fine).  Pass --rename def_count=cnt_def to rename such
       a label in the generated modules only.
     - unknown identifiers are rejected (mnemonic / register /
       condition whitelist), so a missed reference cannot slip
       through silently
     - output line length <= 159 (NEWASM MAXLINE)

Usage (TLINK):
  split_tosobj_modules.py --root ~/workspace/ourobo-ros/tapeos \
      --src src/tlink.z80 --outdir modules --prefix TLK \
      --bounds reopen_scan,read_line,lk_pointer
  split_tosobj_modules.py --selftest
"""

import argparse
import json
import os
import re
import sys
import tempfile

ARENA_BUDGET = 4352
MAX_MODULES = 12
MAX_PUB = 320
MAX_SYMS = 256
MAX_LINE = 159

MNEMONICS = set("""adc add and bit call ccf cp cpd cpdr cpi cpir cpl
daa dec di djnz ei ex exx halt im in inc ind indr ini inir jp jr
ld ldd lddr ldi ldir neg nop or otdr otir out outd outi pop push
res ret reti retn rl rla rlc rlca rld rr rra rrc rrca rrd rst
sbc scf set sla sra srl sub xor
db dw ds equ org end include if else endif tosobj ext pub reloc
defined""".split())
REGISTERS = set("""a b c d e h l i r af bc de hl sp ix iy
ixh ixl iyh iyl""".split())
CONDS = set("nz z nc c po pe p m".split())
KEYWORDS = MNEMONICS | REGISTERS | CONDS

IDENT_RE = re.compile(r"(?<![0-9A-Za-z_])([A-Za-z_][A-Za-z0-9_]*)")
LABEL_RE = re.compile(r"^([A-Za-z_][A-Za-z0-9_]*):\s*(.*)$")
EQU_RE = re.compile(r"^([A-Za-z_][A-Za-z0-9_]*)\s+equ\b\s*(.*)$", re.I)
INCLUDE_RE = re.compile(r'\s*include\s+"([^"]+)"', re.I)
IF_RE = re.compile(r"if\s+(not\s+)?defined\s+([A-Za-z_][A-Za-z0-9_]*)$", re.I)


class SplitError(Exception):
    pass


def split_comment(line):
    """(code, comment) split at ';' outside quotes."""
    q = None
    for i, ch in enumerate(line):
        if q:
            if ch == q:
                q = None
        elif ch in "\"'":
            q = ch
        elif ch == ";":
            return line[:i], line[i:]
    return line, ""


def blank_strings(code):
    return re.sub(r'"[^"]*"|\'[^\']*\'', '""', code)


# ---------------------------------------------------------------
# flattening + conditionals

def flatten(root, src):
    """Return list of dicts {path, lineno, text} with includes
    inlined and IF DEFINED conditionals evaluated.  `defined`
    accumulates EQU/label names in stream order, as pasmo sees
    them (an include guard therefore works)."""
    defined = set()
    out = []

    def walk(path, stack):
        if path in stack:
            raise SplitError("include cycle: " + " -> ".join(stack + [path]))
        full = os.path.join(root, path)
        with open(full, encoding="utf-8", errors="replace") as f:
            raw_lines = f.read().splitlines()
        # conditional stack entries: [parent_active, cond_true, seen_else]
        conds = []
        active = True
        for lineno, text in enumerate(raw_lines, 1):
            code, _ = split_comment(text)
            s = code.strip()
            m = IF_RE.match(s)
            if m or re.match(r"(?i)if\b", s):
                if not m:
                    raise SplitError(
                        f"{path}:{lineno}: unsupported IF form: {s!r}")
                cond = m.group(2).lower() in defined
                if m.group(1):
                    cond = not cond
                conds.append([active, cond, False])
                active = active and cond
                continue
            if re.match(r"(?i)else$", s):
                if not conds or conds[-1][2]:
                    raise SplitError(f"{path}:{lineno}: stray ELSE")
                conds[-1][2] = True
                active = conds[-1][0] and not conds[-1][1]
                continue
            if re.match(r"(?i)endif$", s):
                if not conds:
                    raise SplitError(f"{path}:{lineno}: stray ENDIF")
                active = conds.pop()[0]
                continue
            if not active:
                continue
            m = INCLUDE_RE.match(text)
            if m:
                walk(m.group(1), stack + [path])
                continue
            out.append({"path": path, "lineno": lineno, "text": text})
            m = LABEL_RE.match(code) or EQU_RE.match(code.strip())
            if m:
                defined.add(m.group(1).lower())
        if conds:
            raise SplitError(f"{path}: unterminated IF")

    walk(src, [])
    return out


# ---------------------------------------------------------------
# EQU evaluation (numeric only)

NUM_RE = re.compile(r"""
    \s*(?:
      (?P<hex0x>0[xX][0-9A-Fa-f]+)
    | (?P<hexh>[0-9][0-9A-Fa-f]*[hH])
    | (?P<binb>[01]+[bB])
    | (?P<dec>[0-9]+)
    | (?P<char>'(?:\\.|[^'])')
    | (?P<ident>[A-Za-z_][A-Za-z0-9_]*)
    | (?P<op>[+\-*/%()])
    )""", re.X)


def eval_equ_expr(expr, equs, where):
    toks = []
    pos = 0
    expr = expr.strip()
    while pos < len(expr):
        m = NUM_RE.match(expr, pos)
        if not m or m.end() == pos:
            raise SplitError(f"{where}: cannot parse EQU expr {expr!r}")
        pos = m.end()
        if m.group("hex0x"):
            toks.append(int(m.group("hex0x"), 16))
        elif m.group("hexh"):
            toks.append(int(m.group("hexh")[:-1], 16))
        elif m.group("binb"):
            toks.append(int(m.group("binb")[:-1], 2))
        elif m.group("dec"):
            toks.append(int(m.group("dec")))
        elif m.group("char"):
            toks.append(ord(m.group("char")[1]))
        elif m.group("ident"):
            name = m.group("ident").lower()
            if name not in equs:
                raise SplitError(
                    f"{where}: EQU references non-EQU {m.group('ident')!r}"
                    " (label-derived EQU is not supported)")
            toks.append(equs[name])
        else:
            toks.append(m.group("op"))
    # recursive descent: expr := term (('+'|'-') term)*
    # term := factor (('*'|'/'|'%') factor)* ; factor := unary
    idx = [0]

    def peek():
        return toks[idx[0]] if idx[0] < len(toks) else None

    def take():
        t = peek()
        idx[0] += 1
        return t

    def parse_expr():
        v = parse_term()
        while peek() in ("+", "-"):
            op = take()
            r = parse_term()
            v = v + r if op == "+" else v - r
        return v

    def parse_term():
        v = parse_factor()
        while peek() in ("*", "/", "%"):
            op = take()
            r = parse_factor()
            if op == "*":
                v *= r
            elif r == 0:
                raise SplitError(f"{where}: division by zero in {expr!r}")
            elif op == "/":
                v = int(v / r)  # truncating, pasmo-style
            else:
                v %= r
        return v

    def parse_factor():
        t = take()
        if t == "(":
            v = parse_expr()
            if take() != ")":
                raise SplitError(f"{where}: unbalanced '(' in {expr!r}")
            return v
        if t == "-":
            return -parse_factor()
        if t == "+":
            return parse_factor()
        if isinstance(t, int):
            return t
        raise SplitError(f"{where}: bad EQU expr {expr!r}")

    v = parse_expr()
    if idx[0] != len(toks):
        raise SplitError(f"{where}: trailing junk in EQU expr {expr!r}")
    return v


# ---------------------------------------------------------------
# analysis

class Program:
    def __init__(self, root, src):
        self.lines = flatten(root, src)
        self.labels = {}       # lower -> {name, line_index}
        self.label_order = []  # lower names in definition order
        self.equs = {}         # lower -> int value
        self.equ_names = {}    # lower -> spelling
        self.orgs = []
        for i, ln in enumerate(self.lines):
            code, _ = split_comment(ln["text"])
            m = LABEL_RE.match(code)
            if m:
                key = m.group(1).lower()
                if key in self.labels:
                    raise SplitError(
                        f"duplicate label {m.group(1)} at "
                        f"{ln['path']}:{ln['lineno']}")
                self.labels[key] = {"name": m.group(1), "index": i}
                self.label_order.append(key)
                ln["label"] = key
                ln["rest"] = m.group(2)
                continue
            ln["label"] = None
            ln["rest"] = code.strip()
            m = EQU_RE.match(code.strip())
            if m:
                key = m.group(1).lower()
                if key in self.equs or key in self.labels:
                    raise SplitError(f"duplicate EQU {m.group(1)}")
                self.equs[key] = eval_equ_expr(
                    m.group(2), self.equs,
                    f"{ln['path']}:{ln['lineno']}")
                self.equ_names[key] = m.group(1)
                ln["equ"] = key
                continue
            ln["equ"] = None
            if re.match(r"(?i)org\b", code.strip()):
                self.orgs.append((ln["path"], ln["lineno"],
                                  code.strip()))
                ln["org"] = True
            else:
                ln["org"] = False
        for ln in self.lines:
            ln.setdefault("equ", None)
            ln.setdefault("org", False)
        # references: per line, label keys referenced in code
        # (definition name itself excluded, strings/comments out)
        self.refs = []  # (line_index, label_key, mnemonic)
        for i, ln in enumerate(self.lines):
            if ln["equ"] or ln["org"]:
                ln["refs"] = []
                continue
            code, _ = split_comment(ln["text"])
            if ln["label"]:
                code = LABEL_RE.match(code).group(2)
            blanked = blank_strings(code)
            mn = ""
            toks = blanked.strip().split()
            if toks:
                mn = toks[0].lower()
            ln["mnemonic"] = mn
            refs = []
            for m in IDENT_RE.finditer(blanked):
                key = m.group(1).lower()
                if key in self.labels:
                    refs.append(key)
                    self.refs.append((i, key, mn))
                elif key in self.equs or key in KEYWORDS:
                    pass
                else:
                    raise SplitError(
                        f"{ln['path']}:{ln['lineno']}: unknown "
                        f"identifier {m.group(1)!r} in {ln['text']!r}")
            ln["refs"] = refs


def expand_equs_in_line(prog, text):
    """Replace EQU identifiers in the code part with decimal
    literals; strings and the comment are untouched."""
    code, comment = split_comment(text)
    # split code into string / non-string spans
    parts = re.split(r'("[^"]*"|\'[^\']*\')', code)
    for i, part in enumerate(parts):
        if i % 2 == 1:
            continue
        def repl(m):
            key = m.group(1).lower()
            if key in prog.equs:
                return str(prog.equs[key])
            return m.group(1)
        parts[i] = IDENT_RE.sub(repl, part)
    return "".join(parts) + comment


def validate_expr_forms(prog, module_of_line, module_of_label):
    """Reject label-expression forms NEWASM TOSOBJ cannot
    relocate across modules (see module docstring)."""
    problems = []
    for i, ln in enumerate(prog.lines):
        if not ln["refs"]:
            continue
        code, _ = split_comment(ln["text"])
        if ln["label"]:
            code = LABEL_RE.match(code).group(2)
        blanked = blank_strings(code)
        here = module_of_line[i]
        if len(set(ln["refs"])) > 1 or len(ln["refs"]) > 1:
            # label-label arithmetic: same module only
            for key in ln["refs"]:
                if module_of_label[key] != here:
                    problems.append(
                        f"{ln['path']}:{ln['lineno']}: multi-label "
                        f"expression crosses module boundary: "
                        f"{ln['text'].strip()!r}")
        for m in IDENT_RE.finditer(blanked):
            key = m.group(1).lower()
            if key not in prog.labels:
                continue
            after = blanked[m.end():].lstrip()
            if after[:1] in ("*",):
                problems.append(
                    f"{ln['path']}:{ln['lineno']}: label * const "
                    f"is not relocatable: {ln['text'].strip()!r}")
            if ln.get("mnemonic") == "db" and not re.match(
                    r"(/|%)\s*256\b", after):
                problems.append(
                    f"{ln['path']}:{ln['lineno']}: bare label in "
                    f"DB byte context (need /256 or %256): "
                    f"{ln['text'].strip()!r}")
    return problems


# ---------------------------------------------------------------
# partitioning + emission

def partition(prog, bounds):
    """bounds: boundary label spellings.  Returns list of
    (start_line, end_line) per module.  Comment/blank lines
    directly above a boundary label belong to the new module."""
    starts = [0]
    for b in bounds:
        key = b.lower()
        if key not in prog.labels:
            raise SplitError(f"boundary label {b!r} not defined")
        i = prog.labels[key]["index"]
        while i > starts[-1]:
            prev = prog.lines[i - 1]["text"]
            code, _ = split_comment(prev)
            if code.strip() == "":
                i -= 1
            else:
                break
        if i <= starts[-1]:
            raise SplitError(f"boundary {b!r} is not after the "
                             "previous boundary")
        starts.append(i)
    spans = []
    for k, s in enumerate(starts):
        e = starts[k + 1] if k + 1 < len(starts) else len(prog.lines)
        spans.append((s, e))
    return spans


def chunk_names(names, directive, width=100):
    lines = []
    cur = "        " + directive + " "
    for n in names:
        add = n if cur.endswith(" ") else ", " + n
        if len(cur) + len(add) > width and not cur.endswith(" "):
            lines.append(cur)
            cur = "        " + directive + " " + n
        else:
            cur += add
    if names:
        lines.append(cur)
    return lines



REG_PREFIX_RE = re.compile(r"(?i)^(de|hl|bc|sp|af|ix|iy)")


def find_register_prefix_bare_refs(prog):
    """Labels starting with a register-pair name referenced as
    a bare immediate operand (preceded by ',' or by the
    mnemonic, not by '('; call/jp/jr/djnz/dw/db targets are
    parsed as expressions and are fine - measured)."""
    risky = {}
    for i, ln in enumerate(prog.lines):
        if not ln["refs"] or ln.get("mnemonic") in (
                "call", "jp", "jr", "djnz", "dw", "db"):
            continue
        code, _ = split_comment(ln["text"])
        if ln["label"]:
            code = LABEL_RE.match(code).group(2)
        blanked = blank_strings(code)
        for m in IDENT_RE.finditer(blanked):
            key = m.group(1).lower()
            if key not in prog.labels:
                continue
            if not REG_PREFIX_RE.match(m.group(1)):
                continue
            before = blanked[:m.start()].rstrip()
            if before.endswith("("):
                continue
            risky.setdefault(key, []).append(
                f"{ln['path']}:{ln['lineno']}")
    return risky


def apply_renames(text, renames):
    code, comment = split_comment(text)
    parts = re.split(r'("[^"]*"|\'[^\']*\')', code)
    for i, part in enumerate(parts):
        if i % 2 == 1:
            continue
        parts[i] = IDENT_RE.sub(
            lambda m: renames.get(m.group(1).lower(),
                                  m.group(1)), part)
    return "".join(parts) + comment


def generate(prog, bounds, prefix, src_desc, renames=None):
    renames = {k.lower(): v for k, v in (renames or {}).items()}
    for old, new in renames.items():
        if old not in prog.labels:
            raise SplitError(f'--rename {old}: no such label')
        if new.lower() in prog.labels or new.lower() in prog.equs:
            raise SplitError(f'--rename {old}={new}: name in use')
    def disp(key):
        return renames.get(key, prog.labels[key]['name'])
    spans = partition(prog, bounds)
    if len(spans) > MAX_MODULES:
        raise SplitError(f"{len(spans)} modules > {MAX_MODULES}")
    module_of_line = [None] * len(prog.lines)
    for mi, (s, e) in enumerate(spans):
        for i in range(s, e):
            module_of_line[i] = mi
    module_of_label = {}
    for key, info in prog.labels.items():
        module_of_label[key] = module_of_line[info["index"]]

    problems = validate_expr_forms(prog, module_of_line,
                                   module_of_label)
    if problems:
        raise SplitError("\n".join(problems))
    risky = find_register_prefix_bare_refs(prog)
    unrenamed = {k: v for k, v in risky.items()
                 if k not in renames}
    if unrenamed:
        raise SplitError(
            "register-prefix label(s) in bare immediate operand "
            "(NEWASM parses the register first); rename with "
            "--rename: " + ", ".join(
                f"{prog.labels[k]['name']} at "
                + ", ".join(v) for k, v in unrenamed.items()))

    # EXT / PUB sets
    ext = [set() for _ in spans]
    pub = [set() for _ in spans]
    cross_by_mn = {}
    jr_conversions = []    # (line_index, target_key)
    djnz_conversions = []  # (line_index, target_key)
    for i, key, mn in prog.refs:
        here = module_of_line[i]
        there = module_of_label[key]
        if here != there:
            ext[here].add(key)
            pub[there].add(key)
            cross_by_mn[mn] = cross_by_mn.get(mn, 0) + 1
            if mn == "jr":
                jr_conversions.append((i, key))
            elif mn == "djnz":
                djnz_conversions.append((i, key))
    jr_lines = {i for i, _ in jr_conversions}
    # one trampoline per (module, target)
    tramp = {}  # (module, target_key) -> trampoline name
    for i, key in djnz_conversions:
        mi = module_of_line[i]
        if (mi, key) not in tramp:
            tramp[(mi, key)] = f"__sb_tr{len(tramp)}"
    djnz_lines = {i: tramp[(module_of_line[i], key)]
                  for i, key in djnz_conversions}

    pub_total = sum(len(p) for p in pub)
    if pub_total > MAX_PUB:
        raise SplitError(f"PUB total {pub_total} > {MAX_PUB}")

    modules = []
    for mi, (s, e) in enumerate(spans):
        defined = [k for k in prog.label_order
                   if module_of_label[k] == mi]
        my_tramps = {t: name for (m, t), name in tramp.items()
                     if m == mi}
        arena = (sum(len(disp(k)) + 7
                     for k in defined)
                 + sum(len(disp(k)) + 7
                       for k in ext[mi])
                 + sum(len(n) + 7 for n in my_tramps.values()))
        if len(defined) > MAX_SYMS:
            raise SplitError(
                f"module {mi}: {len(defined)} defined > {MAX_SYMS}")
        if len(defined) + len(ext[mi]) > MAX_SYMS:
            raise SplitError(
                f"module {mi}: defined+EXT "
                f"{len(defined) + len(ext[mi])} > {MAX_SYMS}")
        if arena > ARENA_BUDGET:
            raise SplitError(
                f"module {mi}: arena estimate {arena} > "
                f"{ARENA_BUDGET}")

        name = f"{prefix}{mi}S"
        first = prog.lines[s]
        last = prog.lines[e - 1]
        header = [
            f"; {name} - generated TOSOBJ module {mi} of "
            f"{len(spans)} for on-machine self-rebuild.",
            f"; Source: {src_desc} (flattened lines "
            f"{s + 1}..{e}; {first['path']}:{first['lineno']} .. "
            f"{last['path']}:{last['lineno']}).",
            "; Generated by split_tosobj_modules.py - do not "
            "hand-edit;",
            "; regenerate from the master source instead.",
            "; Link order is significant (sequential packing "
            "preserves",
            "; fall-through / data adjacency across boundaries):",
            ";   " + " ".join(f"{prefix}{k}O"
                               for k in range(len(spans))),
            "        TOSOBJ",
        ]
        ext_names = [disp(k)
                     for k in prog.label_order if k in ext[mi]]
        pub_names = [disp(k)
                     for k in prog.label_order if k in pub[mi]]
        body = []
        tramp_inserted = not my_tramps
        for i in range(s, e):
            ln = prog.lines[i]
            if ln["equ"] or ln["org"]:
                continue
            text = expand_equs_in_line(prog, ln["text"])
            if renames:
                text = apply_renames(text, renames)
            if i in jr_lines:
                text = re.sub(r"(?i)\bjr\b", "jp", text, count=1)
            if i in djnz_lines:
                key = [k for j, k in djnz_conversions if j == i][0]
                text = text.replace(disp(key),
                                    djnz_lines[i], 1)
            body.append(text)
            # trampolines ride after the first unconditional
            # RET/JP (dead fall-through space)
            if not tramp_inserted:
                code, _ = split_comment(ln["text"])
                rest = (LABEL_RE.match(code).group(2)
                        if ln["label"] else code).strip()
                if re.match(r"(?i)(ret|jp\s+(?!.*,)|\S)", rest) and \
                        re.match(r"(?i)(ret$|jp\s+[A-Za-z_(])", rest):
                    for tkey, tname in sorted(my_tramps.items()):
                        body.append(
                            f"{tname}: jp "
                            f"{disp(tkey)}"
                            "  ; DJNZ trampoline")
                    tramp_inserted = True
        if not tramp_inserted:
            raise SplitError(
                f"module {mi}: no unconditional RET/JP to host "
                "DJNZ trampolines")
        out_lines = (header
                     + chunk_names(ext_names, "EXT")
                     + chunk_names(pub_names, "PUB")
                     + body
                     + ["        END"])
        for ol in out_lines:
            if len(ol) > MAX_LINE:
                raise SplitError(
                    f"module {mi}: output line over {MAX_LINE} "
                    f"chars: {ol!r}")
        modules.append({
            "name": name,
            "index": mi,
            "span": [s, e],
            "defined": len(defined),
            "ext": len(ext[mi]),
            "pub": len(pub[mi]),
            "arena_estimate": arena,
            "trampolines": len(my_tramps),
            "text": "\n".join(out_lines) + "\n",
        })

    expansion = len(jr_conversions) + 3 * len(tramp)
    manifest = {
        "source": src_desc,
        "bounds": bounds,
        "renames": renames,
        "flattened_lines": len(prog.lines),
        "labels": len(prog.labels),
        "equs_expanded": len(prog.equs),
        "orgs_dropped": [f"{p}:{n} {t}" for p, n, t in prog.orgs],
        "modules": [{k: v for k, v in m.items() if k != "text"}
                    for m in modules],
        "pub_total": pub_total,
        "cross_refs_by_mnemonic": cross_by_mn,
        "jr_to_jp": len(jr_conversions),
        "djnz_trampolines": len(tramp),
        "image_expansion_bytes": expansion,
    }
    return modules, manifest


# ---------------------------------------------------------------
# self-test: synthetic program exercising include/IF/EQU/JR/DJNZ

SELFTEST_MAIN = """\
BASEADDR equ 04000h
        org BASEADDR
        jp start
        include "sub.inc"
start:
        ld hl, BASEADDR + 16
        ld a, (counter)
        jr nz, far_label
        djnz far_label
        call helper
        ret
counter: db 0
"""
SELFTEST_SUB = """\
        IF NOT DEFINED HELPER_DONE
helper:
        ld hl, msg
        ret
msg:    db "hi;there", 0
        ENDIF
        IF DEFINED NOPE
ghost:
        ret
        ENDIF
far_label:
        jp start
"""


def selftest():
    with tempfile.TemporaryDirectory() as td:
        with open(os.path.join(td, "main.z80"), "w") as f:
            f.write(SELFTEST_MAIN)
        with open(os.path.join(td, "sub.inc"), "w") as f:
            f.write(SELFTEST_SUB)
        prog = Program(td, "main.z80")
        assert "ghost" not in prog.labels, "IF DEFINED leaked"
        assert prog.equs["baseaddr"] == 0x4000
        modules, manifest = generate(prog, ["start"], "TST",
                                     "selftest")
        m0, m1 = modules[0]["text"], modules[1]["text"]
        assert any("PUB" in ln and "far_label" in ln
                   for ln in m0.splitlines())
        assert any("EXT" in ln and "far_label" in ln
                   for ln in m1.splitlines())
        assert "jp nz, far_label" in m1, m1  # JR -> JP cross
        assert "__sb_tr0" in m1 and "jp far_label" in m1
        assert "16384 + 16" in m1, m1        # EQU expanded
        assert '"hi;there"' in m0             # string untouched
        assert manifest["jr_to_jp"] == 1
        assert manifest["djnz_trampolines"] == 1
        assert manifest["image_expansion_bytes"] == 4
    # register-prefix bare operand: rejected, then renamed
    with tempfile.TemporaryDirectory() as td:
        src = ("        org 04000h\n"
               "        jp start\n"
               "start:\n"
               "        ld hl, def_count\n"
               "        ld a, (def_count)\n"
               "        ret\n"
               "def_count: dw 0\n")
        with open(os.path.join(td, "m.z80"), "w") as f:
            f.write(src)
        prog = Program(td, "m.z80")
        try:
            generate(prog, [], "TST", "selftest")
            raise AssertionError("risky label not rejected")
        except SplitError:
            pass
        modules, _ = generate(prog, [], "TST", "selftest",
                              {"def_count": "cnt_def"})
        assert "ld hl, cnt_def" in modules[0]["text"]
        assert "cnt_def: dw 0" in modules[0]["text"]
    print("selftest PASS")


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--root")
    ap.add_argument("--src")
    ap.add_argument("--outdir")
    ap.add_argument("--prefix", default="TLK")
    ap.add_argument("--bounds", default="",
                    help="comma-separated boundary labels")
    ap.add_argument("--rename", default="",
                    help="comma-separated old=new label renames "
                         "for the generated modules")
    ap.add_argument("--selftest", action="store_true")
    args = ap.parse_args(argv)
    if args.selftest:
        selftest()
        return 0
    if not (args.root and args.src and args.outdir):
        ap.error("--root, --src and --outdir are required")
    prog = Program(args.root, args.src)
    bounds = [b for b in args.bounds.split(",") if b]
    renames = {}
    for pair in args.rename.split(","):
        if pair:
            old, new = pair.split("=", 1)
            renames[old] = new
    modules, manifest = generate(prog, bounds, args.prefix,
                                 args.src, renames)
    os.makedirs(args.outdir, exist_ok=True)
    for m in modules:
        path = os.path.join(args.outdir, m["name"])
        with open(path, "w", newline="\n") as f:
            f.write(m["text"])
        m["file"] = path
        m["source_bytes"] = len(m["text"].encode())
    manifest["modules"] = [
        {k: v for k, v in m.items() if k != "text"}
        for m in modules]
    with open(os.path.join(args.outdir, "manifest.json"), "w") as f:
        json.dump(manifest, f, indent=2, ensure_ascii=False)
        f.write("\n")
    print(json.dumps(manifest, indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except SplitError as e:
        print("split_tosobj_modules: " + str(e), file=sys.stderr)
        sys.exit(1)
