#!/usr/bin/env python3
"""Generate the TSCM variant of the Tiny Scheme core
(build/tscm-gen.inc) from src/tscore.inc.  Roadmap 89.

TSCM is the standalone (disk program) Tiny Scheme.  It uses
the same core source as TSLOAD / SCMCORE, with mechanical
changes applied to the generated copy only -- src/tscore.inc
itself is never modified, so TSLOAD and SCMCORE stay
byte-identical:

  1. The primitive tables gain the TSCM primitives (file
     I/O, SEGADR, the primitive-registration ABI, GC
     control, arena introspection, command line, exit).
     Their bodies live in the packaging (src/tscm.z80);
     the tables here only reference the labels.  PRIM_COUNT
     grows accordingly.  This append-only table extension
     is also the shape of the ABI: a registered primitive
     is a T_PRIM object whose index word selects a body
     from a table (see tscm.z80, abi_register).

  2. The three bump allocators (mk_cons / obj_new /
     str_alloc) are replaced with free-list versions that
     can run the packaging's mark-sweep GC (gc_collect)
     when an arena fills and GC is enabled.  With GC off
     (the default) they behave exactly like the originals
     plus free-list reuse after an explicit (gc).

  3. val_type learns T_SEG (type 5, the SEGADR address
     value) as class 9, and the printer prints it as
     #<segadr SEG:ADDR> through the packaging's pv_seg.

usage: mktscm.py <src/tscore.inc> <build/tscm-gen.inc>
"""
import re
import sys

# (name-string label suffix, body label suffix, scheme name)
EXTRA = [
    ("load", "load", "load"),
    ("fileexists", "fileexists", "file-exists?"),
    ("fileread", "fileread", "file-read"),
    ("filewrite", "filewrite", "file-write"),
    ("deletefile", "deletefile", "delete-file"),
    ("dirlist", "dirlist", "dir-list"),
    ("segadr", "segadr", "segadr"),
    ("pairedaddr", "pairedaddr", "paired-address"),
    ("segpeek", "segpeek", "seg-peek"),
    ("segpoke", "segpoke", "seg-poke"),
    ("segplus", "segplus", "seg+"),
    ("segadrp", "segadrp", "segadr?"),
    ("primitive", "primitive", "primitive"),
    ("gc", "gc", "gc"),
    ("gcmode", "gcmode", "gc-mode"),
    ("arenainfo", "arenainfo", "arena-info"),
    ("cmdline", "cmdline", "command-line"),
    ("exit", "exit", "exit"),
    ("str2sym", "str2sym", "string->symbol"),
    ("spawn", "spawn", "spawn"),
    ("yield", "yield", "yield"),
    ("semnew", "semnew", "sem-new"),
    ("semwait", "semwait", "sem-wait"),
    ("semsignal", "semsignal", "sem-signal"),
    ("runtasks", "runtasks", "run-tasks"),
    ("schedinit", "schedinit", "sched-init"),
    ("taskstats", "taskstats", "task-stats"),
    ("execprogram", "execprogram", "exec-program"),
    ("exitcode", "exitcode", "exit-code"),
    ("guard", "guard", "guard"),
    ("lasterror", "lasterror", "last-error"),
    ("shsplit", "shsplit", "sh-split"),
    ("shjoin", "shjoin", "sh-join"),
    ("shfind", "shfind", "sh-find"),
]

MK_CONS = """mk_cons:
        ld      (tmp_car), hl
        ld      (tmp_cdr), de
        ld      hl, (cons_free)
        ld      a, h
        or      l
        jr      nz, mkc_free
        ld      hl, (cons_ptr)
        push    hl
        ld      de, 4
        add     hl, de
        ld      (cons_ptr), hl
        ld      de, CONS_END
        or      a
        sbc     hl, de
        jr      c, mkc_have
        pop     hl
        ld      (cons_ptr), hl
        call    gc_maybe
        ld      hl, (tmp_car)
        ld      de, (tmp_cdr)
        jr      mk_cons
mkc_have:
        pop     hl
        jr      mkc_fill
mkc_free:
        push    hl
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      (cons_free), hl
        pop     hl
mkc_fill:
        xor     a
        ld      (gc_retry), a
        ld      de, (tmp_car)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (tmp_cdr)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        dec     hl
        dec     hl
        dec     hl
        ret
"""

