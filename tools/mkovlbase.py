#!/usr/bin/env python3
"""Generate ovlbase.inc for the SCI interactive overlay.

The overlay (sciovl.z80) is a separate pasmo assembly
loaded at OVLBASE; it calls into the SCI base binary
(compiler state, parser entry points, the JIT preset)
whose addresses are known only after the base links.
This script extracts the needed symbols from the base's
pasmo .sym file and emits them as equates, so the
overlay always assembles against the base it ships
with. The same mechanism is intended for TBI
(roadmap 143).

Usage: mkovlbase.py <sci.sym> <out.inc>
       mkovlbase.py --tbi <tbi.sym> <out.inc>
       mkovlbase.py --sciovl <sciovl.sym> <out.inc>
       mkovlbase.py --ovl2 <tbiovl.sym> <out.inc>
"""
import re
import sys

# Symbols the overlay may reference. Anything else in
# the base stays private to it.
WHITELIST = [
    # IOCS entries
    "C_CONOUT", "C_PRTMSG", "C_CRLF", "C_GETLIN", "C_DREAD",
    # scratch / ABI equates
    "gtab", "ftab", "ORIGIN", "SECBUF", "DIRBUF",
    "FRAGCODE", "FRAGLIT", "VECTAB", "FRAGBUF", "RANGETAB",
    "OVLBASE",
    # base routines
    "sci_register", "jit_preset", "toksave", "tokrestore",
    "parse_stmt", "parse_function", "new_label", "def_label",
    "ftab_ptr", "gtab_ptr", "find_func", "find_global", "find_i",
    "name_copy", "exp_push", "e_b", "err", "drv_find_src",
    "jit_idx",
    "dir_begin", "find_entry", "print_dec", "src_rewind",
    "lex",
    # base variables
    "saved_sp", "err_code", "curline", "pass", "epc",
    "outbase_v", "litbase", "litcur", "label_cnt",
    "loopdep", "blkdep", "cur_bdepth", "lcount",
    "cfun_ret", "retlab", "gcount", "gtotal", "fcount",
    "total_padded", "main_addr", "main_rec", "main_size",
    "find_name", "tok_start", "gk_fidx", "int_mode",
    "rng_on", "tok", "namebuf", "exp_depth", "exp_sp",
    "pp_ptr", "pp_len", "src_left", "inc_depth",
    "name_src", "rt_stub", "heap_limit", "libbase",
    # roadmap 142: the second overlay (SCIOVL2) and the
    # swap stub drive the base's overlay loader with a
    # patched file name, and share the file-layer state.
    "load_ovl", "name_ovl", "LINEBUF", "C_DWRITE", "MACEXP",
    "fs_mode", "dirblk", "dir_load_n", "capstk",
    "bodysize", "DIRREC", "FDMAXREC", "src_off", "fs_nblk",
]

# Symbols the second overlay (SCIOVL2, roadmap 142) may
# reference in the first overlay (SCIOVL): generated as
# sciovl.inc from sciovl.sym (mkovlbase.py --sciovl).
WHITELIST_OVL = [
    "have_src",
]

