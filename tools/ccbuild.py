#!/usr/bin/env python3
# ccbuild.py - CC (full K&R C compiler) packaging pipeline.
#
# First generation is a host cross-build: gcc compiles
# the preprocessor sources (src/cpp00.c..cpp05.c +
# src/cpphost.c) into a host CPP and the compiler
# sources (src/cc00.c..cc37.c minus the split-out
# cc05.c..cc08.c, + src/hostplat.c) into a host CC;
# the host CPP preprocesses every TU (compiler,
# preprocessor, platform layers, library, sample)
# and the host CC compiles the result into TOSOBJ 1
# objects.  pasmo assembles the runtime
# (src/ccrt.z80) and the overlay manager
# (tools/ccovl.z80.tmpl), and tools/tlink.py links
# the resident image (CC, load 0x4000), the 13
# overlay files (CC1.OVL..CCD.OVL, seat 0xC000, cap
# 6144 bytes) and the standalone CPP command
# (load 0x4000, truncated ccrt_cc runtime).
# From the second generation on, the on-machine
# CPP+CC pair is the canonical compiler
# (self-regeneration; see docs/programs/cc.md and
# docs/programs/cpp.md).
#
# Requirements: python3, a host C compiler (gcc; override
# with $GCC) and pasmo (override with $PASMO, as build.sh
# does).  Outputs go to build/cc/ (CC, CCn.OVL, library
# objects/headers staging, LINK.LST, cc-sizes.txt).
# Grouping: resident TUs + overlay groups chosen from the
# dynamic call graph.
import atexit, os, re, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(
    os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")
OUT = os.path.join(ROOT, "build", "cc")
OBJ = os.path.join(OUT, "obj")
TLINK = os.path.join(ROOT, "tools", "tlink.py")
TMPL = os.path.join(ROOT, "tools", "ccovl.z80.tmpl")
PASMO = os.environ.get("PASMO", "pasmo")
GCC = os.environ.get("GCC", "gcc")

RESIDENT_TUS = ["cc01", "cc02", "cc03", "cc04", "cc13"]
# 13 groups: the preprocessor split (2026-12-17)
# removed the old cc05+cc07 group whole and the
# cc06+cc08 half of another.  cc32 (peephole
# second half) sat with cc33+cc34 until the
# optimizer peephole growth (2026-12-20) pushed
# that group over the seat cap; it now rides
# with cc36 and its three entry points are
# cross-overlay stubs.  cc10 moved from the toscold
# group to cc12's group when toscold grew for the
# file-specification unification (2026-12-22: FS2
# hierarchical paths in CC/CPP pushed that group
# over the seat cap).
GROUPS = [
    ["cc12", "cc10"],
    ["cc14", "cc29"],
    ["cc20", "cc11"],
    ["cc18", "cc15"],
    ["cc22", "cc23"],
    ["cc27", "cc25", "cc26"],
    ["cc30", "toscold"],
    ["cc33", "cc34"],
    ["cc24", "cc19", "cc21"],
    ["cc17", "cc16", "cc28"],
    ["cc35", "cc09"],
    ["cc36", "cc32"],
    ["cc37", "cc31"],
]
SEAT = 0xC000              # overlay seat 0xC000..0xD7FF
SEAT_TOP = 0xD800          # stack 0xD800..0xDFFF
SEAT_CAP = SEAT_TOP - SEAT  # 6144
RESIDENT_CAP = SEAT - 0x4000

def run(cmd, **kw):
    print("+", " ".join(cmd))
    subprocess.run(cmd, check=True, **kw)

def parse_obj(path):
    txt = open(path).read()
    size = int(re.search(r"^SIZE (\d+)", txt, re.M).group(1))
    pub = {m.group(1): int(m.group(2)) for m in
           re.finditer(r"^SYM (\S+) (\d+) PUB", txt, re.M)}
    ext = re.findall(r"^EXT (\S+)", txt, re.M)
    # asm-wrapped modules (tosplat) reference externs
    # by REL alone, with no EXT line; the compiler
    # now emits EXT only for referenced symbols, so
    # scan REL names too or cc_main loses its stub.
    ext += [s for s in re.findall(
        r"^REL \d+ \S+ (\S+)", txt, re.M)
        if s not in pub]
    return size, pub, ext

def lst_syms(lstpath):
    syms = {}
    for line in open(lstpath):
        parts = line.split()
        if len(parts) >= 3 and parts[1] == "EQU":
            try:
                syms[parts[0]] = int(parts[2].rstrip("Hh"), 16)
            except ValueError:
                pass
    return syms

def reloc_marks(srcpath, data, base=0x4000):
    # Multi-ORG difference scan (the mkreloc method):
    # reassemble the source at base+0x100 and base+0x200;
    # a byte that moves by exactly the page delta is the
    # high byte of an image-relative value.  Returns the
    # sorted offsets.  Any other difference is fatal --
    # it cannot be expressed as a page relocation.
    text = open(srcpath).read()
    pat = re.compile(r"(?im)^(\s*org\s+)0?%xh\b" % base)
    if len(pat.findall(text)) != 1:
        raise SystemExit(
            "ccbuild: %s: expected one org %04xh"
            % (srcpath, base))
    variants = []
    for delta in (0x100, 0x200):
        vtext = pat.sub(
            r"\g<1>0%04xh" % (base + delta), text, count=1)
        vsrc = srcpath + ".reloc%d.z80" % delta
        vbin = vsrc + ".bin"
        open(vsrc, "w").write(vtext)
        try:
            run([PASMO, vsrc, vbin])
            variants.append(open(vbin, "rb").read())
        finally:
            for f in (vsrc, vbin):
                if os.path.exists(f):
                    os.remove(f)
    if any(len(v) != len(data) for v in variants):
        raise SystemExit(
            "ccbuild: %s: variant size differs" % srcpath)
    marks = []
    for i, b in enumerate(data):
        d1 = (variants[0][i] - b) & 0xFF
        d2 = (variants[1][i] - b) & 0xFF
        if d1 == 0 and d2 == 0:
            continue
        if d1 == 1 and d2 == 2:
            marks.append(i)
        else:
            raise SystemExit(
                "ccbuild: %s: unclassifiable difference "
                "at offset %d (%02x -> %02x/%02x)"
                % (srcpath, i, b, variants[0][i],
                   variants[1][i]))
    return marks

def mkobj(binpath, lstpath, outpath, module, base=0x4000,
          extra=(), srcpath=None, entry_ext="main"):
    # Wrap an assembled binary as TOSOBJ 1.  With the
    # default base, exports are labels starting with "__"
    # plus extra names; symbols >= 0x9000 are emitted ABS
    # (scratch tables) and crt_main_call becomes EXT main +
    # REL.  The module is BASE REL: internal references
    # become RELB bitmap records found by the multi-ORG
    # difference scan, so TLINK --reloc / -r can emit a
    # TOSR image and the runtime works at any page (the
    # flat link at 0x4000 is byte-identical to before).
    # With an explicit base, only extra names export and
    # the module stays absolute (fixed-seat overlays).
    data = open(binpath, "rb").read()
    syms = lst_syms(lstpath)
    base_line = ("BASE REL" if base == 0x4000
                 else "BASE 0x%04x" % base)
    lines = ["TOSOBJ 1", "MODULE " + module,
             base_line, "SIZE %d" % len(data)]
    for i in range(0, len(data), 32):
        lines.append("DATA " + data[i:i + 32].hex().upper())
    if base == 0x4000:
        for name in sorted(syms):
            if name.startswith("__") or name in extra:
                addr = syms[name]
                if addr >= 0x9000:
                    lines.append("SYM %s %d ABS" % (name, addr))
                elif 0x4000 <= addr < 0x4000 + len(data):
                    lines.append("SYM %s %d PUB"
                                 % (name, addr - 0x4000))
        if "crt_main_call" in syms:
            lines.append("EXT " + entry_ext)
            lines.append("REL %d A16 %s 0"
                         % (syms["crt_main_call"] - 0x4000 + 1,
                            entry_ext))
        if srcpath is None:
            raise SystemExit(
                "ccbuild: mkobj %s needs srcpath for the "
                "relocation scan" % module)
        marks = reloc_marks(srcpath, data)
        bitmap = bytearray((len(data) + 7) // 8)
        for off in marks:
            bitmap[off // 8] |= 0x80 >> (off % 8)
        # RELB chunks of 48 bitmap bytes keep object
        # lines under the machine linker's 127-char cap.
        for i in range(0, len(bitmap), 48):
            chunk = bytes(bitmap[i:i + 48])
            if any(chunk):
                lines.append("RELB 64 %d %s"
                             % (i * 8, chunk.hex().upper()))
    else:
        for name in sorted(extra):
            if name not in syms:
                raise SystemExit("ccbuild: no symbol " + name)
            addr = syms[name]
            if not (base <= addr < base + len(data)):
                raise SystemExit(
                    "ccbuild: %s outside image" % name)
            lines.append("SYM %s %d PUB" % (name, addr - base))
    lines.append("END")
    open(outpath, "w").write("\n".join(lines) + "\n")
    print(outpath, len(data))

def build_host(name, sources):
    # The host compiler must be executable.  On Android
    # shared storage (Termux) the work tree is mounted
    # noexec, so build/cc/cc_host cannot run there
    # (Permission denied).  Build it in a temp dir
    # instead; if that dir is also noexec, try the
    # next candidate.
    cands = []
    for d in (os.environ.get("TMPDIR"),
              tempfile.gettempdir(),
              os.path.expanduser("~")):
        if d and d not in cands:
            cands.append(d)
    last = None
    for d in cands:
        try:
            td = tempfile.mkdtemp(prefix=name + "-", dir=d)
        except OSError as e:
            last = e
            continue
        atexit.register(shutil.rmtree, td, ignore_errors=True)
        exe = os.path.join(td, name)
        run([GCC, "-O1", "-w", "-o", exe] + sources)
        try:
            # probe: no args exits nonzero, but a noexec
            # mount raises PermissionError before that
            subprocess.run([exe], stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL)
        except OSError as e:
            last = e
            continue
        return exe
    raise SystemExit(
        "ccbuild: no executable temp dir for host tools "
        "(tried %s): %s" % (", ".join(cands), last))

def main():
    os.makedirs(OBJ, exist_ok=True)
    # host preprocessor + compiler (first generation)
    cpp_host = build_host(
        "cpp_host",
        [f"{SRC}/cpp{i:02d}.c" for i in range(6)] +
        [f"{SRC}/cpphost.c"])
    cc_host = build_host(
        "cc_host",
        [f"{SRC}/cc{i:02d}.c" for i in range(38)
         if i not in (5, 6, 7, 8)] +
        [f"{SRC}/hostplat.c"])

    def compile_tu(src_path, obj_path, opt=None):
        # CPP first, then CC on the preprocessed
        # text: the same two steps the on-machine
        # flow runs.  The .i keeps the TU basename
        # so the MODULE name is unchanged.
        base = os.path.splitext(
            os.path.basename(src_path))[0]
        i_path = os.path.join(OBJ, base + ".i")
        run([cpp_host, src_path, i_path])
        run([cc_host] + ([opt] if opt else []) +
            [i_path, obj_path])

    tus = [f"cc{i:02d}" for i in range(38)
           if i not in (5, 6, 7, 8)] + \
        ["tosplat", "toscold", "ccovl", "stdio", "stdiof",
         "printf",
         "string", "stdlib", "malloc", "ctype", "string2",
         "fem",
         "util", "util2", "scanf", "strtod",
         "lowio", "stdiox", "fprintf", "stdioy",
         "time",
         "scheme", "scmlib",
         "fcore", "fcore2",
         "math", "math2", "math3"]
    # CC, CPP and the CLIB.A members are built -Os
    # (2026-12-20): the optimizer growth pushed
    # cc.d88 past capacity, and the size form
    # recovers about 700 bytes across these TUs.
    # Everything else stays at the -O1 default.
    os_tus = set(tu for tu in tus
                 if tu.startswith("cc") or
                 tu in ("tosplat", "toscold", "ccovl",
                        "stdio", "stdiof", "printf",
                        "string", "fem"))
    for tu in tus:
        compile_tu(f"{SRC}/{tu}.c", f"{OBJ}/{tu}.obj",
                   "-Os" if tu in os_tus else None)
    # the preprocessor itself, for the on-machine
    # CPP command linked below
    cpp_tus = [f"cpp{i:02d}" for i in range(6)] + \
        ["cppplat"]
    for tu in cpp_tus:
        compile_tu(f"{SRC}/{tu}.c", f"{OBJ}/{tu}.obj",
                   "-Os")
    compile_tu(f"{SRC}/ccsample.c",
               f"{OBJ}/ccsample.obj")
    # DDMAP exec proof image (shelf B9,
    # 2026-12-25): puts-only CC program linked
    # below as a TOSR image small enough for a
    # SYS: run from the released pool seat.
    compile_tu(f"{SRC}/cchello.c",
               f"{OBJ}/cchello.obj")
    compile_tu(f"{SRC}/mathsample.c",
               f"{OBJ}/mathsample.obj")
    compile_tu(f"{SRC}/mathsample2.c",
               f"{OBJ}/mathsample2.obj")
    # clib full-set self-tests (2026-12-18): two
    # programs, non-file and file/low-level, linked
    # below once the archives exist.
    compile_tu(f"{SRC}/clibtst.c",
               f"{OBJ}/clibtst.obj")
    # -Os: CLIBTST2 sits at its CFIO pool seat cap;
    # the CLIB.A members' -Os helper member costs
    # 34 bytes and this recovers 8 of them
    compile_tu(f"{SRC}/clibtst2.c",
               f"{OBJ}/clibtst2.obj", "-Os")
    compile_tu(f"{SRC}/clibtst3.c",
               f"{OBJ}/clibtst3.obj")
    compile_tu(f"{SRC}/clibtst4.c",
               f"{OBJ}/clibtst4.obj")
    # CC codegen regression self-test
    # (2026-12-19): local array >127 bytes,
    # b + i decay, buf[len++] crossing 256.
    # -Os on purpose: CCTST covers the frameless
    # __enter0 prologue (broken until 2026-12-22,
    # it returned to the saved IX value).
    compile_tu(f"{SRC}/cctst.c",
               f"{OBJ}/cctst.obj", "-Os")
    # FEM self-test (2026-12-24): EMM extent and
    # malloc fallback round-trips (src/femtst.c)
    compile_tu(f"{SRC}/femtst.c",
               f"{OBJ}/femtst.obj")
    # C versions of the small filter tools, beside
    # the Z80 and WICS versions (docs/programs/
    # c-tools.md); linked below once CLIB.A exists.
    for tu in ["ccat", "cwc", "cgrep", "sxfer", "sxferx", "sxferz", "sxferk", "scmsamp",
               "cobase", "cobase2", "cobase3", "cobase4", "m4", "m4b",
               "m4c", "m4d", "m4e", "m4f", "m4g", "m4h",
               "rgedit", "rgedit2", "rgedit3",
               "rgedit4", "tupl", "tupl2", "tiad", "tiad2", "tiad3", "tiad4", "tiad5", "tiad6", "tiad7",
               "tpython",
               "tpython2", "tpython3",
               "tpython4", "tpython5",
               "tpython6", "tpython7", "tpython8",
               "tforth", "tforth2",
               "tforth3", "tforth4", "tforth5",
               "tforth6", "tforth7",
               "thsp", "thsp2", "thsp3",
               "thsp4", "thsp5", "thsp6",
               "thsp7", "thsp8",
               "tjulia", "tjulia2", "tjulia3",
               "tjulia4", "tjulia5", "tjulia6",
               "tjulia7", "tjulia8", "tjulia9",
               "tjulia10", "tjulia11", "tjulia12",
               "tjulia13", "tjulia14", "tjulia15", "tjulia16", "tjulia17", "tjulia18", "tjulia19", "tjulia20", "tjulia21", "tjulia22", "tjulia23", "tjulia24",
               "tjulia25", "tjulia26", "tjulia27", "tjulia28", "tjulia29", "tjulia30", "tjulia31",
               "tjulia32", "tjulia33", "tjulia34",
               "tjulia35", "tjulia36", "tjulia37", "tjulia38", "tjulia39", "tjulia40", "tjulia41", "tjulia42", "tjulia43", "tjulia44", "tjulia45", "tjulia46",
               "tjulia47", "tjulia48", "tjulia49",
               "tjulia50", "tjulia51", "tjulia52",
               "tjulia53", "tjulia54", "tjulia55",
               "tjulia56", "tjulia57", "tjulia58", "tjulia59",
               "tjulia60", "tjulia61", "tjulia62",
               "tjulia63", "tjulia64", "tjulia65",
               "tjulia66", "tjulia67",
               "tjuliaovl",
               "tprolog", "tprolog2",
               "tprolog3", "tprolog4", "tprolog5",
               "tprolog6", "tprolog7",
               "tprolog8", "tprolog9",
               "tprolog10", "tprolog11",
               "tprolog12", "tprolog13",
               "tprolog14", "tprolog15",
               "tprolog16", "tprologovl",
               "tpjs", "tash", "tash2", "tash3",
               "tash4", "tash5", "tash6",
               "tash7", "tash8", "tash9",
               "tash10", "tash11", "tash12",
               "tash13", "tash14", "tash15",
               "tash16", "tash17", "tash18",
               "tash19", "tash20", "tash21",
               "tash22", "tash23", "tash24",
               "tashglob", "tashovl",
               "tpjs2", "tpjs3", "tpjs4",
               "tpjs5", "tpjs6", "tpjs7", "tpjs8",
               "tlua", "tlua2",
               "tlua3", "tlua4", "tlua5",
               "tlua6", "tlua7", "tlua8",
               "tlua9", "tlua10", "tlua11", "tlua12",
               "tlua13", "tlua14", "tlua15", "tlua16",
               "tluaovl", "tcasl", "tcasl2", "tcasl3", "tcasl4",
               "tgo", "tgo2", "tgo3", "tgo4", "tgo5", "tgo6",
               "tgo7", "tgo8", "tgo9", "tgo10", "tgo11",
               "tgo12", "tgo13", "tgo14", "tgo15", "tgo16",
               "tgo17", "tgo18", "tgo19", "tgo20", "tgoovl",
               "terl", "terl2", "terl3", "terl4", "terl5",
               "terl6", "terl7", "terl8", "terl9",
               "terl10", "terl11", "terl12", "terl13",
               "terlovl", "terl14", "terl15",
               "toz", "toz2", "toz3", "toz4",
               "toz5", "toz6", "toz7", "toz8",
               "toz9", "toz10", "toz11", "toz12",
               "toz13", "tozovl",
               "tlucid", "tlucid2", "tlucid3",
               "tlucid4",
               "trust", "trust2", "trust3",
               "trust4", "trust5", "trust6",
               "trust7", "trust8", "trust9",
               "trust10", "trust11", "trust12",
               "trust13", "trust14", "trust15",
               "trust16", "trust17", "trust18",
               "trust19", "trust20", "trust21", "trustovl",
               "tclas", "tclas2",
               "tclas3", "tclas4", "tclas5", "tclas6", "tclas7",
               "tclas8", "tclas9", "tclas10",
               "tclasa", "tclasb", "tclasc", "tclasd",
               "tclas11",
               "tcobol", "tfort", "tpascal",
               "lint", "lint2", "fmt", "prof", "prof2", "toolio",
               "kprof",
               "sdbg", "sdbg2", "rexec", "cfiler",
               "cfiler2", "cfiler3", "devctrl",
               "devctrl2", "dterm", "gfxctl"]:
        # THSP stays at -O1: its buffers are sized
        # to fit the seat plus stack margin at -O1
        # (assert below).  The -Os crash seen here
        # (interactive mes 12, STOP B DFB7 on xmil,
        # 2026-12-21) was the broken __enter0
        # helper, fixed 2026-12-22; all-Os THSP
        # runs mes on xmil after the fix.
        compile_tu(f"{SRC}/{tu}.c", f"{OBJ}/{tu}.obj",
                   "-Os" if tu.startswith("tjulia")
                   or tu.startswith("tlua")
                   or tu.startswith("tcasl")
                   or tu.startswith("tgo")
                   or tu.startswith("terl")
                   or tu.startswith("toz")
                   or tu.startswith("tlucid")
                   or tu.startswith("trust")
                   or tu == "devctrl"
                   or tu == "dterm"
                   or (tu.startswith("tpython")
                       and tu != "tpython2")
                   or tu.startswith("tpjs")
                   or (tu.startswith("tclas")
                       and tu not in ("tclas3",
                                      "tclas8"))
                   else None)
    # ccrt full (library) and truncated (CC resident:
    # cut the CFIO/signal/exec tail, library-only)
    run([PASMO, f"{SRC}/ccrt.z80", f"{OUT}/ccrt.bin",
         f"{OUT}/ccrt.lst"])
    mkobj(f"{OUT}/ccrt.bin", f"{OUT}/ccrt.lst",
          f"{OBJ}/ccrt.obj", "ccrt",
          extra=("setjmp", "longjmp"),
          srcpath=f"{SRC}/ccrt.z80")
    lines = open(f"{SRC}/ccrt.z80").read().splitlines(True)
    # sccrt: the SCC crt (SCCRT.OBJ, 2026-12-24).
    # Same CC runtime helpers as CCRT.OBJ (the
    # __enter/__leave frame helpers and arithmetic
    # the CC library members reference), but the
    # entry initialises the CC runtime cells
    # (crt_sp for __exit, crt_argbuf for __argbuf)
    # and then calls the SCC module's own runtime
    # entry __scc_entry instead of main: the SCC
    # rtentry zeroes the globals heap, runs the
    # Scheme/CFIO preload hook and fetches
    # argc/argv itself.  Linking plain CCRT.OBJ
    # first would skip all of that.  Link order:
    # SCCRT.OBJ, SCC module(s), CLIB4/3/2.A,
    # CLIB.A, MATHLIB.A, SCCLIB.A (CC names win
    # the collisions; SCC-only names still come
    # from SCCLIB.A).
    scc_lines = "".join(lines)
    old = """        ld      a, (hl)         ; argc
        ld      e, a
        ld      d, 0
        inc     hl              ; argv table
        push    hl              ; argv
        push    de              ; argc
crt_main_call:
        call    main
        pop     bc
        pop     bc
"""
    assert scc_lines.count(old) == 1
    scc_lines = scc_lines.replace(
        old, "crt_main_call:\n"
             "        call    __scc_entry     ; SCC rtentry:\n"
             "                                ; heap zero, hook,\n"
             "                                ; main(argc, argv)\n")
    assert scc_lines.count("main            equ     0\n") == 1
    scc_lines = scc_lines.replace(
        "main            equ     0\n",
        "__scc_entry     equ     0\n")
    open(f"{OUT}/sccrt.z80", "w").write(scc_lines)
    run([PASMO, f"{OUT}/sccrt.z80",
         f"{OUT}/sccrt.bin", f"{OUT}/sccrt.lst"])
    mkobj(f"{OUT}/sccrt.bin", f"{OUT}/sccrt.lst",
          f"{OBJ}/sccrt.obj", "sccrt",
          extra=("setjmp", "longjmp"),
          srcpath=f"{OUT}/sccrt.z80",
          entry_ext="__scc_entry")
    cut = next(i for i, l in enumerate(lines)
               if "CFIO loader" in l)
    # ccrt_cc own stack: a TMAKE child enters on
    # SP=0xC600, and CC's compile call chain is
    # about 2 KB deep (min SP 0xD81E from the
    # shell stack), so on the executor stack it
    # overwrites the CC resident image below
    # 0xC600 (measured 2026-12-24: TMAKE recipe
    # CC produced no object and RD0 was lost).
    # The entry SP (return slot) is already saved
    # in crt_sp; __exit restores it, and the
    # normal return path gets the same restore
    # here.  A fixed stack top ABOVE the entry
    # SP is fatal, though: pushes descend through
    # the caller's frames and the return slot
    # itself.  That was the PM nested-2 STOP B
    # (2026-12-25): TISH launches CC on the shell
    # stack (entry SP just below 0xE000, return
    # slot = PM trampoline), the old unconditional
    # SP=0xDFFE stack overwrote that slot, and
    # CC's exit RET jumped wild (PC=0x0E01).
    # The shell-top fallback below is therefore
    # taken only when the entry SP is below the
    # executor seat (the TMAKE form, whose caller
    # snapshots its stack fragment); otherwise
    # the entry stack itself is kept, so pushes
    # stay below the return slot.
    cc_lines = "".join(lines[:cut - 1])
    old = ("        ld      (crt_sp), sp    ; shell return slot,\n"
           "                                ; for __exit\n")
    assert cc_lines.count(old) == 1
    # Stack room: the shell stack top 0xDFFE leaves
    # only 2 KB above the overlay seat, and CC
    # compiling a struct-heavy TU (tpython.c
    # val_str: else-if chain + nested call args)
    # overruns it into the seat and crashes
    # (measured 2026-12-25, STOP B with SP in the
    # seat).  The low free zone 0x0700-0x19FF
    # (spec 3.7.8) gives 4.8 KB: use SP=0x1A00
    # unless the dd-mmap ledger shows a
    # non-reservation entry overlapping the zone
    # (a ledger resident such as RMM/BLINK sits
    # there), in which case fall back as above:
    # 0xDFFE only for a below-seat entry SP, the
    # entry stack otherwise.
    cc_stack = (
        "        ld      a, (01a00h)     ; own stack (ccrt_cc)\n"
        "        cp      'D'             ; dd-mmap meta?\n"
        "        jr      nz, crt_cc_low\n"
        "        ld      a, (01a04h)\n"
        "        cp      3\n"
        "        jr      nz, crt_cc_low\n"
        "        ld      hl, 01a00h + 96 + 10\n"
        "        ld      c, 20           ; directory entries\n"
        "crt_cc_scan:\n"
        "        push    hl\n"
        "        ld      de, 4           ; start -> flags\n"
        "        add     hl, de\n"
        "        ld      a, (hl)\n"
        "        pop     hl\n"
        "        and     16              ; reservation: skip\n"
        "        jr      nz, crt_cc_next\n"
        "        ld      a, (hl)         ; start block\n"
        "        cp      01ah\n"
        "        jr      nc, crt_cc_next ; above the zone\n"
        "        push    hl\n"
        "        inc     hl\n"
        "        inc     hl              ; size low\n"
        "        add     a, (hl)         ; end block (approx:\n"
        "        pop     hl              ; size high ignored,\n"
        "        cp      8               ; entries here are\n"
        "        jr      c, crt_cc_next  ; small residents)\n"
        "        ld      hl, (crt_sp)    ; occupied: fall back\n"
        "        ld      de, 0c600h\n"
        "        or      a\n"
        "        sbc     hl, de\n"
        "        jr      c, crt_cc_shelltop\n"
        "        ld      sp, (crt_sp)    ; entry stack: pushes\n"
        "                                ; below the return slot\n"
        "        jr      crt_cc_sp\n"
        "crt_cc_shelltop:\n"
        "        ld      sp, 0dffeh      ; TMAKE form: shell top\n"
        "        jr      crt_cc_sp\n"
        "crt_cc_next:\n"
        "        ld      de, 20\n"
        "        add     hl, de\n"
        "        dec     c\n"
        "        jr      nz, crt_cc_scan\n"
        "crt_cc_low:\n"
        "        ld      sp, 01a00h      ; low free zone top\n"
        "crt_cc_sp:\n")
    cc_lines = cc_lines.replace(
        old, old + cc_stack)
    old = ("        ld      (hl), a         ; exit code cell\n"
           "        ret\n")
    assert cc_lines.count(old) == 1
    cc_lines = cc_lines.replace(
        old, "        ld      (hl), a         ; exit code cell\n"
             "        ld      sp, (crt_sp)    ; entry stack\n"
             "        ret\n")
    open(f"{OUT}/ccrt_cc.z80", "w").write(cc_lines)
    run([PASMO, f"{OUT}/ccrt_cc.z80",
         f"{OUT}/ccrt_cc.bin", f"{OUT}/ccrt_cc.lst"])
    mkobj(f"{OUT}/ccrt_cc.bin", f"{OUT}/ccrt_cc.lst",
          f"{OBJ}/ccrt_cc.obj", "ccrt_cc",
          srcpath=f"{OUT}/ccrt_cc.z80")
    # ccrt_cpp: ccrt_cc plus an own stack.  The
    # shell stack top (0xDFFE) leaves only the
    # 128-byte room above the FSMOD module seat
    # (0xD000), and CPP's call chain (preprocess
    # -> expand_into's 1.4 KB frame -> FS service)
    # overruns it, overwriting the module tail
    # (measured 2026-12-23: file open stopped in
    # the work page, -V/usage were fine).  Stack
    # top 0xC600 is the TISH/TMAKE executor seat
    # start: below it is free in every launch
    # form (monitor, TISH, TMAKE child), and the
    # CPP image must end below it (asserted at
    # the CPP link below).  The switch is
    # conditional: a TMAKE child already runs on
    # SP=0xC600 with its return slot at 0xC5FE,
    # and resetting SP would let CPP's stack
    # overwrite that slot; only a higher entry
    # SP (the shell stack) is moved down.
    # __exit already
    # restores crt_sp; the normal return path
    # gets the same restore here.
    cpp_lines = "".join(lines[:cut - 1])
    old = ("        ld      (crt_sp), sp    ; shell return slot,\n"
           "                                ; for __exit\n")
    assert cpp_lines.count(old) == 1
    cpp_lines = cpp_lines.replace(
        old, old + "        ld      hl, 0           ; own stack (ccrt_cpp):\n"
                   "        add     hl, sp          ; move down to 0xC600\n"
                   "        ld      de, 0c601h      ; only when entry SP\n"
                   "        or      a               ; is above it (shell\n"
                   "        sbc     hl, de          ; stack); a TMAKE\n"
                   "        jr      c, crt_cpp_sp   ; child keeps its SP\n"
                   "        ld      sp, 0c600h\n"
                   "crt_cpp_sp:\n")
    old = ("        ld      (hl), a         ; exit code cell\n"
           "        ret\n")
    assert cpp_lines.count(old) == 1
    cpp_lines = cpp_lines.replace(
        old, "        ld      (hl), a         ; exit code cell\n"
             "        ld      sp, (crt_sp)    ; shell stack\n"
             "        ret\n")
    open(f"{OUT}/ccrt_cpp.z80", "w").write(cpp_lines)
    run([PASMO, f"{OUT}/ccrt_cpp.z80",
         f"{OUT}/ccrt_cpp.bin", f"{OUT}/ccrt_cpp.lst"])
    mkobj(f"{OUT}/ccrt_cpp.bin", f"{OUT}/ccrt_cpp.lst",
          f"{OBJ}/ccrt_cpp.obj", "ccrt_cpp",
          srcpath=f"{OUT}/ccrt_cpp.z80")
    # ccrt_m4: cut the signal/exec/SCMCORE tail
    # (M4 needs the CFIO entries but none of
    # those, and its image must end below the
    # 0x9000 CFIO pool seat).  B32 (2026-12-28)
    # also cuts the sections M4 never calls --
    # bitfields, peek16/poke16, keyin, the
    # SHLSVC/fs/blk services and the CFIO
    # setup/select/flush entries (M4 is
    # single-handle and never flushes) -- and
    # moves the CFIO loader's directory buffer
    # onto the pool seat itself: the scan
    # extracts the .CFIO entry's start/size
    # into registers before the load overwrites
    # 0x9000, so the 256-byte buffer need not
    # ride in the image.  Together these fund
    # eval's bitwise/shift/** operators and
    # the shift/translit/errprint/m4exit
    # builtins under the seat cap.  cc_fail
    # (in the cut fs section) is kept as a
    # stub: the CFIO gate jumps to it.
    cut = next(i for i, l in enumerate(lines)
               if "signal: HOOKSV" in l)
    m4_lines = lines[:cut - 1]
    def m4_cut(start, end):
        nonlocal m4_lines
        a = next(i for i, l in enumerate(m4_lines)
                 if start in l)
        b = next(i for i, l in enumerate(m4_lines)
                 if end in l)
        assert a < b, (start, end)
        m4_lines = m4_lines[:a] + m4_lines[b:]
    m4_cut("; ---- bitfields ----",
           "; CC platform")
    m4_cut("__cc_peek16:", "; ---- console ----")
    m4_cut("__cc_keyin:", "; __cc_getlin")
    m4_cut("; ---- shell services",
           "; ---- CFIO loader")
    m4_cut("; __cc_cfio_setup:", "__cc_cfio_getc:")
    m4_cut("; __cc_cfio_flush:", "__cc_cfio_putc:")
    i = next(i for i, l in enumerate(m4_lines)
             if "; ---- CFIO loader" in l)
    m4_lines = (m4_lines[:i] +
                ["cc_fail:\n"
                 "        ld      hl, 0ffffh\n"
                 "        ret\n"] +
                m4_lines[i:])
    m4_text = "".join(m4_lines)
    assert m4_text.count(
        "cc_dirbuf:      ds      256\n") == 1
    m4_text = m4_text.replace(
        "cc_dirbuf:      ds      256\n",
        "cc_dirbuf       equ     09000h"
        "  ; pool seat (see above)\n")
    open(f"{OUT}/ccrt_m4.z80", "w").write(m4_text)
    run([PASMO, f"{OUT}/ccrt_m4.z80",
         f"{OUT}/ccrt_m4.bin", f"{OUT}/ccrt_m4.lst"])
    mkobj(f"{OUT}/ccrt_m4.bin", f"{OUT}/ccrt_m4.lst",
          f"{OBJ}/ccrt_m4.obj", "ccrt_m4",
          srcpath=f"{OUT}/ccrt_m4.z80")
    # ccrt_cobase: cut long/bitfield/GRAM/signal
    # the SCMCORE/setjmp/RTC tail (COBASE B31
    # needs CFIO + exec stub but none of those,
    # and its image must end below the 0x9000
    # CFIO pool seat).
    sig = next(i for i, l in enumerate(lines)
               if "signal: HOOKSV" in l)
    exe = next(i for i, l in enumerate(lines)
               if "exec launch stub" in l)
    cut = next(i for i, l in enumerate(lines)
               if "SCMCORE gate" in l)
    lng = next(i for i, l in enumerate(lines)
               if "long (32-bit) operations" in l)
    plt = next(i for i, l in enumerate(lines)
               if "CC platform / library" in l)
    grm = next(i for i, l in enumerate(lines)
               if l.startswith("; ---- GRAM"))
    svc = next(i for i, l in enumerate(lines)
               if "shell services (SHLSVC" in l)
    # COBASE calls no __cc_fs_* / __cc_svc_check
    # entry (only blk_read, CFIO, conout, getlin,
    # peek and the exec stub, which needs
    # cc_svc_ensure): cut those entries too.
    # -Os is NOT used for the COBASE TUs: measured
    # 2026-12-26, -Os miscompiles cobase/cobase2/
    # cobase4 (STOP B / crash / hang on xmil).
    # COBASE also calls no __cc_poke / poke16 /
    # keyin entry: cut those too (peek/peek16
    # stay: the .tables scan reads DIRBUF).
    pok = next(i for i, l in enumerate(lines)
               if l.startswith("__cc_poke:"))
    pk16 = next(i for i, l in enumerate(lines)
                if l.startswith("__cc_peek16:"))
    pk16b = next(i for i, l in enumerate(lines)
                 if l.startswith("__cc_poke16:"))
    con = next(i for i, l in enumerate(lines)
               if l.startswith("__cc_conout:"))
    key = next(i for i, l in enumerate(lines)
               if l.startswith("__cc_keyin:"))
    get = next(i for i, l in enumerate(lines)
               if l.startswith("__cc_getlin:"))
    fsc = next(i for i, l in enumerate(lines)
               if l.startswith("__cc_svc_check:"))
    blk = next(i for i, l in enumerate(lines)
               if "block read/write by drive" in l)
    open(f"{OUT}/ccrt_cobase.z80", "w").write(
        "".join(lines[:lng - 1] +
                lines[plt - 2:pok] +
                lines[pk16:pk16b] +
                lines[con:key] +
                lines[get:grm - 1] +
                lines[svc - 2:fsc] +
                # cc_fail lives in the cut FS
                # entries but the CFIO entries
                # still jump to it
                ["cc_fail:\n"
                 "        ld      hl, 0ffffh\n"
                 "        ret\n"] +
                lines[blk - 1:sig - 1] +
                lines[exe - 1:cut - 1]))
    run([PASMO, f"{OUT}/ccrt_cobase.z80",
         f"{OUT}/ccrt_cobase.bin",
         f"{OUT}/ccrt_cobase.lst"])
    mkobj(f"{OUT}/ccrt_cobase.bin",
          f"{OUT}/ccrt_cobase.lst",
          f"{OBJ}/ccrt_cobase.obj", "ccrt_cobase",
          srcpath=f"{OUT}/ccrt_cobase.z80")
    # Strip ccrt_m4 PUB symbols the M4 modules do
    # not reference: the on-machine TLINK global
    # table is 20 bytes per PUB, and the full
    # 138-symbol table pushed the M4 link span
    # past the staged-image limit (IMAGE TOO BIG,
    # measured 2026-12-24).  Internal references
    # are absolute, so unreferenced PUBs are dead
    # weight in the shipped CCRTM4.OBJ kit too.
    refs = set()
    for tu in ("m4", "m4b", "m4c", "m4d", "m4e",
               "m4f", "m4g", "m4h"):
        txt = open(f"{OBJ}/{tu}.obj").read()
        refs |= set(re.findall(r"^EXT (\S+)", txt, re.M))
        refs |= set(re.findall(r"^REL \d+ \S+ (\S+)",
                               txt, re.M))
    path = f"{OBJ}/ccrt_m4.obj"
    kept = []
    for line in open(path):
        m = re.match(r"SYM (\S+) \d+ PUB", line)
        if m and m.group(1) not in refs:
            continue
        kept.append(line)
    open(path, "w").writelines(kept)
    # ccrt_tp: cut the setjmp/RTC tail (TPERL
    # resident must end below its 0x8900 arena
    # (raised from 0x8700 2026-12-24: the OVLA
    # manager locate ate 469B of resident; the
    # value heap 0x8900..0x8FFF shrinks by 512B);
    # the full ccrt tail is library-only).
    cut = next(i for i, l in enumerate(lines)
               if "setjmp/longjmp + RTC" in l)
    open(f"{OUT}/ccrt_tp.z80", "w").write(
        "".join(lines[:cut - 1]))
    run([PASMO, f"{OUT}/ccrt_tp.z80",
         f"{OUT}/ccrt_tp.bin", f"{OUT}/ccrt_tp.lst"])
    mkobj(f"{OUT}/ccrt_tp.bin", f"{OUT}/ccrt_tp.lst",
          f"{OBJ}/ccrt_tp.obj", "ccrt_tp",
          srcpath=f"{OUT}/ccrt_tp.z80")
    # ccrt_tl: ccrt_tp plus the ccrt_cc own
    # stack (low free zone 0x0700-0x19FF,
    # 4.8 KB).  TLUA's overlay seat leaves only
    # 2 KB of shell stack above it, and Lua
    # recursion (exec -> parse -> call) overruns
    # that into the seat (measured 2026-12-25:
    # a function definition corrupted the seat
    # and the next print failed).  Same ledger
    # occupancy check as ccrt_cc.
    tl_lines = "".join(lines[:cut - 1])
    old_sp = ("        ld      (crt_sp), sp    ; shell return slot,\n"
              "                                ; for __exit\n")
    assert tl_lines.count(old_sp) == 1
    tl_lines = tl_lines.replace(old_sp, old_sp + cc_stack)
    old_exit = ("        ld      (hl), a         ; exit code cell\n"
                "        ret\n")
    assert tl_lines.count(old_exit) == 1
    tl_lines = tl_lines.replace(
        old_exit,
        "        ld      (hl), a         ; exit code cell\n"
        "        ld      sp, (crt_sp)    ; entry stack\n"
        "        ret\n")
    open(f"{OUT}/ccrt_tl.z80", "w").write(tl_lines)
    run([PASMO, f"{OUT}/ccrt_tl.z80",
         f"{OUT}/ccrt_tl.bin", f"{OUT}/ccrt_tl.lst"])
    mkobj(f"{OUT}/ccrt_tl.bin", f"{OUT}/ccrt_tl.lst",
          f"{OBJ}/ccrt_tl.obj", "ccrt_tl",
          srcpath=f"{OUT}/ccrt_tl.z80")

    # -Os size helpers as their own archive member:
    # TLINK pulls CCOSRT.OBJ only for -Os objects
    # that reference __enter0/__ixaddr/__sexthl, so
    # O1 programs (M4, CLIBTST2 at their CFIO pool
    # seats) do not grow.
    run([PASMO, f"{SRC}/ccosrt.z80",
         f"{OUT}/ccosrt.bin", f"{OUT}/ccosrt.lst"])
    mkobj(f"{OUT}/ccosrt.bin", f"{OUT}/ccosrt.lst",
          f"{OBJ}/ccosrt.obj", "ccosrt",
          srcpath=f"{SRC}/ccosrt.z80")
    # ccfs2: FS2/ENV/MINFO helpers for the CC/CPP
    # platform layers only (2026-12-22 file-spec
    # unification); a separate module so ccrt_cc
    # consumers (THSP etc.) do not grow.
    run([PASMO, f"{SRC}/ccfs2.z80",
         f"{OUT}/ccfs2.bin", f"{OUT}/ccfs2.lst"])
    mkobj(f"{OUT}/ccfs2.bin", f"{OUT}/ccfs2.lst",
          f"{OBJ}/ccfs2.obj", "ccfs2",
          srcpath=f"{SRC}/ccfs2.z80")
    # rexasm: returning-exec assembly helpers
    # (src/rexec.z80, CLIB2.A member REXASM.OBJ).
    # Position-independent by construction (the C
    # caller passes the module base), so the
    # RELB scan must find no internal absolute
    # reference to mark.
    run([PASMO, f"{SRC}/rexec.z80",
         f"{OUT}/rexasm.bin", f"{OUT}/rexasm.lst"])
    mkobj(f"{OUT}/rexasm.bin", f"{OUT}/rexasm.lst",
          f"{OBJ}/rexasm.obj", "rexasm",
          srcpath=f"{SRC}/rexec.z80")
    # femasm: FEM pool-service helpers (src/fem.z80,
    # CLIB2.A member FEMASM.OBJ), position-independent
    # by the same construction as rexasm.
    run([PASMO, f"{SRC}/fem.z80",
         f"{OUT}/femasm.bin", f"{OUT}/femasm.lst"])
    mkobj(f"{OUT}/femasm.bin", f"{OUT}/femasm.lst",
          f"{OBJ}/femasm.obj", "femasm",
          srcpath=f"{SRC}/fem.z80")
    # sxferser: serial face helpers (src/sxferser.z80),
    # linked only into SXFER and DTERM.
    run([PASMO, f"{SRC}/sxferser.z80",
         f"{OUT}/sxferser.bin", f"{OUT}/sxferser.lst"])
    mkobj(f"{OUT}/sxferser.bin", f"{OUT}/sxferser.lst",
          f"{OBJ}/sxferser.obj", "sxferser",
          srcpath=f"{SRC}/sxferser.z80")

    objs = {tu: parse_obj(f"{OBJ}/{tu}.obj")
            for tu in tus + ["ccrt_cc", "ccrt",
                             "ccosrt", "ccfs2"]}
    owner = {}
    for tu, (size, pub, ext) in objs.items():
        for s in pub:
            owner[s] = tu
    group_of = {}
    for gi, grp in enumerate(GROUPS, 1):
        for tu in grp:
            group_of[tu] = gi
    resident_mods = ["ccrt_cc", "ccfs2", "tosplat",
                     "cc00"] + \
        RESIDENT_TUS + ["ccosrt", "ccovl"]
    # cross-overlay functions: defined in a group,
    # referenced from resident or another group
    cross = {}          # name -> group id
    def scan(tu, mygroup):
        for s in objs[tu][2]:
            o = owner.get(s)
            if o in group_of and group_of[o] != mygroup:
                cross[s] = group_of[o]
    for tu in resident_mods:
        if tu in objs:
            scan(tu, 0)
    for tu, gi in group_of.items():
        scan(tu, gi)
    print("cross-overlay functions:", len(cross))

    # resident layout
    addr = 0x4000
    layout = {}
    for mod in resident_mods:
        layout[mod] = addr
        addr += objs[mod][0]
    manager_org = addr
    tmpl = open(TMPL).read()
    def assemble_manager(org, seat):
        src = tmpl.replace("@ORG@", "0%04xh" % org) \
                  .replace("@SEAT@", "0%04xh" % seat) \
                  .replace("@NOVL@", str(len(GROUPS))) \
                  .replace("@SELF@", "CC        ").replace("@SELFTRIM@", "CC")
        # CC alone deepens the manager return stack
        # to 192 (2026-12-25): compiling CC's own
        # cc22.c (bin_expr/op_at_level, the deepest
        # expression TU) on-machine overflowed the
        # 128 cap (OVL FAIL id=04) in the stage-5
        # self-build proof.  Cost 64*5=320 bytes of
        # resident; the template default stays 128
        # for TASH/TPERL (TASH resident margin 3B).
        src = src.replace(
            "OVL_DEPTH       equ     128",
            "OVL_DEPTH       equ     192")
        open(f"{OUT}/ccovl_gen.z80", "w").write(src)
        run([PASMO, f"{OUT}/ccovl_gen.z80",
             f"{OUT}/ccovl_gen.bin",
             f"{OUT}/ccovl_gen.lst"])
        return os.path.getsize(f"{OUT}/ccovl_gen.bin")
    mgr_size = assemble_manager(manager_org, SEAT)
    stub_org = manager_org + mgr_size
    stub_size = 8 * len(cross)
    resident_end = stub_org + stub_size
    print("manager %d stubs %d resident_end 0x%04x "
          "seat 0x%04x cap %d" %
          (mgr_size, stub_size, resident_end, SEAT, SEAT_CAP))
    if resident_end > SEAT:
        raise SystemExit(
            "resident CC %d bytes > cap %d (0x4000..0x%04x)"
            % (resident_end - 0x4000, RESIDENT_CAP, SEAT - 1))
    mgr_syms_list = ["__ovl_call", "__ovl_rec", "__ovl_size",
                     "__ovl_drv", "__ovl_cur", "__ovl_n",
                     "__ovl_loads", "__ovl_minsp", "__ovl_sp",
                     "__ovl_emm", "__ovl_emm_addr",
                     "__ovl_emm_alloc",
                     "__ovl_load_c",
                     "__ovl_emm_put", "__ovl_try_ovla", "__ovl_big_get",
                     "__ovl_big_put"]
    mkobj(f"{OUT}/ccovl_gen.bin", f"{OUT}/ccovl_gen.lst",
          f"{OBJ}/ccovl_mgr.obj", "ccovl_mgr",
          base=manager_org, extra=mgr_syms_list)
    mgr_syms = lst_syms(f"{OUT}/ccovl_gen.lst")
    ovl_call = mgr_syms["__ovl_call"]

    # overlay layout: function addresses
    func_addr = {}
    group_sizes = []
    for gi, grp in enumerate(GROUPS, 1):
        off = SEAT
        for tu in grp:
            for s, o in objs[tu][1].items():
                func_addr[s] = off + o
            off += objs[tu][0]
        group_sizes.append(off - SEAT)
        if off - SEAT > SEAT_CAP:
            raise SystemExit(
                "group %d size %d > seat cap %d" %
                (gi, off - SEAT, SEAT_CAP))
    # stubs
    stub_names = sorted(cross)
    stub_addr = {s: stub_org + 8 * i
                 for i, s in enumerate(stub_names)}
    with open(f"{OUT}/ccstubs.z80", "w") as f:
        f.write("        org     0%04xh\n" % stub_org)
        for s in stub_names:
            f.write("stub_%s:\n" % s)
            f.write("        ld      a, %d\n" % cross[s])
            f.write("        ld      hl, 0%04xh\n"
                    % func_addr[s])
            f.write("        jp      0%04xh\n" % ovl_call)
    run([PASMO, f"{OUT}/ccstubs.z80",
         f"{OUT}/ccstubs.bin", f"{OUT}/ccstubs.lst"])
    assert os.path.getsize(f"{OUT}/ccstubs.bin") == stub_size
    # stub obj with PUB names = function names
    data = open(f"{OUT}/ccstubs.bin", "rb").read()
    lines = ["TOSOBJ 1", "MODULE ccstubs",
             "BASE 0x%04x" % stub_org,
             "SIZE %d" % len(data)]
    for i in range(0, len(data), 32):
        lines.append("DATA " + data[i:i+32].hex().upper())
    for s in stub_names:
        lines.append("SYM %s %d PUB" % (s, stub_addr[s] - stub_org))
    lines.append("END")
    open(f"{OBJ}/ccstubs.obj", "w").write("\n".join(lines) + "\n")

    # resident link
    cmd = [sys.executable, TLINK, "--out", f"{OUT}/CC",
           "--map", f"{OUT}/cc-resident.map",
           "--sym", f"{OUT}/cc-resident.sym",
           "--base", "0x4000", f"{OBJ}/ccrt_cc.obj",
           f"{OBJ}/ccfs2.obj",
           "--base", hex(layout["tosplat"])]
    for mod in resident_mods[2:]:
        cmd.append(f"{OBJ}/{mod}.obj")
    cmd += ["--at", hex(manager_org), f"{OBJ}/ccovl_mgr.obj",
            "--at", hex(stub_org), f"{OBJ}/ccstubs.obj"]
    run(cmd)
    # resident symbol addresses for overlay ABS module
    res_syms = {}
    for mod in resident_mods:
        for s, o in objs[mod][1].items():
            res_syms[s] = layout[mod] + o
    for s in mgr_syms_list:
        res_syms[s] = mgr_syms[s]
    # overlay links
    for gi, grp in enumerate(GROUPS, 1):
        abs_syms = dict(res_syms)
        for s in stub_names:
            if cross[s] != gi:
                abs_syms[s] = stub_addr[s]
        # drop anything the group itself defines
        for tu in grp:
            for s in objs[tu][1]:
                abs_syms.pop(s, None)
        lines = ["TOSOBJ 1", "MODULE ccabs%d" % gi,
                 "BASE REL", "SIZE 0"]
        for s in sorted(abs_syms):
            lines.append("SYM %s %d ABS" % (s, abs_syms[s]))
        lines.append("END")
        open(f"{OBJ}/ccabs{gi}.obj", "w").write(
            "\n".join(lines) + "\n")
        name = "CC%s.OVL" % (gi if gi < 10
                             else chr(ord('A') + gi - 10))
        run([sys.executable, TLINK, "--out", f"{OUT}/{name}",
             "--map", f"{OUT}/cc-ovl{gi}.map",
             "--at", hex(SEAT), f"{OBJ}/ccabs{gi}.obj",
             "--base", hex(SEAT)] +
            [f"{OBJ}/{tu}.obj" for tu in grp])
    # library staging for on-machine TLINK: CCRT.OBJ is
    # linked explicitly (the crt1.o role; it also keeps
    # CLIB.A under the 64 KB file-size limit), the rest
    # of the library is the TOSAR 1 archive CLIB.A and
    # TLINK pulls only the members a program needs
    # (docs/programs/sar.md).  The member order is the
    # dependency order stdio -> printf -> string ->
    # stdlib -> scheme, though TLINK rescans until
    # fixpoint.
    shutil.copy(f"{OBJ}/ccrt.obj",
                os.path.join(OUT, "CCRT.OBJ"))
    shutil.copy(f"{OBJ}/sccrt.obj",
                os.path.join(OUT, "SCCRT.OBJ"))
    # CCRTCC.OBJ: the truncated own-stack crt the
    # stage-5 self-build kits (src/*.LST) link
    # TUPL/TPYTHON/TPJS/TFORTH/THSP/TIAD/TCOBOL/
    # TFORT/TPASCAL with on-machine.
    shutil.copy(f"{OBJ}/ccrt_cc.obj",
                os.path.join(OUT, "CCRTCC.OBJ"))
    shutil.copy(f"{OBJ}/ccrt_cpp.obj",
                os.path.join(OUT, "CPPRT.OBJ"))
    # CC overlay self-build kit staging
    # (2026-12-25, stage 5): src/CC.LST links the
    # resident image and src/CC1.LST..CCD.LST link
    # the 13 overlays on-machine with TLINK.  The
    # manager, stub table and per-group ABS modules
    # are derived from the TU objects' symbol tables
    # (cross-overlay scan above) and the manager is
    # assembled from tools/ccovl.z80.tmpl; neither
    # derivation nor assembly has an on-machine tool,
    # so the generated objects ship in the kit like
    # the crt objects (CCMGR.OBJ / CCSTUB.OBJ /
    # CCABS1.OBJ..CCABSD.OBJ, names within the
    # 10-character FS0 limit).  CCFS2.OBJ/CCOSRT.OBJ
    # are the asm platform/helper modules of the
    # resident link, staged under their kit names.
    shutil.copy(f"{OBJ}/ccfs2.obj",
                os.path.join(OUT, "CCFS2.OBJ"))
    shutil.copy(f"{OBJ}/ccosrt.obj",
                os.path.join(OUT, "CCOSRT.OBJ"))
    shutil.copy(f"{OBJ}/ccovl_mgr.obj",
                os.path.join(OUT, "CCMGR.OBJ"))
    shutil.copy(f"{OBJ}/ccstubs.obj",
                os.path.join(OUT, "CCSTUB.OBJ"))
    for gi in range(1, len(GROUPS) + 1):
        tag = str(gi) if gi < 10 else chr(ord('A') + gi - 10)
        shutil.copy(f"{OBJ}/ccabs{gi}.obj",
                    os.path.join(OUT, f"CCABS{tag}.OBJ"))
    # Archives by domain, each under the 64 KB file
    # limit: CLIB.A (stdio console core + stdio
    # file half + printf/string),
    # CLIB2.A (stdlib/malloc/ctype/string2/rexec),
    # CLIB3.A (util/scanf) and CLIB4.A (lowio/time)
    # -- the 2026-12-18 full-set second halves would
    # not fit one 64 KB archive (about 97 KB of
    # object text) -- MATHLIB.A (float core +
    # __ftoa; printf %f formatting calls __ftoa, so
    # a program using printf links MATHLIB.A too --
    # LINK.LST does), MATHLIB2.A (math functions),
    # SCHEME.A.  The full-set work moved STDLIB.OBJ
    # from CLIB.A to CLIB2.A: CLIB.A had only about
    # 4.8 KB of headroom and the stdio core grew.
    # The second-half members reference the CLIB.A
    # stdio core and each other, and TLINK does not
    # rescan earlier archives, so the link order is
    # CLIB4.A, CLIB3.A, CLIB2.A, then CLIB.A
    # (LINK.LST names the subset the sample needs;
    # the tool links below name all of them).
    # Member order inside one archive does not
    # matter; TLINK rescans it to fixpoint.
    def write_archive(name, members):
        with open(os.path.join(OUT, name), "wb") as f:
            f.write(b"TOSAR 1\n")
            for src_name, dst in members:
                body = open(f"{OBJ}/{src_name}.obj",
                            "rb").read()
                if not body.endswith(b"\n"):
                    body += b"\n"
                f.write(("MEMBER %s %d\n"
                         % (dst, len(body))).encode())
                f.write(body)
            f.write(b"END\n")
        assert os.path.getsize(
            os.path.join(OUT, name)) <= 65535, \
            name + " over the 64 KB file limit"
    write_archive("CLIB.A",
                  [("stdio", "STDIO.OBJ"),
                   ("stdiof", "STDIOF.OBJ"),
                   ("printf", "PRINTF.OBJ"),
                   ("string", "STRING.OBJ"),
                   ("ccosrt", "CCOSRT.OBJ")])
    # MATHLIB is two archives: the text objects of
    # all four members would exceed 64 KB in one.
    # Float arithmetic alone needs only MATHLIB.A;
    # the math.h functions are in MATHLIB2.A.
    write_archive("CLIB2.A",
                  [("stdlib", "STDLIB.OBJ"),
                   ("malloc", "MALLOC.OBJ"),
                   ("ctype", "CTYPE.OBJ"),
                   ("string2", "STR2.OBJ"),
                   ("rexec", "REXEC.OBJ"),
                   ("rexasm", "REXASM.OBJ")])
    write_archive("CLIB3.A",
                  [("util", "UTIL.OBJ"),
                   ("util2", "UTIL2.OBJ"),
                   ("scanf", "SCANF.OBJ"),
                   ("strtod", "STRTOD.OBJ")])
    # FEM rides CLIB4.A (2026-12-24): CLIB2.A has
    # only about 5 KB of headroom and the FEM
    # members are about 14.8 KB of object text;
    # CLIB4.A is linked first, so FEM's malloc
    # reference resolves from CLIB2.A later in
    # the order.
    write_archive("CLIB4.A",
                  [("fem", "FEM.OBJ"),
                   ("femasm", "FEMASM.OBJ"),
                   ("lowio", "LOWIO.OBJ"),
                   ("stdiox", "STDIOX.OBJ"),
                   ("fprintf", "FPRINTF.OBJ"),
                   ("stdioy", "STDIOY.OBJ"),
                   ("time", "TIME.OBJ")])
    write_archive("MATHLIB.A",
                  [("fcore", "FCORE.OBJ"),
                   ("fcore2", "FCORE2.OBJ")])
    write_archive("MATHLIB2.A",
                  [("math", "MATH.OBJ"),
                   ("math2", "MATH2.OBJ"),
                   ("math3", "MATH3.OBJ")])
    write_archive("SCHEME.A",
                  [("scheme", "SCHEME.OBJ"),
                   ("scmlib", "SCMLIB.OBJ")])
    # TLINK @LIST form: the direct form's command
    # line exceeds the 64-byte shell arg buffer.
    # LINK.LST is for the cc.d88 sample flow.
    # CLIB2.A (malloc) moved to cc2.d88 when CPP
    # took its place on cc.d88 (2026-12-17), so the
    # list names it on the RAMDISK: copy it there
    # once from cc2.d88 before linking the sample
    # (docs/programs/cc.md).  The sample object is
    # also named on the RAMDISK: cc.d88 has only a
    # few free records, far too few for SAMPLE.I /
    # SAMPLE.OBJ / the linked SAMPLE, so the whole
    # sample flow writes to RD0: and runs from
    # there (u 1).  MATHLIB2.A is also on cc2.d88;
    # add it for math.h functions.
    open(os.path.join(OUT, "LINK.LST"), "w").write(
        "CCRT.OBJ\nRD0:SAMPLE.OBJ\nRD0:CLIB2.A\n"
        "CLIB.A\nMATHLIB.A\n")
    # link the C tools at 0x4000 (CCRT + tool + CLIB.A
    # pull), the same shape an on-machine build makes
    tool_sizes = {}
    for tu, name in [("ccat", "CCAT"), ("cwc", "CWC"),
                     ("cgrep", "CGREP"),
                     ("scmsamp", "SCMSAMP"),
                     ("cobase", "COBASE"),
                     ("m4", "M4"),
                     ("rgedit", "RGEDIT"),
                     ("tupl", "TUPL"),
                     ("tiad", "TIAD"),
                     ("tpython", "TPYTHON"),
                     ("tforth", "TFORTH"),
                     ("tcasl", "TCASL"),
                     ("thsp", "THSP"),
                     ("tlucid", "TLUCID"),
                     ("tpjs", "TPJS"),
                     ("lint", "LINT"),
                     ("fmt", "FMT"),
                     ("cfiler", "CFILER"),
                     ("devctrl", "DEVCTRL"),
                     ("gfxctl", "GFXCTL"),
                     ("sxfer", "SXFER"),
                     ("dterm", "DTERM"),
                     ("prof", "PROF"),
                     ("kprof", "KPROF"),
                     ("sdbg", "SDBG"),
                     ("tcobol", "TCOBOL"),
                     ("tfort", "TFORT"),
                     ("tpascal", "TPASCAL")]:
        # COBASE is four TUs, RGEDIT four, and
        # M4 is eight (m4 + m4b..m4h): one TU hits
        # CC's relocation cap.  None of them links
        # the C stdio library (direct CFIO entries
        # instead; see src/m4.h), so the
        # archives below pull nothing for them
        # (M4 carries its own allocator).
        extra = [f"{OBJ}/cobase2.obj",
                 f"{OBJ}/cobase3.obj",
                 f"{OBJ}/cobase4.obj"] \
            if tu == "cobase" else \
            [f"{OBJ}/rgedit{c}.obj" for c in "234"] \
            if tu == "rgedit" else \
            [f"{OBJ}/m4{c}.obj" for c in "bcdefgh"] \
            if tu == "m4" else \
            [f"{OBJ}/tpython{c}.obj" for c in "2345678"] \
            if tu == "tpython" else \
            [f"{OBJ}/tforth{c}.obj" for c in "234567"] \
            if tu == "tforth" else \
            [f"{OBJ}/tcasl2.obj", f"{OBJ}/tcasl3.obj",
             f"{OBJ}/tcasl4.obj"] \
            if tu == "tcasl" else \
            [f"{OBJ}/terl{i}.obj" for i in
             range(2, 14)] \
            if tu == "terl" else \
            [f"{OBJ}/thsp{c}.obj" for c in "2345678"] \
            if tu == "thsp" else \
            [f"{OBJ}/tlucid2.obj",
             f"{OBJ}/tlucid3.obj",
             f"{OBJ}/tlucid4.obj"] \
            if tu == "tlucid" else \
            [f"{OBJ}/trust{i}.obj"
             for i in range(2, 20)] \
            if tu == "trust" else \
            [f"{OBJ}/tpjs{c}.obj" for c in "2345678"] \
            if tu == "tpjs" else \
            [f"{OBJ}/tclas{c}.obj"
             for c in [""] +
                      {"tcobol": ["2", "8", "7"],
                       "tfort": ["3", "9", "10",
                                 "11"],
                       "tpascal": ["4", "a", "b",
                                   "c", "d",
                                   "11"]}[tu] +
                      ["5", "6"]] \
            if tu in ("tcobol", "tfort",
                      "tpascal") else \
            [f"{OBJ}/tiad2.obj", f"{OBJ}/tiad3.obj",
             f"{OBJ}/tiad4.obj",
             f"{OBJ}/tiad5.obj",
             f"{OBJ}/tiad6.obj",
             f"{OBJ}/tiad7.obj"] \
            if tu == "tiad" else \
            [f"{OBJ}/tupl2.obj"] \
            if tu == "tupl" else \
            [f"{OBJ}/toolio.obj"] \
            if tu in ("fmt", "kprof") else \
            [f"{OBJ}/cfiler2.obj",
             f"{OBJ}/cfiler3.obj"] \
            if tu == "cfiler" else \
            [f"{OBJ}/devctrl2.obj"] \
            if tu == "devctrl" else \
            [f"{OBJ}/sxferser.obj"] \
            if tu == "dterm" else \
            [f"{OBJ}/sxferx.obj", f"{OBJ}/sxferz.obj",
             f"{OBJ}/sxferk.obj",
             f"{OBJ}/sxferser.obj"] \
            if tu == "sxfer" else \
            [f"{OBJ}/{tu}2.obj",
             f"{OBJ}/toolio.obj"] \
            if tu in ("lint", "prof", "sdbg") \
            else []
        crt = "ccrt_m4" if tu == "m4" else \
            "ccrt_cobase" if tu == "cobase" else \
            "ccrt_cc" if tu in ("tpython", "tforth", "tcasl", "terl", "thsp", "tlucid", "trust", "tpjs",
                                "tiad", "tupl",
                                "tcobol", "tfort",
                                "tpascal", "cfiler", "devctrl", "dterm") \
            else "ccrt"
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/{tu}.map", "--base", "0x4000",
             f"{OBJ}/{crt}.obj",
             f"{OBJ}/{tu}.obj"] +
            # SCHEME.A first, then CLIB4/3/2.A before
            # CLIB.A: SCMLIB.OBJ needs string members
            # from CLIB.A and CLIB2.A members need the
            # CLIB.A stdio core, and TLINK archive
            # pulling does not rescan earlier archives
            extra + [os.path.join(OUT, "SCHEME.A"),
                     os.path.join(OUT, "CLIB4.A"),
                     os.path.join(OUT, "CLIB3.A"),
                     os.path.join(OUT, "CLIB2.A"),
                     os.path.join(OUT, "CLIB.A"),
                     os.path.join(OUT, "MATHLIB.A"),
                     os.path.join(OUT, "MATHLIB2.A")])
        tool_sizes[name] = os.path.getsize(
            f"{OUT}/{name}")
        if tu in ("lint", "fmt", "prof", "sdbg",
                  "m4"):
            # CFIO pool seat at 0x9000: the image
            # loaded at 0x4000 must end below it
            assert tool_sizes[name] < 0x5000, \
                name + " over the CFIO pool seat"
        if tu == "kprof":
            # profiler table at 0x6e00: loading
            # KPROF must not overwrite it
            assert tool_sizes[name] < 0x2e00, \
                name + " over the profiler table"
        if tu in ("cfiler", "devctrl", "dterm"):
            # No CFIO seat to respect (direct FSMOD
            # services), but the image must end
            # below the 0xD000 EPOOL/FS2MOD driver
            # seat with stack room under 0xE000:
            # rexec_alloc reloads EPOOL there.
            assert tool_sizes[name] < 0x8000, \
                name + " over the driver seat budget"
        if tu in ("tpython", "tforth", "tcasl", "terl", "thsp", "tlucid", "trust", "tpjs", "tiad",
                  "tupl",
                  "tcobol", "tfort",
                  "tpascal"):
            # No .CFIO: script reading uses the
            # legacy FS services, so the image
            # may span the program seat.
            assert tool_sizes[name] < 0xA000, \
                name + " over the program seat"
        if tu == "thsp":
            # THSP recurses through exec_block /
            # parse_expr / call_func with large
            # frames; the C stack grows down from
            # 0xE000, so the image must leave at
            # least 2KB below it (a 497-byte margin
            # crashed mes 1+2 on xmil, 2026-12-21).
            assert tool_sizes[name] < 0x9800, \
                name + " leaves under 2KB of stack"
        if tu == "sxfer":
            # C stack grows down from 0xE000; leave
            # at least 2KB below it (THSP precedent).
            assert tool_sizes[name] < 0x9800, \
                name + " leaves under 2KB of stack"
        if tu in ("m4", "rgedit", "cobase"):
            # The image must end below the CFIO
            # pool seat: loading .CFIO at 0x9000
            # would overwrite anything past it.
            assert tool_sizes[name] < 0x5000, \
                name + " over the CFIO pool seat"
    # CPP: the standalone preprocessor command.
    # ccrt_cpp runtime (truncated, own stack
    # below 0xC600; no CFIO tail: CPP streams through
    # the legacy FS services in cppplat.c) +
    # platform + preprocessor TUs, flat at
    # 0x4000 like the C tools.
    run([sys.executable, TLINK, "--out",
         f"{OUT}/CPP", "--map", f"{OUT}/cpp.map",
         "--base", "0x4000", f"{OBJ}/ccrt_cpp.obj",
         f"{OBJ}/ccfs2.obj"] +
        [f"{OBJ}/{tu}.obj" for tu in
         ["cppplat"] + [f"cpp{i:02d}" for i in range(6)] +
         ["ccosrt"]])
    tool_sizes["CPP"] = os.path.getsize(f"{OUT}/CPP")
    # Image end must stay below the own-stack top
    # 0xC600 with stack room to spare: expand_into
    # alone frames ~1.4 KB, plus preprocess/FS
    # service depth (2026-12-23).
    assert tool_sizes["CPP"] < 0x8600 - 0x800, \
        "CPP leaves under 2KB of stack below 0xC600"
    # math sample binaries (verification; sources
    # on cc2.d88): two programs because one pulling
    # every math member links past the program seat
    # (0x4000..0xDFFF).  Assert each fits the seat.
    for name, obj in [("MATHSAMP", "mathsample"),
                      ("MATHSMP2", "mathsample2")]:
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/{obj}.map", "--base", "0x4000",
             f"{OBJ}/ccrt.obj", f"{OBJ}/{obj}.obj",
             os.path.join(OUT, "CLIB.A"),
             os.path.join(OUT, "MATHLIB.A"),
             os.path.join(OUT, "MATHLIB2.A")])
        tool_sizes[name] = os.path.getsize(
            f"{OUT}/{name}")
        if tu in ("lint", "fmt", "prof", "sdbg",
                  "m4"):
            # CFIO pool seat at 0x9000: the image
            # loaded at 0x4000 must end below it
            assert tool_sizes[name] < 0x5000, \
                name + " over the CFIO pool seat"
        assert tool_sizes[name] < 0xA000, \
            name + " over the program seat"
    # clib full-set self-test binaries (verification;
    # sources on cc2.d88).  CLIBTST2 opens files, so
    # its live image must end below the 0x9000 CFIO
    # pool seat; CLIBTST never opens a file.
    for name, obj, cap in [("CLIBTST", "clibtst",
                            0xA000),
                           ("CLIBTST2", "clibtst2",
                            0x5000),
                           ("CLIBTST3", "clibtst3",
                            0xA000),
                           ("CLIBTST4", "clibtst4",
                            0x5000),
                           ("CCTST", "cctst",
                            0xA000),
                           ("FEMTST", "femtst",
                            0xA000)]:
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/{obj}.map", "--base", "0x4000",
             f"{OBJ}/ccrt.obj", f"{OBJ}/{obj}.obj",
             os.path.join(OUT, "CLIB4.A"),
             os.path.join(OUT, "CLIB3.A"),
             os.path.join(OUT, "CLIB2.A"),
             os.path.join(OUT, "CLIB.A"),
             os.path.join(OUT, "MATHLIB.A")])
        tool_sizes[name] = os.path.getsize(
            f"{OUT}/{name}")
        if tu in ("lint", "fmt", "prof", "sdbg",
                  "m4"):
            # CFIO pool seat at 0x9000: the image
            # loaded at 0x4000 must end below it
            assert tool_sizes[name] < 0x5000, \
                name + " over the CFIO pool seat"
        assert tool_sizes[name] <= cap, \
            name + " over its seat cap"

    # CCHELLO: the CC-generated TOSR image for
    # the DDMAP exec proof (shelf B9).  Linked
    # --reloc at origin 0x4000; ddmap.d88 also
    # carries TLINK + CCRT.OBJ + CCHELL.OBJ +
    # CLIB.A so the same image links on-machine
    # with TLINK -r (CCHELLO.OBJ would exceed
    # the 10-character TOSD name, hence the
    # staged object name).  The image must fit
    # the 64-block SYS: run from the released
    # pool seat, and must exceed both the
    # 19-block low zone and the 6-block seat-
    # tail borrow so the proof really exercises
    # the seat SYS: path.
    run([sys.executable, TLINK, "--reloc",
         "--out", f"{OUT}/CCHELLO",
         "--map", f"{OBJ}/cchello.map",
         "--base", "0x4000",
         f"{OBJ}/ccrt.obj", f"{OBJ}/cchello.obj",
         os.path.join(OUT, "CLIB.A")])
    shutil.copy(f"{OBJ}/cchello.obj",
                os.path.join(OUT, "CCHELL.OBJ"))
    tool_sizes["CCHELLO"] = os.path.getsize(
        f"{OUT}/CCHELLO")
    assert 19 * 256 < tool_sizes["CCHELLO"] \
        <= 64 * 256, \
        "CCHELLO outside the SYS: proof window"

    # TPERL (Tiny Perl): resident (ccrt + globals +
    # overlay init + manager + stubs) below the arena
    # at 0x7a00, interpreter TUs in overlays at the
    # same 0xC000 seat as CC.  Grouping is greedy by
    # call locality (seed = largest remaining TU, then
    # the TU with most references to/from the group
    # that still fits the seat cap).
    tp_tus = ["tp%02d" % i for i in range(37)] + \
        ["tashexec"]
    for tu in tp_tus + ["tpglob", "tpres", "tpovl"]:
        if tu == "tashexec":
            continue
        compile_tu(f"{SRC}/{tu}.c", f"{OBJ}/{tu}.obj")
    # B37: tashexec (system/exec snapshot +
    # trampoline) joins the TPERL overlays the
    # same way it joins TASH below; it is
    # assembled here because the TPERL section
    # runs before the TASH one.
    run([PASMO, f"{SRC}/tashexec.z80",
         f"{OUT}/tashexec.bin", f"{OUT}/tashexec.lst"])
    mkobj(f"{OUT}/tashexec.bin", f"{OUT}/tashexec.lst",
          f"{OBJ}/tashexec.obj", "tashexec",
          srcpath=f"{SRC}/tashexec.z80")
    tp_objs = {tu: parse_obj(f"{OBJ}/{tu}.obj")
               for tu in tp_tus + ["tpglob", "tpres",
                                   "tpovl",
                                   "ccrt_tp"]}
    tp_owner = {}
    for tu, (size, pub, ext) in tp_objs.items():
        for sym in pub:
            tp_owner[sym] = tu
    tp_refs = {tu: set() for tu in tp_tus}
    for tu in tp_tus:
        for sym in tp_objs[tu][2]:
            o = tp_owner.get(sym)
            if o in tp_refs and o != tu:
                tp_refs[tu].add(o)
    tp_remaining = set(tp_tus)
    tp_groups = []
    while tp_remaining:
        seed = max(sorted(tp_remaining),
                   key=lambda t: (tp_objs[t][0], t))
        grp = [seed]
        tp_remaining.remove(seed)
        gsize = tp_objs[seed][0]
        while True:
            best = None
            bestscore = -1
            for tu in sorted(tp_remaining):
                if gsize + tp_objs[tu][0] > 4608:
                    continue
                score = sum(
                    1 for g in grp
                    if g in tp_refs[tu]
                    or tu in tp_refs[g])
                score = score * 10000 + tp_objs[tu][0]
                if score > bestscore:
                    bestscore = score
                    best = tu
            if best is None:
                break
            grp.append(best)
            tp_remaining.remove(best)
            gsize += tp_objs[best][0]
        tp_groups.append(grp)
    # tashexec relocation is page-granular:
    # pin it first in its group (TASH rule)
    for grp in tp_groups:
        if "tashexec" in grp:
            grp.remove("tashexec")
            grp.insert(0, "tashexec")
    print("tperl groups:", tp_groups)
    tp_group_of = {}
    for gi, grp in enumerate(tp_groups, 1):
        for tu in grp:
            tp_group_of[tu] = gi
    tp_resident = ["ccrt_tp", "tpglob", "tpres",
                   "tpovl"]
    tp_cross = {}
    def tp_scan(tu, mygroup):
        for sym in tp_objs[tu][2]:
            o = tp_owner.get(sym)
            if o in tp_group_of and \
                    tp_group_of[o] != mygroup:
                tp_cross[sym] = tp_group_of[o]
    for tu in tp_resident:
        tp_scan(tu, 0)
    for tu, gi in tp_group_of.items():
        tp_scan(tu, gi)
    tp_addr = 0x4000
    tp_layout = {}
    for mod in tp_resident:
        tp_layout[mod] = tp_addr
        tp_addr += tp_objs[mod][0]
    tp_manager_org = tp_addr
    tp_tmpl = open(TMPL).read()
    tp_gen = tp_tmpl.replace(
        "@ORG@", "0%04xh" % tp_manager_org).replace(
        "@SEAT@", "0%04xh" % SEAT).replace(
"@NOVL@", str(len(tp_groups))).replace(
        "@SELF@", "TPERL     ").replace("@SELFTRIM@", "TPERL")
    # manager tables hold 16 overlays; TPERL needs
    # room for up to 32
    tp_gen = tp_gen.replace(
        "__ovl_rec:      ds      32",
        "__ovl_rec:      ds      64")
    tp_gen = tp_gen.replace(
        "__ovl_size:     ds      32",
        "__ovl_size:     ds      64")
    tp_gen = tp_gen.replace(
        "__ovl_emm_addr: ds      48",
        "__ovl_emm_addr: ds      96")
    tp_gen = tp_gen.replace('db      "CCOV"',
                            'db      "TPOV"')
    open(f"{OUT}/tpovl_gen.z80", "w").write(tp_gen)
    run([PASMO, f"{OUT}/tpovl_gen.z80",
         f"{OUT}/tpovl_gen.bin",
         f"{OUT}/tpovl_gen.lst"])
    tp_mgr_size = os.path.getsize(
        f"{OUT}/tpovl_gen.bin")
    tp_stub_org = tp_manager_org + tp_mgr_size
    tp_stub_size = 8 * len(tp_cross)
    tp_resident_end = tp_stub_org + tp_stub_size
    assert tp_resident_end <= 0x8900, \
        "TPERL resident 0x%04x over arena 0x8900" % \
        tp_resident_end
    mkobj(f"{OUT}/tpovl_gen.bin",
          f"{OUT}/tpovl_gen.lst",
          f"{OBJ}/tpovl_mgr.obj", "tpovl_mgr",
          base=tp_manager_org, extra=mgr_syms_list)
    tp_mgr_syms = lst_syms(f"{OUT}/tpovl_gen.lst")
    tp_ovl_call = tp_mgr_syms["__ovl_call"]
    tp_func_addr = {}
    tp_group_sizes = []
    for gi, grp in enumerate(tp_groups, 1):
        off = SEAT
        for tu in grp:
            for sym, o in tp_objs[tu][1].items():
                tp_func_addr[sym] = off + o
            off += tp_objs[tu][0]
        tp_group_sizes.append(off - SEAT)
        assert off - SEAT <= 4608
    tp_stub_names = sorted(tp_cross)
    tp_stub_addr = {sym: tp_stub_org + 8 * i
                    for i, sym in
                    enumerate(tp_stub_names)}
    with open(f"{OUT}/tpstubs.z80", "w") as f:
        f.write("        org     0%04xh\n" %
                tp_stub_org)
        for sym in tp_stub_names:
            f.write("stub_%s:\n" % sym)
            f.write("        ld      a, %d\n" %
                    tp_cross[sym])
            f.write("        ld      hl, 0%04xh\n" %
                    tp_func_addr[sym])
            f.write("        jp      0%04xh\n" %
                    tp_ovl_call)
    run([PASMO, f"{OUT}/tpstubs.z80",
         f"{OUT}/tpstubs.bin", f"{OUT}/tpstubs.lst"])
    tp_data = open(f"{OUT}/tpstubs.bin", "rb").read()
    tp_lines = ["TOSOBJ 1", "MODULE tpstubs",
                "BASE 0x%04x" % tp_stub_org,
                "SIZE %d" % len(tp_data)]
    for i in range(0, len(tp_data), 32):
        tp_lines.append(
            "DATA " + tp_data[i:i+32].hex().upper())
    for sym in tp_stub_names:
        tp_lines.append(
            "SYM %s %d PUB" %
            (sym, tp_stub_addr[sym] - tp_stub_org))
    tp_lines.append("END")
    open(f"{OBJ}/tpstubs.obj", "w").write(
        "\n".join(tp_lines) + "\n")
    run([sys.executable, TLINK, "--out",
         f"{OUT}/TPERL", "--map",
         f"{OUT}/tperl-resident.map", "--sym",
         f"{OUT}/tperl-resident.sym", "--base",
         "0x4000", f"{OBJ}/ccrt_tp.obj", "--base",
         hex(tp_layout["tpglob"]),
         f"{OBJ}/tpglob.obj", f"{OBJ}/tpres.obj",
         f"{OBJ}/tpovl.obj",
         "--at", hex(tp_manager_org),
         f"{OBJ}/tpovl_mgr.obj", "--at",
         hex(tp_stub_org), f"{OBJ}/tpstubs.obj"])
    tp_res_syms = {}
    for mod in tp_resident:
        for sym, o in tp_objs[mod][1].items():
            tp_res_syms[sym] = tp_layout[mod] + o
    for sym in mgr_syms_list:
        tp_res_syms[sym] = tp_mgr_syms[sym]
    for gi, grp in enumerate(tp_groups, 1):
        abs_syms = dict(tp_res_syms)
        for sym in tp_stub_names:
            if tp_cross[sym] != gi:
                abs_syms[sym] = tp_stub_addr[sym]
        for tu in grp:
            for sym in tp_objs[tu][1]:
                abs_syms.pop(sym, None)
        lines = ["TOSOBJ 1", "MODULE tpabs%d" % gi,
                 "BASE REL", "SIZE 0"]
        for sym in sorted(abs_syms):
            lines.append("SYM %s %d ABS" %
                         (sym, abs_syms[sym]))
        lines.append("END")
        open(f"{OBJ}/tpabs{gi}.obj", "w").write(
            "\n".join(lines) + "\n")
        name = ".TP%s.OVL" % (
            gi if gi < 10 else chr(ord('A') + gi - 10))
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/tp-ovl{gi}.map", "--at",
             hex(SEAT), f"{OBJ}/tpabs{gi}.obj",
             "--base", hex(SEAT)] +
            [f"{OBJ}/{tu}.obj" for tu in grp])
    tool_sizes["TPERL"] = os.path.getsize(
        f"{OUT}/TPERL")
    print("tperl: resident %d (end 0x%04x), "
          "overlays %d files, max %d/%d" %
          (tp_resident_end - 0x4000, tp_resident_end,
           len(tp_groups), max(tp_group_sizes),
           4608))
    # TPERL overlay self-build kit staging
    # (2026-12-25, stage 5): src/TPERL.LST links
    # the resident image and src/TP1.LST..TPL.LST
    # the overlays on-machine, same shape as the
    # CC kit.  Manager/stub/ABS objects are
    # derived from the TU symbol tables and the
    # manager assembled from the template, so
    # they ship generated, like the crt
    # (CCRTTP.OBJ, the truncated ccrt_tp).
    # Staged here because the TASH section below
    # reuses the tpabs/tpstubs object names.
    shutil.copy(f"{OBJ}/ccrt_tp.obj",
                os.path.join(OUT, "CCRTTP.OBJ"))
    shutil.copy(f"{OBJ}/tpovl_mgr.obj",
                os.path.join(OUT, "TPMGR.OBJ"))
    shutil.copy(f"{OBJ}/tpstubs.obj",
                os.path.join(OUT, "TPSTUB.OBJ"))
    shutil.copy(f"{OBJ}/tashexec.obj",
                os.path.join(OUT, "TPEXEC.OBJ"))
    for gi in range(1, len(tp_groups) + 1):
        tag = str(gi) if gi < 10 else chr(ord('A') + gi - 10)
        shutil.copy(f"{OBJ}/tpabs{gi}.obj",
                    os.path.join(OUT, f"TPABS{tag}.OBJ"))

    # TASH (Tiny ash): resident (ccrt + globals +
    # overlay init + manager + stubs) below the arena
    # below the overlay seat, shell TUs in overlays at the
    # same 0xC000 seat as CC.  tash6 (main) moved to
    # an overlay in B27 (2026-12-26): the resident
    # margin was 17B and the alias/trap/subshell
    # state needed the room.  Grouping is greedy by
    # call locality (seed = largest remaining TU, then
    # the TU with most references to/from the group
    # that still fits the seat cap).
    ta_tus = ["tash2", "tash3", "tash4",
              "tash5", "tash6", "tash7", "tash8",
              "tash9", "tash10", "tash11",
              "tash12", "tash13", "tash14",
              "tash15", "tash16", "tash17",
              "tash18", "tash19", "tash20",
              "tash21", "tash22", "tash23",
              "tash24",
              "tashexec"]
    pass  # TASH TUs compiled with the C tools above
    # tashexec is the external-exec launch helper in
    # assembly (snapshot + trampoline); wrap it as a
    # relocatable object like the CC-compiled TUs so
    # it groups into an overlay seat with them.
    run([PASMO, f"{SRC}/tashexec.z80",
         f"{OUT}/tashexec.bin", f"{OUT}/tashexec.lst"])
    mkobj(f"{OUT}/tashexec.bin", f"{OUT}/tashexec.lst",
          f"{OBJ}/tashexec.obj", "tashexec",
          srcpath=f"{SRC}/tashexec.z80")
    ta_objs = {tu: parse_obj(f"{OBJ}/{tu}.obj")
               for tu in ta_tus + ["tashglob", "tash",
                                   "tashovl",
                                   "ccrt_tp"]}
    ta_owner = {}
    for tu, (size, pub, ext) in ta_objs.items():
        for sym in pub:
            ta_owner[sym] = tu
    ta_refs = {tu: set() for tu in ta_tus}
    for tu in ta_tus:
        for sym in ta_objs[tu][2]:
            o = ta_owner.get(sym)
            if o in ta_refs and o != tu:
                ta_refs[tu].add(o)
    ta_remaining = set(ta_tus)
    ta_groups = []
    while ta_remaining:
        seed = max(sorted(ta_remaining),
                   key=lambda t: (ta_objs[t][0], t))
        grp = [seed]
        ta_remaining.remove(seed)
        gsize = ta_objs[seed][0]
        while True:
            best = None
            bestscore = -1
            for tu in sorted(ta_remaining):
                if gsize + ta_objs[tu][0] > 4608:
                    continue
                score = sum(
                    1 for g in grp
                    if g in ta_refs[tu]
                    or tu in ta_refs[g])
                score = score * 10000 + ta_objs[tu][0]
                if score > bestscore:
                    bestscore = score
                    best = tu
            if best is None:
                break
            grp.append(best)
            ta_remaining.remove(best)
            gsize += ta_objs[best][0]
        ta_groups.append(grp)
    # tashexec is assembly wrapped as a relocatable
    # object; its relocation is page-granular
    # (RELB), so it must sit on the seat page
    # boundary, first in its group.  (Placed
    # mid-group, its internal absolute references
    # land a page-delta short and the external-exec
    # trampoline copy reads the wrong bytes --
    # measured on xmil.)
    for grp in ta_groups:
        if "tashexec" in grp:
            grp.remove("tashexec")
            grp.insert(0, "tashexec")
    ta_group_of = {}
    for gi, grp in enumerate(ta_groups, 1):
        for tu in grp:
            ta_group_of[tu] = gi
    ta_resident = ["ccrt_tp", "tashglob", "tash",
                   "tashovl"]
    ta_cross = {}
    def ta_scan(tu, mygroup):
        for sym in ta_objs[tu][2]:
            o = ta_owner.get(sym)
            if o in ta_group_of and \
                    ta_group_of[o] != mygroup:
                ta_cross[sym] = ta_group_of[o]
    for tu in ta_resident:
        ta_scan(tu, 0)
    for tu, gi in ta_group_of.items():
        ta_scan(tu, gi)
    ta_addr = 0x4000
    ta_layout = {}
    for mod in ta_resident:
        ta_layout[mod] = ta_addr
        ta_addr += ta_objs[mod][0]
    ta_manager_org = ta_addr
    ta_tmpl = open(TMPL).read()
    ta_gen = ta_tmpl.replace(
        "@ORG@", "0%04xh" % ta_manager_org).replace(
        "@SEAT@", "0%04xh" % SEAT).replace(
"@NOVL@", str(len(ta_groups))).replace(
        "@SELF@", "TASH      ").replace("@SELFTRIM@", "TASH")
    # manager tables hold 16 overlays; TPERL needs
    # room for up to 32
    ta_gen = ta_gen.replace(
        "__ovl_rec:      ds      32",
        "__ovl_rec:      ds      64")
    ta_gen = ta_gen.replace(
        "__ovl_size:     ds      32",
        "__ovl_size:     ds      64")
    ta_gen = ta_gen.replace(
        "__ovl_emm_addr: ds      48",
        "__ovl_emm_addr: ds      96")
    ta_gen = ta_gen.replace('db      "CCOV"',
                            'db      "TAOV"')
    open(f"{OUT}/tashovl_gen.z80", "w").write(ta_gen)
    run([PASMO, f"{OUT}/tashovl_gen.z80",
         f"{OUT}/tashovl_gen.bin",
         f"{OUT}/tashovl_gen.lst"])
    ta_mgr_size = os.path.getsize(
        f"{OUT}/tashovl_gen.bin")
    ta_stub_org = ta_manager_org + ta_mgr_size
    ta_stub_size = 8 * len(ta_cross)
    ta_resident_end = ta_stub_org + ta_stub_size
    assert ta_resident_end <= 0x9000, \
        "TASH resident 0x%04x over seat" % \
        ta_resident_end
    mkobj(f"{OUT}/tashovl_gen.bin",
          f"{OUT}/tashovl_gen.lst",
          f"{OBJ}/tashovl_mgr.obj", "tashovl_mgr",
          base=ta_manager_org, extra=mgr_syms_list)
    ta_mgr_syms = lst_syms(f"{OUT}/tashovl_gen.lst")
    ta_ovl_call = ta_mgr_syms["__ovl_call"]
    ta_func_addr = {}
    ta_group_sizes = []
    for gi, grp in enumerate(ta_groups, 1):
        off = SEAT
        for tu in grp:
            for sym, o in ta_objs[tu][1].items():
                ta_func_addr[sym] = off + o
            off += ta_objs[tu][0]
        ta_group_sizes.append(off - SEAT)
        assert off - SEAT <= 4608
    ta_stub_names = sorted(ta_cross)
    ta_stub_addr = {sym: ta_stub_org + 8 * i
                    for i, sym in
                    enumerate(ta_stub_names)}
    with open(f"{OUT}/tpstubs.z80", "w") as f:
        f.write("        org     0%04xh\n" %
                ta_stub_org)
        for sym in ta_stub_names:
            f.write("stub_%s:\n" % sym)
            f.write("        ld      a, %d\n" %
                    ta_cross[sym])
            f.write("        ld      hl, 0%04xh\n" %
                    ta_func_addr[sym])
            f.write("        jp      0%04xh\n" %
                    ta_ovl_call)
    run([PASMO, f"{OUT}/tpstubs.z80",
         f"{OUT}/tpstubs.bin", f"{OUT}/tpstubs.lst"])
    ta_data = open(f"{OUT}/tpstubs.bin", "rb").read()
    ta_lines = ["TOSOBJ 1", "MODULE tpstubs",
                "BASE 0x%04x" % ta_stub_org,
                "SIZE %d" % len(ta_data)]
    for i in range(0, len(ta_data), 32):
        ta_lines.append(
            "DATA " + ta_data[i:i+32].hex().upper())
    for sym in ta_stub_names:
        ta_lines.append(
            "SYM %s %d PUB" %
            (sym, ta_stub_addr[sym] - ta_stub_org))
    ta_lines.append("END")
    open(f"{OBJ}/tastubs.obj", "w").write(
        "\n".join(ta_lines) + "\n")
    run([sys.executable, TLINK, "--out",
         f"{OUT}/TASH", "--map",
         f"{OUT}/tash-resident.map", "--sym",
         f"{OUT}/tash-resident.sym", "--base",
         "0x4000", f"{OBJ}/ccrt_tp.obj", "--base",
         hex(ta_layout["tashglob"]),
         f"{OBJ}/tashglob.obj", f"{OBJ}/tash.obj",
         f"{OBJ}/tashovl.obj",
         "--at", hex(ta_manager_org),
         f"{OBJ}/tashovl_mgr.obj", "--at",
         hex(ta_stub_org), f"{OBJ}/tastubs.obj"])
    ta_res_syms = {}
    for mod in ta_resident:
        for sym, o in ta_objs[mod][1].items():
            ta_res_syms[sym] = ta_layout[mod] + o
    for sym in mgr_syms_list:
        ta_res_syms[sym] = ta_mgr_syms[sym]
    for gi, grp in enumerate(ta_groups, 1):
        abs_syms = dict(ta_res_syms)
        for sym in ta_stub_names:
            if ta_cross[sym] != gi:
                abs_syms[sym] = ta_stub_addr[sym]
        for tu in grp:
            for sym in ta_objs[tu][1]:
                abs_syms.pop(sym, None)
        lines = ["TOSOBJ 1", "MODULE tpabs%d" % gi,
                 "BASE REL", "SIZE 0"]
        for sym in sorted(abs_syms):
            lines.append("SYM %s %d ABS" %
                         (sym, abs_syms[sym]))
        lines.append("END")
        open(f"{OBJ}/tpabs{gi}.obj", "w").write(
            "\n".join(lines) + "\n")
        name = ".TA%s.OVL" % (
            gi if gi < 10 else chr(ord('A') + gi - 10))
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/tp-ovl{gi}.map", "--at",
             hex(SEAT), f"{OBJ}/tpabs{gi}.obj",
             "--base", hex(SEAT)] +
            [f"{OBJ}/{tu}.obj" for tu in grp])
    tool_sizes["TASH"] = os.path.getsize(
        f"{OUT}/TPERL")
    print("tash: resident %d (end 0x%04x), "
          "overlays %d files, max %d/%d" %
          (ta_resident_end - 0x4000, ta_resident_end,
           len(ta_groups), max(ta_group_sizes),
           4608))
    print("tash groups:", ta_groups)
    # TASH overlay self-build kit staging
    # (2026-12-25, stage 5): src/TASH.LST +
    # src/TA1.LST..TAD.LST, same shape as CC.
    # tashexec is assembly wrapped by pasmo +
    # mkobj with no proven on-machine equivalent,
    # so its object ships generated too
    # (TAEXEC.OBJ); the C TUs compile on-machine.
    shutil.copy(f"{OBJ}/tashovl_mgr.obj",
                os.path.join(OUT, "TAMGR.OBJ"))
    shutil.copy(f"{OBJ}/tastubs.obj",
                os.path.join(OUT, "TASTUB.OBJ"))
    shutil.copy(f"{OBJ}/tashexec.obj",
                os.path.join(OUT, "TAEXEC.OBJ"))
    for gi in range(1, len(ta_groups) + 1):
        tag = str(gi) if gi < 10 else chr(ord('A') + gi - 10)
        shutil.copy(f"{OBJ}/tpabs{gi}.obj",
                    os.path.join(OUT, f"TAABS{tag}.OBJ"))



    # TPROLOG (Tiny Prolog): resident (ccrt +
    # globals/core + main + solver helpers +
    # overlay init + manager + stubs) below the
    # 0xC000 overlay seat; parser, solver
    # dispatch, built-ins and prelude/load in
    # .TQn.OVL overlays (manual groups, seat
    # cap 6144).  All mutable state lives in
    # the resident TU so overlay reloads do
    # not lose it.
    tq_groups = [["tprolog2", "tprolog13"],
                 ["tprolog3"],
                 ["tprolog6", "tprolog12"],
                 ["tprolog4"],
                 ["tprolog9", "tprolog11"],
                 ["tprolog16"],
                 ["tprolog7", "tprolog14"],
                 ["tprolog15", "tprolog10"]]
    tq_tus = [tu for grp in tq_groups for tu in grp]
    tq_resident = ["ccrt_tp", "tprolog",
                   "tprolog5", "tprolog8",
                   "tprologovl"]
    tq_objs = {tu: parse_obj(f"{OBJ}/{tu}.obj")
               for tu in tq_tus + tq_resident}
    tq_owner = {}
    for tu, (size, pub, ext) in tq_objs.items():
        for sym in pub:
            tq_owner[sym] = tu
    tq_group_of = {}
    for gi, grp in enumerate(tq_groups, 1):
        for tu in grp:
            tq_group_of[tu] = gi
    tq_cross = {}
    def tq_scan(tu, mygroup):
        for sym in tq_objs[tu][2]:
            o = tq_owner.get(sym)
            if o in tq_group_of and \
                    tq_group_of[o] != mygroup:
                tq_cross[sym] = tq_group_of[o]
    for tu in tq_resident:
        tq_scan(tu, 0)
    for tu, gi in tq_group_of.items():
        tq_scan(tu, gi)
    tq_addr = 0x4000
    tq_layout = {}
    for mod in tq_resident:
        tq_layout[mod] = tq_addr
        tq_addr += tq_objs[mod][0]
    tq_manager_org = tq_addr
    tq_tmpl = open(TMPL).read()
    tq_gen = tq_tmpl.replace(
        "@ORG@", "0%04xh" % tq_manager_org).replace(
        "@SEAT@", "0%04xh" % SEAT).replace(
"@NOVL@", str(len(tq_groups))).replace(
        "@SELF@", "TPROLOG   ").replace("@SELFTRIM@", "TPROLOG")
    tq_gen = tq_gen.replace(
        "__ovl_rec:      ds      32",
        "__ovl_rec:      ds      16")
    tq_gen = tq_gen.replace(
        "__ovl_size:     ds      32",
        "__ovl_size:     ds      16")
    tq_gen = tq_gen.replace(
        "__ovl_emm_addr: ds      48",
        "__ovl_emm_addr: ds      24")
    tq_gen = tq_gen.replace(
        "OVL_DEPTH       equ     128",
        "OVL_DEPTH       equ     96")
    tq_gen = tq_gen.replace('db      "CCOV"',
                            'db      "TQOV"')
    open(f"{OUT}/tqovl_gen.z80", "w").write(tq_gen)
    run([PASMO, f"{OUT}/tqovl_gen.z80",
         f"{OUT}/tqovl_gen.bin",
         f"{OUT}/tqovl_gen.lst"])
    tq_mgr_size = os.path.getsize(
        f"{OUT}/tqovl_gen.bin")
    tq_stub_org = tq_manager_org + tq_mgr_size
    tq_stub_size = 8 * len(tq_cross)
    tq_resident_end = tq_stub_org + tq_stub_size
    assert tq_resident_end <= SEAT, \
        "TPROLOG resident 0x%04x over seat" % \
        tq_resident_end
    mkobj(f"{OUT}/tqovl_gen.bin",
          f"{OUT}/tqovl_gen.lst",
          f"{OBJ}/tqovl_mgr.obj", "tqovl_mgr",
          base=tq_manager_org, extra=mgr_syms_list)
    tq_mgr_syms = lst_syms(f"{OUT}/tqovl_gen.lst")
    tq_ovl_call = tq_mgr_syms["__ovl_call"]
    tq_func_addr = {}
    tq_group_sizes = []
    for gi, grp in enumerate(tq_groups, 1):
        off = SEAT
        for tu in grp:
            for sym, o in tq_objs[tu][1].items():
                tq_func_addr[sym] = off + o
            off += tq_objs[tu][0]
        tq_group_sizes.append(off - SEAT)
        assert off - SEAT <= SEAT_CAP, \
            "TPROLOG overlay %d over seat" % gi
    tq_stub_names = sorted(tq_cross)
    tq_stub_addr = {sym: tq_stub_org + 8 * i
                    for i, sym in
                    enumerate(tq_stub_names)}
    with open(f"{OUT}/tqstubs.z80", "w") as f:
        f.write("        org     0%04xh\n" %
                tq_stub_org)
        for sym in tq_stub_names:
            f.write("stub_%s:\n" % sym)
            f.write("        ld      a, %d\n" %
                    tq_cross[sym])
            f.write("        ld      hl, 0%04xh\n" %
                    tq_func_addr[sym])
            f.write("        jp      0%04xh\n" %
                    tq_ovl_call)
    run([PASMO, f"{OUT}/tqstubs.z80",
         f"{OUT}/tqstubs.bin", f"{OUT}/tqstubs.lst"])
    tq_data = open(f"{OUT}/tqstubs.bin", "rb").read()
    tq_lines = ["TOSOBJ 1", "MODULE tqstubs",
                "BASE 0x%04x" % tq_stub_org,
                "SIZE %d" % len(tq_data)]
    for i in range(0, len(tq_data), 32):
        tq_lines.append(
            "DATA " + tq_data[i:i+32].hex().upper())
    for sym in tq_stub_names:
        tq_lines.append(
            "SYM %s %d PUB" %
            (sym, tq_stub_addr[sym] - tq_stub_org))
    tq_lines.append("END")
    open(f"{OBJ}/tqstubs.obj", "w").write(
        "\n".join(tq_lines) + "\n")
    run([sys.executable, TLINK, "--out",
         f"{OUT}/TPROLOG", "--map",
         f"{OUT}/tprolog-resident.map", "--sym",
         f"{OUT}/tprolog-resident.sym", "--base",
         "0x4000", f"{OBJ}/ccrt_tp.obj", "--base",
         hex(tq_layout["tprolog"]),
         f"{OBJ}/tprolog.obj",
         f"{OBJ}/tprolog5.obj",
         f"{OBJ}/tprolog8.obj",
         f"{OBJ}/tprologovl.obj",
         "--at", hex(tq_manager_org),
         f"{OBJ}/tqovl_mgr.obj", "--at",
         hex(tq_stub_org), f"{OBJ}/tqstubs.obj"])
    tq_res_syms = {}
    for mod in tq_resident:
        for sym, o in tq_objs[mod][1].items():
            tq_res_syms[sym] = tq_layout[mod] + o
    for sym in mgr_syms_list:
        tq_res_syms[sym] = tq_mgr_syms[sym]
    for gi, grp in enumerate(tq_groups, 1):
        abs_syms = dict(tq_res_syms)
        for sym in tq_stub_names:
            if tq_cross[sym] != gi:
                abs_syms[sym] = tq_stub_addr[sym]
        for tu in grp:
            for sym in tq_objs[tu][1]:
                abs_syms.pop(sym, None)
        lines = ["TOSOBJ 1", "MODULE tqabs%d" % gi,
                 "BASE REL", "SIZE 0"]
        for sym in sorted(abs_syms):
            lines.append("SYM %s %d ABS" %
                         (sym, abs_syms[sym]))
        lines.append("END")
        open(f"{OBJ}/tqabs{gi}.obj", "w").write(
            "\n".join(lines) + "\n")
        name = ".TQ%d.OVL" % gi
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/tq-ovl{gi}.map", "--at",
             hex(SEAT), f"{OBJ}/tqabs{gi}.obj",
             "--base", hex(SEAT)] +
            [f"{OBJ}/{tu}.obj" for tu in grp])
    tool_sizes["TPROLOG"] = os.path.getsize(
        f"{OUT}/TPROLOG")
    print("tprolog: resident %d (end 0x%04x), "
          "overlays %d files, max %d/%d" %
          (tq_resident_end - 0x4000,
           tq_resident_end,
           len(tq_groups), max(tq_group_sizes),
           SEAT_CAP))
    # TPROLOG overlay self-build kit staging
    # (2026-12-25, stage 5): src/TPROLOG.LST +
    # src/TQ1.LST..TQ8.LST, same shape as CC.
    shutil.copy(f"{OBJ}/tqovl_mgr.obj",
                os.path.join(OUT, "TQMGR.OBJ"))
    shutil.copy(f"{OBJ}/tqstubs.obj",
                os.path.join(OUT, "TQSTUB.OBJ"))
    for gi in range(1, len(tq_groups) + 1):
        shutil.copy(f"{OBJ}/tqabs{gi}.obj",
                    os.path.join(OUT, f"TQABS{gi}.OBJ"))


    # TJULIA (Tiny Julia): resident (ccrt_tp +
    # globals + util/lexer/vars + init/main +
    # overlay init + manager + stubs) below the
    # 0xC000 overlay seat; parser, dispatch and
    # built-ins in .TJn.OVL overlays (greedy
    # grouping by call locality, seat cap 6144).
    # All mutable state lives in the resident
    # globals TU so overlay reloads keep it.
    tj_tus = ["tjulia2", "tjulia3", "tjulia4",
              "tjulia5", "tjulia6", "tjulia9",
              "tjulia10", "tjulia11", "tjulia12",
              "tjulia15", "tjulia16", "tjulia17",
              "tjulia18", "tjulia19", "tjulia20",
              "tjulia21", "tjulia22", "tjulia23",
              "tjulia24", "tjulia25", "tjulia26",
              "tjulia27", "tjulia28", "tjulia29", "tjulia30", "tjulia31",
              "tjulia32", "tjulia33", "tjulia34",
              "tjulia35", "tjulia36", "tjulia37", "tjulia38", "tjulia39", "tjulia40", "tjulia41", "tjulia42", "tjulia43", "tjulia44", "tjulia45", "tjulia46",
              "tjulia47", "tjulia48", "tjulia49",
              "tjulia50", "tjulia51", "tjulia52",
              "tjulia53", "tjulia54", "tjulia55",
              "tjulia56", "tjulia57", "tjulia58", "tjulia59",
              "tjulia60", "tjulia61", "tjulia62",
              "tjulia63", "tjulia64", "tjulia65",
              "tjulia66", "tjulia67"]
    tj_resident = ["ccrt_tp", "ccosrt", "tjulia13",
                   "tjulia",
                   "tjulia14", "tjulia8", "tjulia7",
                   "tjuliaovl"]
    tj_objs = {tu: parse_obj(f"{OBJ}/{tu}.obj")
               for tu in tj_tus + tj_resident}
    tj_owner = {}
    for tu, (size, pub, ext) in tj_objs.items():
        for sym in pub:
            tj_owner[sym] = tu
    tj_refs = {tu: set() for tu in tj_tus}
    for tu in tj_tus:
        for sym in tj_objs[tu][2]:
            o = tj_owner.get(sym)
            if o in tj_refs and o != tu:
                tj_refs[tu].add(o)
    tj_remaining = set(tj_tus)
    tj_groups = []
    while tj_remaining:
        seed = max(sorted(tj_remaining),
                   key=lambda t: (tj_objs[t][0], t))
        grp = [seed]
        tj_remaining.remove(seed)
        gsize = tj_objs[seed][0]
        while True:
            best = None
            bestscore = -1
            for tu in sorted(tj_remaining):
                if gsize + tj_objs[tu][0] > 3072:
                    continue
                score = sum(
                    1 for g in grp
                    if g in tj_refs[tu]
                    or tu in tj_refs[g])
                score = score * 10000 + tj_objs[tu][0]
                if score > bestscore:
                    bestscore = score
                    best = tu
            if best is None:
                break
            grp.append(best)
            tj_remaining.remove(best)
            gsize += tj_objs[best][0]
        tj_groups.append(grp)
    tj_group_of = {}
    for gi, grp in enumerate(tj_groups, 1):
        for tu in grp:
            tj_group_of[tu] = gi
    tj_cross = {}
    def tj_scan(tu, mygroup):
        for sym in tj_objs[tu][2]:
            o = tj_owner.get(sym)
            if o in tj_group_of and \
                    tj_group_of[o] != mygroup:
                tj_cross[sym] = tj_group_of[o]
    for tu in tj_resident:
        tj_scan(tu, 0)
    for tu, gi in tj_group_of.items():
        tj_scan(tu, gi)
    tj_addr = 0x4000
    tj_layout = {}
    for mod in tj_resident:
        tj_layout[mod] = tj_addr
        tj_addr += tj_objs[mod][0]
    tj_manager_org = tj_addr
    tj_tmpl = open(TMPL).read()
    tj_gen = tj_tmpl.replace(
        "@ORG@", "0%04xh" % tj_manager_org).replace(
        "@SEAT@", "0%04xh" % SEAT).replace(
"@NOVL@", str(len(tj_groups))).replace(
        "@SELF@", "TJULIA    ").replace("@SELFTRIM@", "TJULIA")
    tj_gen = tj_gen.replace(
        "__ovl_rec:      ds      32",
        "__ovl_rec:      ds      64")
    tj_gen = tj_gen.replace(
        "__ovl_size:     ds      32",
        "__ovl_size:     ds      64")
    tj_gen = tj_gen.replace(
        "__ovl_emm_addr: ds      48",
        "__ovl_emm_addr: ds      96")
    # TJULIA recursion nests many cross-overlay
    # calls; deepen the manager return stack
    tj_gen = tj_gen.replace(
        "OVL_DEPTH       equ     128",
        "OVL_DEPTH       equ     192")
    tj_gen = tj_gen.replace('db      "CCOV"',
                            'db      "TJOV"')
    open(f"{OUT}/tjovl_gen.z80", "w").write(tj_gen)
    run([PASMO, f"{OUT}/tjovl_gen.z80",
         f"{OUT}/tjovl_gen.bin",
         f"{OUT}/tjovl_gen.lst"])
    tj_mgr_size = os.path.getsize(
        f"{OUT}/tjovl_gen.bin")
    tj_stub_org = tj_manager_org + tj_mgr_size
    tj_stub_size = 8 * len(tj_cross)
    tj_resident_end = tj_stub_org + tj_stub_size
    assert tj_resident_end <= SEAT, \
        "TJULIA resident 0x%04x over seat" % \
        tj_resident_end
    mkobj(f"{OUT}/tjovl_gen.bin",
          f"{OUT}/tjovl_gen.lst",
          f"{OBJ}/tjovl_mgr.obj", "tjovl_mgr",
          base=tj_manager_org, extra=mgr_syms_list)
    tj_mgr_syms = lst_syms(f"{OUT}/tjovl_gen.lst")
    tj_ovl_call = tj_mgr_syms["__ovl_call"]
    tj_func_addr = {}
    tj_group_sizes = []
    for gi, grp in enumerate(tj_groups, 1):
        off = SEAT
        for tu in grp:
            for sym, o in tj_objs[tu][1].items():
                tj_func_addr[sym] = off + o
            off += tj_objs[tu][0]
        tj_group_sizes.append(off - SEAT)
        assert off - SEAT <= 3072, \
            "TJULIA overlay %d over seat" % gi
    tj_stub_names = sorted(tj_cross)
    tj_stub_addr = {sym: tj_stub_org + 8 * i
                    for i, sym in
                    enumerate(tj_stub_names)}
    with open(f"{OUT}/tjstubs.z80", "w") as f:
        f.write("        org     0%04xh\n" %
                tj_stub_org)
        for sym in tj_stub_names:
            f.write("stub_%s:\n" % sym)
            f.write("        ld      a, %d\n" %
                    tj_cross[sym])
            f.write("        ld      hl, 0%04xh\n" %
                    tj_func_addr[sym])
            f.write("        jp      0%04xh\n" %
                    tj_ovl_call)
    run([PASMO, f"{OUT}/tjstubs.z80",
         f"{OUT}/tjstubs.bin", f"{OUT}/tjstubs.lst"])
    tj_data = open(f"{OUT}/tjstubs.bin", "rb").read()
    tj_lines = ["TOSOBJ 1", "MODULE tjstubs",
                "BASE 0x%04x" % tj_stub_org,
                "SIZE %d" % len(tj_data)]
    for i in range(0, len(tj_data), 32):
        tj_lines.append(
            "DATA " + tj_data[i:i+32].hex().upper())
    for sym in tj_stub_names:
        tj_lines.append(
            "SYM %s %d PUB" %
            (sym, tj_stub_addr[sym] - tj_stub_org))
    tj_lines.append("END")
    open(f"{OBJ}/tjstubs.obj", "w").write(
        "\n".join(tj_lines) + "\n")
    run([sys.executable, TLINK, "--out",
         f"{OUT}/TJULIA", "--map",
         f"{OUT}/tjulia-resident.map", "--sym",
         f"{OUT}/tjulia-resident.sym", "--base",
         "0x4000", f"{OBJ}/ccrt_tp.obj",
         f"{OBJ}/ccosrt.obj", "--base",
         hex(tj_layout["tjulia13"]),
         f"{OBJ}/tjulia13.obj", f"{OBJ}/tjulia.obj",
         f"{OBJ}/tjulia14.obj", f"{OBJ}/tjulia8.obj",
         f"{OBJ}/tjulia7.obj", f"{OBJ}/tjuliaovl.obj",
         "--at", hex(tj_manager_org),
         f"{OBJ}/tjovl_mgr.obj", "--at",
         hex(tj_stub_org), f"{OBJ}/tjstubs.obj"])
    tj_res_syms = {}
    for mod in tj_resident:
        for sym, o in tj_objs[mod][1].items():
            tj_res_syms[sym] = tj_layout[mod] + o
    for sym in mgr_syms_list:
        tj_res_syms[sym] = tj_mgr_syms[sym]
    for gi, grp in enumerate(tj_groups, 1):
        abs_syms = dict(tj_res_syms)
        for sym in tj_stub_names:
            if tj_cross[sym] != gi:
                abs_syms[sym] = tj_stub_addr[sym]
        for tu in grp:
            for sym in tj_objs[tu][1]:
                abs_syms.pop(sym, None)
        lines = ["TOSOBJ 1", "MODULE tjabs%d" % gi,
                 "BASE REL", "SIZE 0"]
        for sym in sorted(abs_syms):
            lines.append("SYM %s %d ABS" %
                         (sym, abs_syms[sym]))
        lines.append("END")
        open(f"{OBJ}/tjabs{gi}.obj", "w").write(
            "\n".join(lines) + "\n")
        name = ".TJ%s.OVL" % (
            gi if gi < 10 else chr(ord('A') + gi - 10))
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/tj-ovl{gi}.map", "--at",
             hex(SEAT), f"{OBJ}/tjabs{gi}.obj",
             "--base", hex(SEAT)] +
            [f"{OBJ}/{tu}.obj" for tu in grp])
    tool_sizes["TJULIA"] = os.path.getsize(
        f"{OUT}/TJULIA")
    print("tjulia: resident %d (end 0x%04x), "
          "overlays %d files, max %d/%d" %
          (tj_resident_end - 0x4000, tj_resident_end,
           len(tj_groups), max(tj_group_sizes),
           3072))


    # TLUA (Tiny Lua): resident (ccrt_tp +
    # ccosrt + globals/core + main/REPL +
    # overlay init + manager + stubs) below
    # the 0xC000 overlay seat; lexer, parser,
    # statements, built-ins and libraries in
    # .TLn.OVL overlays (manual groups, seat
    # cap 6144).  All mutable state lives in
    # the resident TUs so overlay reloads do
    # not lose it.
    tl_groups = [["tlua6", "tlua9"],
                 ["tlua13"],
                 ["tlua2", "tlua8"],
                 ["tlua3", "tlua4"],
                 ["tlua7"],
                 ["tlua14"],
                 ["tlua10", "tlua11"],
                 ["tlua12", "tlua16"]]
    tl_tus = [tu for grp in tl_groups for tu in grp]
    tl_resident = ["ccrt_tl", "ccosrt", "tlua",
                   "tlua5", "tlua15", "tluaovl"]
    tl_objs = {tu: parse_obj(f"{OBJ}/{tu}.obj")
               for tu in tl_tus + tl_resident}
    tl_owner = {}
    for tu, (size, pub, ext) in tl_objs.items():
        for sym in pub:
            tl_owner[sym] = tu
    tl_group_of = {}
    for gi, grp in enumerate(tl_groups, 1):
        for tu in grp:
            tl_group_of[tu] = gi
    tl_cross = {}
    def tl_scan(tu, mygroup):
        for sym in tl_objs[tu][2]:
            o = tl_owner.get(sym)
            if o in tl_group_of and \
                    tl_group_of[o] != mygroup:
                tl_cross[sym] = tl_group_of[o]
    for tu in tl_resident:
        tl_scan(tu, 0)
    for tu, gi in tl_group_of.items():
        tl_scan(tu, gi)
    tl_addr = 0x4000
    tl_layout = {}
    for mod in tl_resident:
        tl_layout[mod] = tl_addr
        tl_addr += tl_objs[mod][0]
    tl_manager_org = tl_addr
    tl_tmpl = open(TMPL).read()
    tl_gen = tl_tmpl.replace(
        "@ORG@", "0%04xh" % tl_manager_org).replace(
        "@SEAT@", "0%04xh" % SEAT).replace(
"@NOVL@", str(len(tl_groups))).replace(
        "@SELF@", "TLUA      ").replace("@SELFTRIM@", "TLUA")
    tl_gen = tl_gen.replace(
        "__ovl_rec:      ds      32",
        "__ovl_rec:      ds      16")
    tl_gen = tl_gen.replace(
        "__ovl_size:     ds      32",
        "__ovl_size:     ds      16")
    tl_gen = tl_gen.replace(
        "__ovl_emm_addr: ds      48",
        "__ovl_emm_addr: ds      24")
    tl_gen = tl_gen.replace(
        "OVL_DEPTH       equ     128",
        "OVL_DEPTH       equ     192")
    tl_gen = tl_gen.replace('db      "CCOV"',
                            'db      "TLOV"')
    open(f"{OUT}/tlovl_gen.z80", "w").write(tl_gen)
    run([PASMO, f"{OUT}/tlovl_gen.z80",
         f"{OUT}/tlovl_gen.bin",
         f"{OUT}/tlovl_gen.lst"])
    tl_mgr_size = os.path.getsize(
        f"{OUT}/tlovl_gen.bin")
    tl_stub_org = tl_manager_org + tl_mgr_size
    tl_stub_size = 8 * len(tl_cross)
    tl_resident_end = tl_stub_org + tl_stub_size
    assert tl_resident_end <= SEAT, \
        "TLUA resident 0x%04x over seat" % \
        tl_resident_end
    mkobj(f"{OUT}/tlovl_gen.bin",
          f"{OUT}/tlovl_gen.lst",
          f"{OBJ}/tlovl_mgr.obj", "tlovl_mgr",
          base=tl_manager_org, extra=mgr_syms_list)
    tl_mgr_syms = lst_syms(f"{OUT}/tlovl_gen.lst")
    tl_ovl_call = tl_mgr_syms["__ovl_call"]
    tl_func_addr = {}
    tl_group_sizes = []
    for gi, grp in enumerate(tl_groups, 1):
        off = SEAT
        for tu in grp:
            for sym, o in tl_objs[tu][1].items():
                tl_func_addr[sym] = off + o
            off += tl_objs[tu][0]
        tl_group_sizes.append(off - SEAT)
        assert off - SEAT <= SEAT_CAP, \
            "TLUA overlay %d over seat" % gi
    tl_stub_names = sorted(tl_cross)
    tl_stub_addr = {sym: tl_stub_org + 8 * i
                    for i, sym in
                    enumerate(tl_stub_names)}
    with open(f"{OUT}/tlstubs.z80", "w") as f:
        f.write("        org     0%04xh\n" %
                tl_stub_org)
        for sym in tl_stub_names:
            f.write("stub_%s:\n" % sym)
            f.write("        ld      a, %d\n" %
                    tl_cross[sym])
            f.write("        ld      hl, 0%04xh\n" %
                    tl_func_addr[sym])
            f.write("        jp      0%04xh\n" %
                    tl_ovl_call)
    run([PASMO, f"{OUT}/tlstubs.z80",
         f"{OUT}/tlstubs.bin", f"{OUT}/tlstubs.lst"])
    tl_data = open(f"{OUT}/tlstubs.bin", "rb").read()
    tl_lines = ["TOSOBJ 1", "MODULE tlstubs",
                "BASE 0x%04x" % tl_stub_org,
                "SIZE %d" % len(tl_data)]
    for i in range(0, len(tl_data), 32):
        tl_lines.append(
            "DATA " + tl_data[i:i+32].hex().upper())
    for sym in tl_stub_names:
        tl_lines.append(
            "SYM %s %d PUB" %
            (sym, tl_stub_addr[sym] - tl_stub_org))
    tl_lines.append("END")
    open(f"{OBJ}/tlstubs.obj", "w").write(
        "\n".join(tl_lines) + "\n")
    run([sys.executable, TLINK, "--out",
         f"{OUT}/TLUA", "--map",
         f"{OUT}/tlua-resident.map", "--sym",
         f"{OUT}/tlua-resident.sym", "--base",
         "0x4000", f"{OBJ}/ccrt_tl.obj",
         f"{OBJ}/ccosrt.obj", "--base",
         hex(tl_layout["tlua"]),
         f"{OBJ}/tlua.obj",
         f"{OBJ}/tlua5.obj",
         f"{OBJ}/tlua15.obj",
         f"{OBJ}/tluaovl.obj",
         "--at", hex(tl_manager_org),
         f"{OBJ}/tlovl_mgr.obj", "--at",
         hex(tl_stub_org), f"{OBJ}/tlstubs.obj"])
    tl_res_syms = {}
    for mod in tl_resident:
        for sym, o in tl_objs[mod][1].items():
            tl_res_syms[sym] = tl_layout[mod] + o
    for sym in mgr_syms_list:
        tl_res_syms[sym] = tl_mgr_syms[sym]
    for gi, grp in enumerate(tl_groups, 1):
        abs_syms = dict(tl_res_syms)
        for sym in tl_stub_names:
            if tl_cross[sym] != gi:
                abs_syms[sym] = tl_stub_addr[sym]
        for tu in grp:
            for sym in tl_objs[tu][1]:
                abs_syms.pop(sym, None)
        lines = ["TOSOBJ 1", "MODULE tlabs%d" % gi,
                 "BASE REL", "SIZE 0"]
        for sym in sorted(abs_syms):
            lines.append("SYM %s %d ABS" %
                         (sym, abs_syms[sym]))
        lines.append("END")
        open(f"{OBJ}/tlabs{gi}.obj", "w").write(
            "\n".join(lines) + "\n")
        name = ".TL%d.OVL" % gi
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/tl-ovl{gi}.map", "--at",
             hex(SEAT), f"{OBJ}/tlabs{gi}.obj",
             "--base", hex(SEAT)] +
            [f"{OBJ}/{tu}.obj" for tu in grp])
    tool_sizes["TLUA"] = os.path.getsize(
        f"{OUT}/TLUA")
    print("tlua: resident %d (end 0x%04x), "
          "overlays %d files, max %d/%d" %
          (tl_resident_end - 0x4000,
           tl_resident_end,
           len(tl_groups), max(tl_group_sizes),
           SEAT_CAP))
    # TLUA overlay self-build kit staging
    # (stage 5 shape, like TPROLOG):
    # src/TLUA.LST + src/TL1.LST..TL8.LST.
    shutil.copy(f"{OBJ}/ccrt_tl.obj",
                os.path.join(OUT, "CCRTTL.OBJ"))
    shutil.copy(f"{OBJ}/tlovl_mgr.obj",
                os.path.join(OUT, "TLMGR.OBJ"))
    shutil.copy(f"{OBJ}/tlstubs.obj",
                os.path.join(OUT, "TLSTUB.OBJ"))
    for gi in range(1, len(tl_groups) + 1):
        shutil.copy(f"{OBJ}/tlabs{gi}.obj",
                    os.path.join(OUT, f"TLABS{gi}.OBJ"))

    # TGO (Tiny Go): resident (ccrt_tl +
    # ccosrt + main/common + resident state +
    # overlay init + manager + stubs) below
    # the 0xC000 overlay seat; lexer, parser,
    # statements, VM and package builtins in
    # .TGn.OVL overlays (manual groups, seat
    # cap 6144).  All mutable state lives in
    # the resident TUs so overlay reloads do
    # not lose it.
    tg_groups = [["tgo2", "tgo10"],
                 ["tgo3"],
                 ["tgo12", "tgo9"],
                 ["tgo5"],
                 ["tgo6", "tgo13"],
                 ["tgo7"],
                 ["tgo4", "tgo17"],
                 ["tgo8"],
                 ["tgo14"],
                 ["tgo15", "tgo16"],
                 ["tgo18", "tgo19", "tgo20"]]
    tg_tus = [tu for grp in tg_groups for tu in grp]
    tg_resident = ["ccrt_tl", "ccosrt", "tgo",
                   "tgo11", "tgoovl"]
    tg_objs = {tu: parse_obj(f"{OBJ}/{tu}.obj")
               for tu in tg_tus + tg_resident}
    tg_owner = {}
    for tu, (size, pub, ext) in tg_objs.items():
        for sym in pub:
            tg_owner[sym] = tu
    tg_group_of = {}
    for gi, grp in enumerate(tg_groups, 1):
        for tu in grp:
            tg_group_of[tu] = gi
    tg_cross = {}
    def tg_scan(tu, mygroup):
        for sym in tg_objs[tu][2]:
            o = tg_owner.get(sym)
            if o in tg_group_of and \
                    tg_group_of[o] != mygroup:
                tg_cross[sym] = tg_group_of[o]
    for tu in tg_resident:
        tg_scan(tu, 0)
    for tu, gi in tg_group_of.items():
        tg_scan(tu, gi)
    tg_addr = 0x4000
    tg_layout = {}
    for mod in tg_resident:
        tg_layout[mod] = tg_addr
        tg_addr += tg_objs[mod][0]
    tg_manager_org = tg_addr
    tg_tmpl = open(TMPL).read()
    tg_gen = tg_tmpl.replace(
        "@ORG@", "0%04xh" % tg_manager_org).replace(
        "@SEAT@", "0%04xh" % SEAT).replace(
"@NOVL@", str(len(tg_groups))).replace(
        "@SELF@", "TGO       ").replace("@SELFTRIM@", "TGO")
    tg_gen = tg_gen.replace(
        "__ovl_rec:      ds      32",
        "__ovl_rec:      ds      24")
    tg_gen = tg_gen.replace(
        "__ovl_size:     ds      32",
        "__ovl_size:     ds      24")
    tg_gen = tg_gen.replace(
        "__ovl_emm_addr: ds      48",
        "__ovl_emm_addr: ds      36")
    tg_gen = tg_gen.replace(
        "OVL_DEPTH       equ     128",
        "OVL_DEPTH       equ     192")
    tg_gen = tg_gen.replace('db      "CCOV"',
                            'db      "TGOV"')
    open(f"{OUT}/tgovl_gen.z80", "w").write(tg_gen)
    run([PASMO, f"{OUT}/tgovl_gen.z80",
         f"{OUT}/tgovl_gen.bin",
         f"{OUT}/tgovl_gen.lst"])
    tg_mgr_size = os.path.getsize(
        f"{OUT}/tgovl_gen.bin")
    tg_stub_org = tg_manager_org + tg_mgr_size
    tg_stub_size = 8 * len(tg_cross)
    tg_resident_end = tg_stub_org + tg_stub_size
    assert tg_resident_end <= SEAT, \
        "TGO resident 0x%04x over seat" % \
        tg_resident_end
    mkobj(f"{OUT}/tgovl_gen.bin",
          f"{OUT}/tgovl_gen.lst",
          f"{OBJ}/tgovl_mgr.obj", "tgovl_mgr",
          base=tg_manager_org, extra=mgr_syms_list)
    tg_mgr_syms = lst_syms(f"{OUT}/tgovl_gen.lst")
    tg_ovl_call = tg_mgr_syms["__ovl_call"]
    tg_func_addr = {}
    tg_group_sizes = []
    for gi, grp in enumerate(tg_groups, 1):
        off = SEAT
        for tu in grp:
            for sym, o in tg_objs[tu][1].items():
                tg_func_addr[sym] = off + o
            off += tg_objs[tu][0]
        tg_group_sizes.append(off - SEAT)
        assert off - SEAT <= SEAT_CAP, \
            "TGO overlay %d over seat" % gi
    tg_stub_names = sorted(tg_cross)
    tg_stub_addr = {sym: tg_stub_org + 8 * i
                    for i, sym in
                    enumerate(tg_stub_names)}
    with open(f"{OUT}/tgstubs.z80", "w") as f:
        f.write("        org     0%04xh\n" %
                tg_stub_org)
        for sym in tg_stub_names:
            f.write("stub_%s:\n" % sym)
            f.write("        ld      a, %d\n" %
                    tg_cross[sym])
            f.write("        ld      hl, 0%04xh\n" %
                    tg_func_addr[sym])
            f.write("        jp      0%04xh\n" %
                    tg_ovl_call)
    run([PASMO, f"{OUT}/tgstubs.z80",
         f"{OUT}/tgstubs.bin", f"{OUT}/tgstubs.lst"])
    tl_data = open(f"{OUT}/tgstubs.bin", "rb").read()
    tl_lines = ["TOSOBJ 1", "MODULE tgstubs",
                "BASE 0x%04x" % tg_stub_org,
                "SIZE %d" % len(tl_data)]
    for i in range(0, len(tl_data), 32):
        tl_lines.append(
            "DATA " + tl_data[i:i+32].hex().upper())
    for sym in tg_stub_names:
        tl_lines.append(
            "SYM %s %d PUB" %
            (sym, tg_stub_addr[sym] - tg_stub_org))
    tl_lines.append("END")
    open(f"{OBJ}/tgstubs.obj", "w").write(
        "\n".join(tl_lines) + "\n")
    run([sys.executable, TLINK, "--out",
         f"{OUT}/TGO", "--map",
         f"{OUT}/tgo-resident.map", "--sym",
         f"{OUT}/tgo-resident.sym", "--base",
         "0x4000", f"{OBJ}/ccrt_tl.obj",
         f"{OBJ}/ccosrt.obj", "--base",
         hex(tg_layout["tgo"]),
         f"{OBJ}/tgo.obj",
         f"{OBJ}/tgo11.obj",
         f"{OBJ}/tgoovl.obj",
         "--at", hex(tg_manager_org),
         f"{OBJ}/tgovl_mgr.obj", "--at",
         hex(tg_stub_org), f"{OBJ}/tgstubs.obj"])
    tg_res_syms = {}
    for mod in tg_resident:
        for sym, o in tg_objs[mod][1].items():
            tg_res_syms[sym] = tg_layout[mod] + o
    for sym in mgr_syms_list:
        tg_res_syms[sym] = tg_mgr_syms[sym]
    for gi, grp in enumerate(tg_groups, 1):
        abs_syms = dict(tg_res_syms)
        for sym in tg_stub_names:
            if tg_cross[sym] != gi:
                abs_syms[sym] = tg_stub_addr[sym]
        for tu in grp:
            for sym in tg_objs[tu][1]:
                abs_syms.pop(sym, None)
        lines = ["TOSOBJ 1", "MODULE tgabs%d" % gi,
                 "BASE REL", "SIZE 0"]
        for sym in sorted(abs_syms):
            lines.append("SYM %s %d ABS" %
                         (sym, abs_syms[sym]))
        lines.append("END")
        open(f"{OBJ}/tgabs{gi}.obj", "w").write(
            "\n".join(lines) + "\n")
        name = ".TG%s.OVL" % (
            str(gi) if gi < 10 else chr(55 + gi))
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/tg-ovl{gi}.map", "--at",
             hex(SEAT), f"{OBJ}/tgabs{gi}.obj",
             "--base", hex(SEAT)] +
            [f"{OBJ}/{tu}.obj" for tu in grp])
    tool_sizes["TGO"] = os.path.getsize(
        f"{OUT}/TGO")
    print("tgo: resident %d (end 0x%04x), "
          "overlays %d files, max %d/%d" %
          (tg_resident_end - 0x4000,
           tg_resident_end,
           len(tg_groups), max(tg_group_sizes),
           SEAT_CAP))
    # TGO overlay self-build kit staging
    # (stage 5 shape, like TPROLOG):
    # Kit LSTs: src/TGO.LST+TG1..TGB (2026-12-25).
    shutil.copy(f"{OBJ}/ccrt_tl.obj",
                os.path.join(OUT, "CCRTTG.OBJ"))
    shutil.copy(f"{OBJ}/tgovl_mgr.obj",
                os.path.join(OUT, "TGMGR.OBJ"))
    shutil.copy(f"{OBJ}/tgstubs.obj",
                os.path.join(OUT, "TGSTUB.OBJ"))
    for gi in range(1, len(tg_groups) + 1):
        shutil.copy(f"{OBJ}/tgabs{gi}.obj",
                    os.path.join(OUT, f"TGABS{gi}.OBJ"))

    # TERL (Tiny Erlang): resident (ccrt_tl +
    # ccosrt + main/common + resident state +
    # overlay init + manager + stubs) below
    # the 0xC000 overlay seat; lexer, parser,
    # statements, VM and package builtins in
    # .TOn.OVL overlays (manual groups, seat
    # cap 6144).  All mutable state lives in
    # the resident TUs so overlay reloads do
    # not lose it.
    te_groups = [["terl2", "terl15"],
                 ["terl6", "terl7"],
                 ["terl8", "terl10"],
                 ["terl9"],
                 ["terl4", "terl5"],
                 ["terl11", "terl12"],
                 ["terl13", "terl14"]]
    te_tus = [tu for grp in te_groups for tu in grp]
    te_resident = ["ccrt_tl", "ccosrt", "terl",
                   "terl3", "terlovl"]
    te_objs = {tu: parse_obj(f"{OBJ}/{tu}.obj")
               for tu in te_tus + te_resident}
    te_owner = {}
    for tu, (size, pub, ext) in te_objs.items():
        for sym in pub:
            te_owner[sym] = tu
    te_group_of = {}
    for gi, grp in enumerate(te_groups, 1):
        for tu in grp:
            te_group_of[tu] = gi
    te_cross = {}
    def te_scan(tu, mygroup):
        for sym in te_objs[tu][2]:
            o = te_owner.get(sym)
            if o in te_group_of and \
                    te_group_of[o] != mygroup:
                te_cross[sym] = te_group_of[o]
    for tu in te_resident:
        te_scan(tu, 0)
    for tu, gi in te_group_of.items():
        te_scan(tu, gi)
    te_addr = 0x4000
    te_layout = {}
    for mod in te_resident:
        te_layout[mod] = te_addr
        te_addr += te_objs[mod][0]
    te_manager_org = te_addr
    te_tmpl = open(TMPL).read()
    te_gen = te_tmpl.replace(
        "@ORG@", "0%04xh" % te_manager_org).replace(
        "@SEAT@", "0%04xh" % SEAT).replace(
"@NOVL@", str(len(te_groups))).replace(
        "@SELF@", "TERL      ").replace("@SELFTRIM@", "TERL")
    te_gen = te_gen.replace(
        "__ovl_rec:      ds      32",
        "__ovl_rec:      ds      24")
    te_gen = te_gen.replace(
        "__ovl_size:     ds      32",
        "__ovl_size:     ds      24")
    te_gen = te_gen.replace(
        "__ovl_emm_addr: ds      48",
        "__ovl_emm_addr: ds      36")
    te_gen = te_gen.replace(
        "OVL_DEPTH       equ     128",
        "OVL_DEPTH       equ     192")
    te_gen = te_gen.replace('db      "CCOV"',
                            'db      "TERLV"')
    open(f"{OUT}/teovl_gen.z80", "w").write(te_gen)
    run([PASMO, f"{OUT}/teovl_gen.z80",
         f"{OUT}/teovl_gen.bin",
         f"{OUT}/teovl_gen.lst"])
    te_mgr_size = os.path.getsize(
        f"{OUT}/teovl_gen.bin")
    te_stub_org = te_manager_org + te_mgr_size
    te_stub_size = 8 * len(te_cross)
    te_resident_end = te_stub_org + te_stub_size
    assert te_resident_end <= SEAT, \
        "TERL resident 0x%04x over seat" % \
        te_resident_end
    mkobj(f"{OUT}/teovl_gen.bin",
          f"{OUT}/teovl_gen.lst",
          f"{OBJ}/teovl_mgr.obj", "teovl_mgr",
          base=te_manager_org, extra=mgr_syms_list)
    te_mgr_syms = lst_syms(f"{OUT}/teovl_gen.lst")
    te_ovl_call = te_mgr_syms["__ovl_call"]
    te_func_addr = {}
    te_group_sizes = []
    for gi, grp in enumerate(te_groups, 1):
        off = SEAT
        for tu in grp:
            for sym, o in te_objs[tu][1].items():
                te_func_addr[sym] = off + o
            off += te_objs[tu][0]
        te_group_sizes.append(off - SEAT)
        assert off - SEAT <= SEAT_CAP, \
            "TERL overlay %d over seat" % gi
    te_stub_names = sorted(te_cross)
    te_stub_addr = {sym: te_stub_org + 8 * i
                    for i, sym in
                    enumerate(te_stub_names)}
    with open(f"{OUT}/testubs.z80", "w") as f:
        f.write("        org     0%04xh\n" %
                te_stub_org)
        for sym in te_stub_names:
            f.write("stub_%s:\n" % sym)
            f.write("        ld      a, %d\n" %
                    te_cross[sym])
            f.write("        ld      hl, 0%04xh\n" %
                    te_func_addr[sym])
            f.write("        jp      0%04xh\n" %
                    te_ovl_call)
    run([PASMO, f"{OUT}/testubs.z80",
         f"{OUT}/testubs.bin", f"{OUT}/testubs.lst"])
    tl_data = open(f"{OUT}/testubs.bin", "rb").read()
    tl_lines = ["TOSOBJ 1", "MODULE testubs",
                "BASE 0x%04x" % te_stub_org,
                "SIZE %d" % len(tl_data)]
    for i in range(0, len(tl_data), 32):
        tl_lines.append(
            "DATA " + tl_data[i:i+32].hex().upper())
    for sym in te_stub_names:
        tl_lines.append(
            "SYM %s %d PUB" %
            (sym, te_stub_addr[sym] - te_stub_org))
    tl_lines.append("END")
    open(f"{OBJ}/testubs.obj", "w").write(
        "\n".join(tl_lines) + "\n")
    run([sys.executable, TLINK, "--out",
         f"{OUT}/TERL", "--map",
         f"{OUT}/terl-resident.map", "--sym",
         f"{OUT}/terl-resident.sym", "--base",
         "0x4000", f"{OBJ}/ccrt_tl.obj",
         f"{OBJ}/ccosrt.obj", "--base",
         hex(te_layout["terl"]),
         f"{OBJ}/terl.obj",
         f"{OBJ}/terl3.obj",
         f"{OBJ}/terlovl.obj",
         "--at", hex(te_manager_org),
         f"{OBJ}/teovl_mgr.obj", "--at",
         hex(te_stub_org), f"{OBJ}/testubs.obj"])
    te_res_syms = {}
    for mod in te_resident:
        for sym, o in te_objs[mod][1].items():
            te_res_syms[sym] = te_layout[mod] + o
    for sym in mgr_syms_list:
        te_res_syms[sym] = te_mgr_syms[sym]
    for gi, grp in enumerate(te_groups, 1):
        abs_syms = dict(te_res_syms)
        for sym in te_stub_names:
            if te_cross[sym] != gi:
                abs_syms[sym] = te_stub_addr[sym]
        for tu in grp:
            for sym in te_objs[tu][1]:
                abs_syms.pop(sym, None)
        lines = ["TOSOBJ 1", "MODULE teabs%d" % gi,
                 "BASE REL", "SIZE 0"]
        for sym in sorted(abs_syms):
            lines.append("SYM %s %d ABS" %
                         (sym, abs_syms[sym]))
        lines.append("END")
        open(f"{OBJ}/teabs{gi}.obj", "w").write(
            "\n".join(lines) + "\n")
        name = ".TE%s.OVL" % (
            str(gi) if gi < 10 else chr(55 + gi))
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/te-ovl{gi}.map", "--at",
             hex(SEAT), f"{OBJ}/teabs{gi}.obj",
             "--base", hex(SEAT)] +
            [f"{OBJ}/{tu}.obj" for tu in grp])
    tool_sizes["TERL"] = os.path.getsize(
        f"{OUT}/TERL")
    print("terl: resident %d (end 0x%04x), "
          "overlays %d files, max %d/%d" %
          (te_resident_end - 0x4000,
           te_resident_end,
           len(te_groups), max(te_group_sizes),
           SEAT_CAP))
    # TERL overlay self-build kit staging
    # (stage 5 shape, like TPROLOG):
    # Kit LSTs: src/TERL.LST+TE1..TE7.
    shutil.copy(f"{OBJ}/ccrt_tl.obj",
                os.path.join(OUT, "CCRTE.OBJ"))
    shutil.copy(f"{OBJ}/teovl_mgr.obj",
                os.path.join(OUT, "TEMGR.OBJ"))
    shutil.copy(f"{OBJ}/testubs.obj",
                os.path.join(OUT, "TESTUB.OBJ"))
    for gi in range(1, len(te_groups) + 1):
        shutil.copy(f"{OBJ}/teabs{gi}.obj",
                    os.path.join(OUT, f"TEABS{gi}.OBJ"))

    # TOZ (Tiny Oz): resident (ccrt_tl +
    # ccosrt + main/common + resident state +
    # overlay init + manager + stubs) below
    # the 0xC000 overlay seat; lexer, parser,
    # statements, VM and package builtins in
    # .TOn.OVL overlays (manual groups, seat
    # cap 6144).  All mutable state lives in
    # the resident TUs so overlay reloads do
    # not lose it.
    tz_groups = [["toz2", "toz6"],
                 ["toz12"],
                 ["toz4", "toz13"],
                 ["toz5"],
                 ["toz7"],
                 ["toz8"],
                 ["toz9"],
                 ["toz10"],
                 ["toz11"]]
    tz_tus = [tu for grp in tz_groups for tu in grp]
    tz_resident = ["ccrt_tl", "ccosrt", "toz",
                   "toz3", "tozovl"]
    tz_objs = {tu: parse_obj(f"{OBJ}/{tu}.obj")
               for tu in tz_tus + tz_resident}
    tz_owner = {}
    for tu, (size, pub, ext) in tz_objs.items():
        for sym in pub:
            tz_owner[sym] = tu
    tz_group_of = {}
    for gi, grp in enumerate(tz_groups, 1):
        for tu in grp:
            tz_group_of[tu] = gi
    tz_cross = {}
    def tz_scan(tu, mygroup):
        for sym in tz_objs[tu][2]:
            o = tz_owner.get(sym)
            if o in tz_group_of and \
                    tz_group_of[o] != mygroup:
                tz_cross[sym] = tz_group_of[o]
    for tu in tz_resident:
        tz_scan(tu, 0)
    for tu, gi in tz_group_of.items():
        tz_scan(tu, gi)
    tz_addr = 0x4000
    tz_layout = {}
    for mod in tz_resident:
        tz_layout[mod] = tz_addr
        tz_addr += tz_objs[mod][0]
    tz_manager_org = tz_addr
    tz_tmpl = open(TMPL).read()
    tz_gen = tz_tmpl.replace(
        "@ORG@", "0%04xh" % tz_manager_org).replace(
        "@SEAT@", "0%04xh" % SEAT).replace(
"@NOVL@", str(len(tz_groups))).replace(
        "@SELF@", "TOZ       ").replace("@SELFTRIM@", "TOZ")
    tz_gen = tz_gen.replace(
        "__ovl_rec:      ds      32",
        "__ovl_rec:      ds      24")
    tz_gen = tz_gen.replace(
        "__ovl_size:     ds      32",
        "__ovl_size:     ds      24")
    tz_gen = tz_gen.replace(
        "__ovl_emm_addr: ds      48",
        "__ovl_emm_addr: ds      36")
    tz_gen = tz_gen.replace(
        "OVL_DEPTH       equ     128",
        "OVL_DEPTH       equ     192")
    tz_gen = tz_gen.replace('db      "CCOV"',
                            'db      "TOZV"')
    open(f"{OUT}/tzovl_gen.z80", "w").write(tz_gen)
    run([PASMO, f"{OUT}/tzovl_gen.z80",
         f"{OUT}/tzovl_gen.bin",
         f"{OUT}/tzovl_gen.lst"])
    tz_mgr_size = os.path.getsize(
        f"{OUT}/tzovl_gen.bin")
    tz_stub_org = tz_manager_org + tz_mgr_size
    tz_stub_size = 8 * len(tz_cross)
    tz_resident_end = tz_stub_org + tz_stub_size
    assert tz_resident_end <= SEAT, \
        "TOZ resident 0x%04x over seat" % \
        tz_resident_end
    mkobj(f"{OUT}/tzovl_gen.bin",
          f"{OUT}/tzovl_gen.lst",
          f"{OBJ}/tzovl_mgr.obj", "tzovl_mgr",
          base=tz_manager_org, extra=mgr_syms_list)
    tz_mgr_syms = lst_syms(f"{OUT}/tzovl_gen.lst")
    tz_ovl_call = tz_mgr_syms["__ovl_call"]
    tz_func_addr = {}
    tz_group_sizes = []
    for gi, grp in enumerate(tz_groups, 1):
        off = SEAT
        for tu in grp:
            for sym, o in tz_objs[tu][1].items():
                tz_func_addr[sym] = off + o
            off += tz_objs[tu][0]
        tz_group_sizes.append(off - SEAT)
        assert off - SEAT <= SEAT_CAP, \
            "TOZ overlay %d over seat" % gi
    tz_stub_names = sorted(tz_cross)
    tz_stub_addr = {sym: tz_stub_org + 8 * i
                    for i, sym in
                    enumerate(tz_stub_names)}
    with open(f"{OUT}/tzstubs.z80", "w") as f:
        f.write("        org     0%04xh\n" %
                tz_stub_org)
        for sym in tz_stub_names:
            f.write("stub_%s:\n" % sym)
            f.write("        ld      a, %d\n" %
                    tz_cross[sym])
            f.write("        ld      hl, 0%04xh\n" %
                    tz_func_addr[sym])
            f.write("        jp      0%04xh\n" %
                    tz_ovl_call)
    run([PASMO, f"{OUT}/tzstubs.z80",
         f"{OUT}/tzstubs.bin", f"{OUT}/tzstubs.lst"])
    tl_data = open(f"{OUT}/tzstubs.bin", "rb").read()
    tl_lines = ["TOSOBJ 1", "MODULE tzstubs",
                "BASE 0x%04x" % tz_stub_org,
                "SIZE %d" % len(tl_data)]
    for i in range(0, len(tl_data), 32):
        tl_lines.append(
            "DATA " + tl_data[i:i+32].hex().upper())
    for sym in tz_stub_names:
        tl_lines.append(
            "SYM %s %d PUB" %
            (sym, tz_stub_addr[sym] - tz_stub_org))
    tl_lines.append("END")
    open(f"{OBJ}/tzstubs.obj", "w").write(
        "\n".join(tl_lines) + "\n")
    run([sys.executable, TLINK, "--out",
         f"{OUT}/TOZ", "--map",
         f"{OUT}/toz-resident.map", "--sym",
         f"{OUT}/toz-resident.sym", "--base",
         "0x4000", f"{OBJ}/ccrt_tl.obj",
         f"{OBJ}/ccosrt.obj", "--base",
         hex(tz_layout["toz"]),
         f"{OBJ}/toz.obj",
         f"{OBJ}/toz3.obj",
         f"{OBJ}/tozovl.obj",
         "--at", hex(tz_manager_org),
         f"{OBJ}/tzovl_mgr.obj", "--at",
         hex(tz_stub_org), f"{OBJ}/tzstubs.obj"])
    tz_res_syms = {}
    for mod in tz_resident:
        for sym, o in tz_objs[mod][1].items():
            tz_res_syms[sym] = tz_layout[mod] + o
    for sym in mgr_syms_list:
        tz_res_syms[sym] = tz_mgr_syms[sym]
    for gi, grp in enumerate(tz_groups, 1):
        abs_syms = dict(tz_res_syms)
        for sym in tz_stub_names:
            if tz_cross[sym] != gi:
                abs_syms[sym] = tz_stub_addr[sym]
        for tu in grp:
            for sym in tz_objs[tu][1]:
                abs_syms.pop(sym, None)
        lines = ["TOSOBJ 1", "MODULE tzabs%d" % gi,
                 "BASE REL", "SIZE 0"]
        for sym in sorted(abs_syms):
            lines.append("SYM %s %d ABS" %
                         (sym, abs_syms[sym]))
        lines.append("END")
        open(f"{OBJ}/tzabs{gi}.obj", "w").write(
            "\n".join(lines) + "\n")
        name = ".TO%s.OVL" % (
            str(gi) if gi < 10 else chr(55 + gi))
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/tz-ovl{gi}.map", "--at",
             hex(SEAT), f"{OBJ}/tzabs{gi}.obj",
             "--base", hex(SEAT)] +
            [f"{OBJ}/{tu}.obj" for tu in grp])
    tool_sizes["TOZ"] = os.path.getsize(
        f"{OUT}/TOZ")
    print("toz: resident %d (end 0x%04x), "
          "overlays %d files, max %d/%d" %
          (tz_resident_end - 0x4000,
           tz_resident_end,
           len(tz_groups), max(tz_group_sizes),
           SEAT_CAP))
    # TOZ overlay self-build kit staging
    # (stage 5 shape, like TPROLOG):
    # Kit LSTs: src/TOZ.LST+TO1..TO9.
    shutil.copy(f"{OBJ}/ccrt_tl.obj",
                os.path.join(OUT, "CCROZ.OBJ"))
    shutil.copy(f"{OBJ}/tzovl_mgr.obj",
                os.path.join(OUT, "TOMGR.OBJ"))
    shutil.copy(f"{OBJ}/tzstubs.obj",
                os.path.join(OUT, "TOSTUB.OBJ"))
    for gi in range(1, len(tz_groups) + 1):
        shutil.copy(f"{OBJ}/tzabs{gi}.obj",
                    os.path.join(OUT, f"TOABS{gi}.OBJ"))

    # TRUST (Tiny Rust): resident (ccrt_tl +
    # ccosrt + main/common + resident state +
    # overlay init + manager + stubs) below
    # the 0xC000 overlay seat; parser, evaluator,
    # borrow checker, builtins and macros in
    # .TRn.OVL overlays (manual groups, seat
    # cap 6144).  All mutable state lives in
    # the resident TUs so overlay reloads do
    # not lose it.
    tr_groups = [["trust2", "trust21"],
                 ["trust6"],
                 ["trust14"],
                 ["trust7"],
                 ["trust8", "trust13"],
                 ["trust9"],
                 ["trust10", "trust19"],
                 ["trust11", "trust16"],
                 ["trust12", "trust17"],
                 ["trust15"],
                 ["trust5", "trust18", "trust20"]]
    tr_tus = [tu for grp in tr_groups for tu in grp]
    tr_resident = ["ccrt_tl", "ccosrt", "trust",
                   "trust3", "trust4", "trustovl"]
    tr_objs = {tu: parse_obj(f"{OBJ}/{tu}.obj")
               for tu in tr_tus + tr_resident}
    tr_owner = {}
    for tu, (size, pub, ext) in tr_objs.items():
        for sym in pub:
            tr_owner[sym] = tu
    tr_group_of = {}
    for gi, grp in enumerate(tr_groups, 1):
        for tu in grp:
            tr_group_of[tu] = gi
    tr_cross = {}
    def tr_scan(tu, mygroup):
        for sym in tr_objs[tu][2]:
            o = tr_owner.get(sym)
            if o in tr_group_of and \
                    tr_group_of[o] != mygroup:
                tr_cross[sym] = tr_group_of[o]
    for tu in tr_resident:
        tr_scan(tu, 0)
    for tu, gi in tr_group_of.items():
        tr_scan(tu, gi)
    tr_addr = 0x4000
    tr_layout = {}
    for mod in tr_resident:
        tr_layout[mod] = tr_addr
        tr_addr += tr_objs[mod][0]
    tr_manager_org = tr_addr
    tr_tmpl = open(TMPL).read()
    tr_gen = tr_tmpl.replace(
        "@ORG@", "0%04xh" % tr_manager_org).replace(
        "@SEAT@", "0%04xh" % SEAT).replace(
"@NOVL@", str(len(tr_groups))).replace(
        "@SELF@", "TRUST     ").replace("@SELFTRIM@", "TRUST")
    tr_gen = tr_gen.replace(
        "__ovl_rec:      ds      32",
        "__ovl_rec:      ds      24")
    tr_gen = tr_gen.replace(
        "__ovl_size:     ds      32",
        "__ovl_size:     ds      24")
    tr_gen = tr_gen.replace(
        "__ovl_emm_addr: ds      48",
        "__ovl_emm_addr: ds      36")
    tr_gen = tr_gen.replace(
        "OVL_DEPTH       equ     128",
        "OVL_DEPTH       equ     192")
    tr_gen = tr_gen.replace('db      "CCOV"',
                            'db      "TRUSV"')
    open(f"{OUT}/teovl_gen.z80", "w").write(tr_gen)
    run([PASMO, f"{OUT}/teovl_gen.z80",
         f"{OUT}/teovl_gen.bin",
         f"{OUT}/teovl_gen.lst"])
    tr_mgr_size = os.path.getsize(
        f"{OUT}/teovl_gen.bin")
    tr_stub_org = tr_manager_org + tr_mgr_size
    tr_stub_size = 8 * len(tr_cross)
    tr_resident_end = tr_stub_org + tr_stub_size
    assert tr_resident_end <= SEAT, \
        "TRUST resident 0x%04x over seat" % \
        tr_resident_end
    mkobj(f"{OUT}/teovl_gen.bin",
          f"{OUT}/teovl_gen.lst",
          f"{OBJ}/teovl_mgr.obj", "teovl_mgr",
          base=tr_manager_org, extra=mgr_syms_list)
    tr_mgr_syms = lst_syms(f"{OUT}/teovl_gen.lst")
    tr_ovl_call = tr_mgr_syms["__ovl_call"]
    tr_func_addr = {}
    tr_group_sizes = []
    for gi, grp in enumerate(tr_groups, 1):
        off = SEAT
        for tu in grp:
            for sym, o in tr_objs[tu][1].items():
                tr_func_addr[sym] = off + o
            off += tr_objs[tu][0]
        tr_group_sizes.append(off - SEAT)
        assert off - SEAT <= SEAT_CAP, \
            "TRUST overlay %d over seat" % gi
    tr_stub_names = sorted(tr_cross)
    tr_stub_addr = {sym: tr_stub_org + 8 * i
                    for i, sym in
                    enumerate(tr_stub_names)}
    with open(f"{OUT}/testubs.z80", "w") as f:
        f.write("        org     0%04xh\n" %
                tr_stub_org)
        for sym in tr_stub_names:
            f.write("stub_%s:\n" % sym)
            f.write("        ld      a, %d\n" %
                    tr_cross[sym])
            f.write("        ld      hl, 0%04xh\n" %
                    tr_func_addr[sym])
            f.write("        jp      0%04xh\n" %
                    tr_ovl_call)
    run([PASMO, f"{OUT}/testubs.z80",
         f"{OUT}/testubs.bin", f"{OUT}/testubs.lst"])
    tl_data = open(f"{OUT}/testubs.bin", "rb").read()
    tl_lines = ["TOSOBJ 1", "MODULE testubs",
                "BASE 0x%04x" % tr_stub_org,
                "SIZE %d" % len(tl_data)]
    for i in range(0, len(tl_data), 32):
        tl_lines.append(
            "DATA " + tl_data[i:i+32].hex().upper())
    for sym in tr_stub_names:
        tl_lines.append(
            "SYM %s %d PUB" %
            (sym, tr_stub_addr[sym] - tr_stub_org))
    tl_lines.append("END")
    open(f"{OBJ}/testubs.obj", "w").write(
        "\n".join(tl_lines) + "\n")
    run([sys.executable, TLINK, "--out",
         f"{OUT}/TRUST", "--map",
         f"{OUT}/trust-resident.map", "--sym",
         f"{OUT}/trust-resident.sym", "--base",
         "0x4000", f"{OBJ}/ccrt_tl.obj",
         f"{OBJ}/ccosrt.obj", "--base",
         hex(tr_layout["trust"]),
         f"{OBJ}/trust.obj",
         f"{OBJ}/trust3.obj",
         f"{OBJ}/trust4.obj",
         f"{OBJ}/trustovl.obj",
         "--at", hex(tr_manager_org),
         f"{OBJ}/teovl_mgr.obj", "--at",
         hex(tr_stub_org), f"{OBJ}/testubs.obj"])
    tr_res_syms = {}
    for mod in tr_resident:
        for sym, o in tr_objs[mod][1].items():
            tr_res_syms[sym] = tr_layout[mod] + o
    for sym in mgr_syms_list:
        tr_res_syms[sym] = tr_mgr_syms[sym]
    for gi, grp in enumerate(tr_groups, 1):
        abs_syms = dict(tr_res_syms)
        for sym in tr_stub_names:
            if tr_cross[sym] != gi:
                abs_syms[sym] = tr_stub_addr[sym]
        for tu in grp:
            for sym in tr_objs[tu][1]:
                abs_syms.pop(sym, None)
        lines = ["TOSOBJ 1", "MODULE teabs%d" % gi,
                 "BASE REL", "SIZE 0"]
        for sym in sorted(abs_syms):
            lines.append("SYM %s %d ABS" %
                         (sym, abs_syms[sym]))
        lines.append("END")
        open(f"{OBJ}/teabs{gi}.obj", "w").write(
            "\n".join(lines) + "\n")
        name = ".TR%s.OVL" % (
            str(gi) if gi < 10 else chr(55 + gi))
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/te-ovl{gi}.map", "--at",
             hex(SEAT), f"{OBJ}/teabs{gi}.obj",
             "--base", hex(SEAT)] +
            [f"{OBJ}/{tu}.obj" for tu in grp])
    tool_sizes["TRUST"] = os.path.getsize(
        f"{OUT}/TRUST")
    print("trust: resident %d (end 0x%04x), "
          "overlays %d files, max %d/%d" %
          (tr_resident_end - 0x4000,
           tr_resident_end,
           len(tr_groups), max(tr_group_sizes),
           SEAT_CAP))
    # TRUST overlay self-build kit staging
    # (stage 5 shape, like TPROLOG):
    # Kit LSTs: src/TRUST.LST+TR1..TRB (2026-12-25).
    shutil.copy(f"{OBJ}/ccrt_tl.obj",
                os.path.join(OUT, "CCRTR.OBJ"))
    shutil.copy(f"{OBJ}/teovl_mgr.obj",
                os.path.join(OUT, "TRMGR.OBJ"))
    shutil.copy(f"{OBJ}/testubs.obj",
                os.path.join(OUT, "TRSTUB.OBJ"))
    for gi in range(1, len(tr_groups) + 1):
        shutil.copy(f"{OBJ}/teabs{gi}.obj",
                    os.path.join(OUT, f"TRABS{gi}.OBJ"))


    # size table + size checks (resident cap, seat cap)
    with open(f"{OUT}/cc-sizes.txt", "w") as f:
        f.write("resident CC: %d bytes "
                "(0x4000..0x%04x, cap %d)\n" %
                (resident_end - 0x4000, resident_end - 1,
                 RESIDENT_CAP))
        for mod in resident_mods:
            f.write("  %-10s 0x%04x %6d\n" %
                    (mod, layout[mod], objs[mod][0]))
        f.write("  %-10s 0x%04x %6d\n" %
                ("manager", manager_org, mgr_size))
        f.write("  %-10s 0x%04x %6d (%d stubs)\n" %
                ("stubs", stub_org, stub_size, len(cross)))
        f.write("overlay seat 0x%04x..0x%04x cap %d, "
                "stack 0x%04x..0xDFFF\n" %
                (SEAT, SEAT_TOP - 1, SEAT_CAP, SEAT_TOP))
        for gi, grp in enumerate(GROUPS, 1):
            name = "CC%s.OVL" % (gi if gi < 10 else
                                 chr(ord('A') + gi - 10))
            f.write("  %-8s %6d  %s\n" %
                    (name, group_sizes[gi - 1],
                     " ".join(grp)))
        f.write("overlay total %d, resident+overlay %d\n" %
                (sum(group_sizes),
                 resident_end - 0x4000 + sum(group_sizes)))
        for name in sorted(tool_sizes):
            f.write("C tool %-8s %6d\n" %
                    (name, tool_sizes[name]))
    print(open(f"{OUT}/cc-sizes.txt").read())
    print("ccbuild: resident %d/%d, overlays %d files, "
          "max %d/%d PASS" %
          (resident_end - 0x4000, RESIDENT_CAP, len(GROUPS),
           max(group_sizes), SEAT_CAP))

if __name__ == "__main__":
    main()