OBJ_NEW = """obj_new:
        ld      (tmp_type), a
        ld      hl, (atom_free)
        ld      a, h
        or      l
        jr      nz, objn_free
        ld      hl, (atom_ptr)
        ld      (obj_addr), hl
        push    hl
        ld      de, 8
        add     hl, de
        ld      (atom_ptr), hl
        ld      de, ATOM_END
        or      a
        sbc     hl, de
        jr      c, objn_have
        pop     hl
        ld      (atom_ptr), hl
        call    gc_maybe
        ld      a, (tmp_type)
        jr      obj_new
objn_have:
        pop     hl
        jr      objn_fill
objn_free:
        ld      (obj_addr), hl
        push    hl
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      (atom_free), hl
        pop     hl
objn_fill:
        xor     a
        ld      (gc_retry), a
        ld      a, (tmp_type)
        ld      (hl), a
        xor     a
        inc     hl
        ld      (hl), a
        inc     hl
        ld      b, 6
objn_z:
        ld      (hl), a
        inc     hl
        djnz    objn_z
        ld      hl, (obj_addr)
        inc     hl
        inc     hl
        ret
"""

STR_ALLOC = """str_alloc:
        ld      (sa_want), de
        call    str_free_fit
        jr      c, sa_bump
        xor     a
        ld      (gc_retry), a
        ret
sa_bump:
        ld      hl, (str_ptr)
        push    hl
        ld      de, (sa_want)
        add     hl, de
        ld      (str_ptr), hl
        ld      de, STR_END
        or      a
        sbc     hl, de
        jr      c, sa_have
        pop     hl
        ld      (str_ptr), hl
        call    gc_maybe
        ld      de, (sa_want)
        jr      str_alloc
sa_have:
        xor     a
        ld      (gc_retry), a
        pop     hl
        ret
"""


def replace_block(text, start_label, end_label, new):
    """Replace lines from start_label: up to (not including)
    the line that starts with end_label."""
    lines = text.splitlines(True)
    out = []
    i = 0
    while i < len(lines) and not lines[i].startswith(start_label):
        out.append(lines[i])
        i += 1
    assert i < len(lines), "block %s not found" % start_label
    out.append(new)
    while i < len(lines) and not lines[i].startswith(end_label):
        i += 1
    assert i < len(lines), "end %s not found" % end_label
    out.extend(lines[i:])
    return "".join(out)


def extend_table(text, start_label, prefix, suffixes):
    lines = text.splitlines(True)
    out = []
    i = 0
    while i < len(lines) and not lines[i].startswith(start_label + ":"):
        out.append(lines[i])
        i += 1
    assert i < len(lines), "table %s not found" % start_label
    out.append(lines[i])
    i += 1
    entries = []
    while i < len(lines):
        m = re.match(r"^\s*dw\s+(.*)$", lines[i])
        if not m:
            break
        items = [x.strip() for x in m.group(1).split(",")]
        if not all(re.match(r"^" + prefix + r"\w+$", x) for x in items):
            break
        entries.extend(items)
        i += 1
    assert len(entries) == 67, "%s: expected 67, got %d" % (
        start_label, len(entries))
    entries.extend(prefix + s for s in suffixes)
    for j in range(0, len(entries), 5):
        out.append("        dw      " + ", ".join(entries[j:j + 5]) + "\n")
    out.extend(lines[i:])
    return "".join(out)