# Symbols the TBI interactive overlay (TBIOVL, roadmap
# 143) may reference in the TBI base binary: generated
# as ovlbase.inc from tbi.sym (mkovlbase.py --tbi).
# Kept in step with tinybasic/tools/mkovlbase.py in
# the canonical tree.
WHITELIST_TB = [
    # IOCS entries
    "C_CONOUT", "C_PRTMSG", "C_CRLF", "C_GETLIN", "C_DREAD",
    "C_DWRITE", "C_MINFO",
    # scratch / ABI equates
    "ORIGIN", "DIRBUF", "DIRREC", "FDMAXREC", "OVLBASE",
    "OVLSIZE", "OVL2BASE", "OVL2SIZE", "FRAGCODE",
    "FRAGLIT", "VECTAB", "FRAGBUF", "STUBS_RAM", "LINETAB",
    "LINEMAX", "FRANGE", "EDITSAVE",
    # base routines
    "tbi_register", "drv_find_src", "jit_preset", "pass1",
    "parse_function", "parse_stmts", "lex", "src_rewind",
    "ftab_ptr", "gtab_ptr", "name_copy", "print_dec",
    "err", "e_b", "new_label", "def_label", "frng_ptr",
    # the session drive dispatch and directory layer
    # (roadmap 144)
    "d_read", "d_write", "dir_begin", "dir_load_n",
    "find_entry",
    # base variables
    "saved_sp", "err_code", "curline", "pass", "epc",
    "outbase_v", "litbase", "litcur", "label_cnt",
    "loopdep", "fordep", "lcount", "cfun_ret", "retlab",
    "gcount", "gtotal", "fcount", "total_padded",
    "bodysize", "tok", "src_mode", "src_ptr", "src_end",
    "srcbase", "src_rec", "src_size", "name_src",
    "used_mask", "pb_valid", "jit_idx", "libbase",
    "frame_user",
    # the session drive state and directory state
    # (roadmap 144)
    "drv_cur", "find_name", "fs_mode", "fs_nblk", "dirblk",
]

# Symbols the second TBI overlay (TBIOVL2, roadmap 144)
# may reference in the resident overlay (TBIOVL): the
# edit engine, line access and the REPL's small helpers,
# plus the edit state block it fills in before calling
# ed_apply. Generated as ovl2base.inc from tbiovl.sym
# (mkovlbase.py --ovl2).
WHITELIST_OVL2 = [
    "ed_apply", "la_info", "skip_sp", "parse_num",
    "frag_strlen",
    "line_cnt", "ed_kind", "ed_line", "ed_text", "ed_tlen",
    "fe_arg",
]

SYM_RE = re.compile(r"^(\S+)\s+EQU 0([0-9A-Fa-f]+)H")


def main():
    if sys.argv[1] == "--sciovl":
        sym_path, out_path = sys.argv[2], sys.argv[3]
        whitelist = WHITELIST_OVL
        header = "sciovl.inc"
        src_desc = "the SCIOVL overlay's symbol table"
    elif sys.argv[1] == "--tbi":
        sym_path, out_path = sys.argv[2], sys.argv[3]
        whitelist = WHITELIST_TB
        header = "ovlbase.inc"
        src_desc = "the TBI base binary's symbol table"
    elif sys.argv[1] == "--ovl2":
        sym_path, out_path = sys.argv[2], sys.argv[3]
        whitelist = WHITELIST_OVL2
        header = "ovl2base.inc"
        src_desc = "the resident overlay's symbol table"
    else:
        sym_path, out_path = sys.argv[1], sys.argv[2]
        whitelist = WHITELIST
        header = "ovlbase.inc"
        src_desc = "the SCI base binary's symbol table"
    syms = {}
    with open(sym_path) as f:
        for line in f:
            m = SYM_RE.match(line)
            if m:
                syms[m.group(1)] = int(m.group(2), 16)
    missing = [n for n in whitelist if n not in syms]
    if missing:
        sys.exit("mkovlbase: symbols missing from %s: %s"
                 % (sym_path, ", ".join(missing)))
    with open(out_path, "w") as f:
        f.write("; %s -- GENERATED by tools/mkovlbase.py\n" % header)
        f.write("; from %s.\n" % src_desc)
        f.write("; Do not edit; the overlay assembles against\n")
        f.write("; exactly these addresses.\n")
        for n in whitelist:
            f.write("%-12s equ     0%04xH\n" % (n, syms[n]))
        if header == "sciovl.inc":
            # hs_save: the swap stub's save slot for
            # have_src (VARSAVE + its offset in the saved
            # block; see swstub.z80).  While another
            # overlay is resident, have_src's own address
            # may hold that overlay's image bytes, so the
            # second/third overlays read and write the
            # flag through this slot; the stub's restore
            # installs it into SCIOVL on the way back.
            f.write("%-12s equ     0%04xH\n"
                    % ("hs_save", 0xDB22 + (syms["have_src"] - 0xCE60)))
    print("mkovlbase: %d symbols -> %s" % (len(whitelist), out_path))


if __name__ == "__main__":
    main()