def main():
    text = open(sys.argv[1]).read()

    # 1. allocator replacements (GC-aware free lists)
    text = replace_block(text, "mk_cons:", "; obj_new:", MK_CONS + "\n")
    text = replace_block(text, "obj_new:", "; str_alloc:", OBJ_NEW + "\n")
    text = replace_block(text, "str_alloc:", "; make_string:",
                         STR_ALLOC + "\n")

    # 1b. string-byte GC root: obj_string / intern fill an
    # object pointing at freshly allocated arena bytes; a
    # collection inside obj_new must not sweep those bytes
    # before the object references them.  The packaging
    # marks (gc_root_addr, gc_root_len) on every collect.
    for anchor_old in (
        "obj_string:\n        ld      (tmp_dst), hl\n"
        "        ld      (tmp_cdr), de\n",
        "int_mk:\n        ld      a, T_SYM\n"):
        assert text.count(anchor_old) == 1, anchor_old
    text = text.replace(
        "obj_string:\n        ld      (tmp_dst), hl\n"
        "        ld      (tmp_cdr), de\n",
        "obj_string:\n        ld      (tmp_dst), hl\n"
        "        ld      (tmp_cdr), de\n"
        "        ld      (gc_root_addr), hl\n"
        "        ld      (gc_root_len), de\n")
    text = text.replace(
        "int_mk:\n        ld      a, T_SYM\n",
        "int_mk:\n        ld      hl, (tmp_dst)\n"
        "        ld      (gc_root_addr), hl\n"
        "        ld      hl, (tmp_cdr)\n"
        "        ld      (gc_root_len), hl\n"
        "        ld      a, T_SYM\n")

    # 2. val_type: T_SEG -> class 9
    old = """        cp      T_PRIM
        jr      z, vt_pri
        ld      a, 8
        ret"""
    new = """        cp      T_PRIM
        jr      z, vt_pri
        cp      T_SEG
        jr      z, vt_seg
        ld      a, 8
        ret
vt_seg:
        ld      a, 9
        ret"""
    assert text.count(old) == 1
    text = text.replace(old, new)

    # 3. printer: class 9 -> pv_seg (packaging)
    old = """        cp      7
        jp      z, pv_pri
        ld      hl, str_unknown"""
    new = """        cp      7
        jp      z, pv_pri
        cp      9
        jp      z, pv_seg
        ld      hl, str_unknown"""
    assert text.count(old) == 1
    text = text.replace(old, new)

    # 3b. prim_apply: indexes >= 128 dispatch through the
    # packaging's abi_table (primitive registration ABI).
    old = """prim_apply:
        ld      (pa_args), de
        call    car_hl                  ; index (word at +0)
        ld      a, l
        ld      hl, prim_table"""
    new = """prim_apply:
        ld      (pa_args), de
        call    car_hl                  ; index (word at +0)
        ld      a, l
        cp      128
        jp      nc, abi_dispatch
        ld      hl, prim_table"""
    assert text.count(old) == 1
    text = text.replace(old, new)

    # 4. primitive tables + count + name strings
    text = extend_table(text, "prim_name_ptrs", "pn_",
                        [e[0] for e in EXTRA])
    text = extend_table(text, "prim_table", "p_",
                        [e[1] for e in EXTRA])
    total = 67 + len(EXTRA)
    text, n = re.subn(r"^PRIM_COUNT\s+equ\s+67\s*$",
                      "PRIM_COUNT      equ     %d" % total,
                      text, flags=re.M)
    assert n == 1
    anchor = 'pn_reinit:      db      "reinit", 0\n'
    assert text.count(anchor) == 1
    names = "".join('pn_%s: db      "%s", 0\n' % (e[0], e[2])
                    for e in EXTRA)
    text = text.replace(anchor, anchor + names)

    # 5. GC conservative-scan bounds around the core
    # globals block (cur_x .. init_sym at the file tail).
    assert text.count("\ncur_x:") == 1
    text = text.replace("\ncur_x:", "\ngc_glob_start:\ncur_x:")
    tail = "init_sym:       ds      2\n"
    assert text.count(tail) == 1
    text = text.replace(tail, tail + "gc_glob_end:\n")

    with open(sys.argv[2], "w") as f:
        f.write("; GENERATED by tools/mktscm.py from "
                "src/tscore.inc -- do not edit.\n")
        f.write("; TSCM build: %d primitives (67 core + %d "
                "standalone), GC free-list allocators, "
                "T_SEG value class.\n" % (total, len(EXTRA)))
        f.write(text)
    print("mktscm: 67 -> %d primitives (+%d TSCM), "
          "allocators GC-aware" % (total, len(EXTRA)))


if __name__ == "__main__":
    main()
