#!/usr/bin/env python3
# ccbuild.py - CC (full K&R C compiler) packaging pipeline.
#
# First generation is a host cross-build: gcc compiles the
# compiler sources (src/cc00.c..cc34.c + src/hostplat.c) into
# a host CC, that host CC compiles every TU (compiler,
# platform layer, library, sample) into TOSOBJ 1 objects,
# pasmo assembles the runtime (src/ccrt.z80) and the overlay
# manager (tools/ccovl.z80.tmpl), and tools/tlink.py links
# the resident image (CC, load 0x4000) and the 11 overlay
# files (CC1.OVL..CCB.OVL, seat 0xC000, cap 6144 bytes).
# From the second generation on, the on-machine CC is the
# canonical compiler (self-regeneration; see
# docs/programs/cc.md).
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
GROUPS = [
    ["cc12", "cc31"],
    ["cc14", "cc29"],
    ["cc20", "cc11"],
    ["cc05", "cc07"],
    ["cc18", "cc15"],
    ["cc22", "cc23"],
    ["cc27", "cc25", "cc26"],
    ["cc30", "cc10", "toscold"],
    ["cc06", "cc08", "cc32"],
    ["cc33", "cc34", "cc09"],
    ["cc24", "cc19", "cc21"],
    ["cc17", "cc16", "cc28"],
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

def mkobj(binpath, lstpath, outpath, module, base=0x4000,
          extra=()):
    # Wrap an assembled binary as TOSOBJ 1.  With the
    # default base, exports are labels starting with "__"
    # plus extra names; symbols >= 0x9000 are emitted ABS
    # (scratch tables) and crt_main_call becomes EXT main +
    # REL.  With an explicit base, only extra names export.
    data = open(binpath, "rb").read()
    syms = lst_syms(lstpath)
    lines = ["TOSOBJ 1", "MODULE " + module,
             "BASE 0x%04x" % base, "SIZE %d" % len(data)]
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
            lines.append("EXT main")
            lines.append("REL %d A16 main 0"
                         % (syms["crt_main_call"] - 0x4000 + 1))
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

def build_cc_host():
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
            td = tempfile.mkdtemp(prefix="cc-host-", dir=d)
        except OSError as e:
            last = e
            continue
        atexit.register(shutil.rmtree, td, ignore_errors=True)
        exe = os.path.join(td, "cc_host")
        run([GCC, "-O1", "-w", "-o", exe] +
            [f"{SRC}/cc{i:02d}.c" for i in range(35)] +
            [f"{SRC}/hostplat.c"])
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
        "ccbuild: no executable temp dir for cc_host "
        "(tried %s): %s" % (", ".join(cands), last))

def main():
    os.makedirs(OBJ, exist_ok=True)
    # host compiler (first generation)
    cc_host = build_cc_host()
    tus = [f"cc{i:02d}" for i in range(35)] + \
        ["tosplat", "toscold", "ccovl", "stdio", "printf",
         "string", "stdlib", "malloc", "scheme", "scmlib",
         "fcore", "fcore2",
         "math", "math2", "math3"]
    for tu in tus:
        run([cc_host, f"{SRC}/{tu}.c",
             f"{OBJ}/{tu}.obj"])
    run([cc_host, f"{SRC}/ccsample.c",
         f"{OBJ}/ccsample.obj"])
    run([cc_host, f"{SRC}/mathsample.c",
         f"{OBJ}/mathsample.obj"])
    run([cc_host, f"{SRC}/mathsample2.c",
         f"{OBJ}/mathsample2.obj"])
    # C versions of the small filter tools, beside
    # the Z80 and WICS versions (docs/programs/
    # c-tools.md); linked below once CLIB.A exists.
    for tu in ["ccat", "cwc", "cgrep", "scmsamp",
               "cobase", "cobase2"]:
        run([cc_host, f"{SRC}/{tu}.c",
             f"{OBJ}/{tu}.obj"])
    # ccrt full (library) and truncated (CC resident:
    # cut the CFIO/signal/exec tail, library-only)
    run([PASMO, f"{SRC}/ccrt.z80", f"{OUT}/ccrt.bin",
         f"{OUT}/ccrt.lst"])
    mkobj(f"{OUT}/ccrt.bin", f"{OUT}/ccrt.lst",
          f"{OBJ}/ccrt.obj", "ccrt")
    lines = open(f"{SRC}/ccrt.z80").read().splitlines(True)
    cut = next(i for i, l in enumerate(lines)
               if "CFIO loader" in l)
    open(f"{OUT}/ccrt_cc.z80", "w").write(
        "".join(lines[:cut - 1]))
    run([PASMO, f"{OUT}/ccrt_cc.z80",
         f"{OUT}/ccrt_cc.bin", f"{OUT}/ccrt_cc.lst"])
    mkobj(f"{OUT}/ccrt_cc.bin", f"{OUT}/ccrt_cc.lst",
          f"{OBJ}/ccrt_cc.obj", "ccrt_cc")

    objs = {tu: parse_obj(f"{OBJ}/{tu}.obj")
            for tu in tus + ["ccrt_cc", "ccrt"]}
    owner = {}
    for tu, (size, pub, ext) in objs.items():
        for s in pub:
            owner[s] = tu
    group_of = {}
    for gi, grp in enumerate(GROUPS, 1):
        for tu in grp:
            group_of[tu] = gi
    resident_mods = ["ccrt_cc", "tosplat", "cc00"] + \
        RESIDENT_TUS + ["ccovl"]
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
                  .replace("@NOVL@", str(len(GROUPS)))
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
                     "__ovl_emm_alloc", "__ovl_load_c",
                     "__ovl_emm_put", "__ovl_big_get",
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
           "--base", hex(layout["tosplat"])]
    for mod in resident_mods[1:]:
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
    # Archives by domain, each under the 64 KB file
    # limit: CLIB.A (stdio/printf/string/stdlib),
    # MATHLIB.A (float core + __ftoa; printf %f
    # formatting calls __ftoa, so a program using
    # printf links MATHLIB.A too -- LINK.LST does),
    # MATHLIB2.A (math functions), SCHEME.A (split
    # out of CLIB.A when %f arrived: CLIB.A had 46
    # bytes of headroom).  Member order is
    # dependency order; TLINK rescans to fixpoint.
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
                   ("printf", "PRINTF.OBJ"),
                   ("string", "STRING.OBJ"),
                   ("stdlib", "STDLIB.OBJ")])
    # MATHLIB is two archives: the text objects of
    # all four members would exceed 64 KB in one.
    # Float arithmetic alone needs only MATHLIB.A;
    # the math.h functions are in MATHLIB2.A.
    # malloc is its own archive: CLIB.A is within
    # 6.5 KB of the 64 KB limit and MALLOC.OBJ is
    # about 9.4 KB of object text (the SCHEME.A /
    # MATHLIB2.A split precedent).  LINK.LST names
    # it; TLINK pulls it only when referenced.
    write_archive("CLIB2.A",
                  [("malloc", "MALLOC.OBJ")])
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
    # LINK.LST is for the cc.d88 sample flow, so it
    # names only archives on that disk (MATHLIB2.A
    # is on cc2.d88; add it for math.h functions).
    open(os.path.join(OUT, "LINK.LST"), "w").write(
        "CCRT.OBJ\nSAMPLE.OBJ\nCLIB.A\nCLIB2.A\n"
        "MATHLIB.A\n")
    # link the C tools at 0x4000 (CCRT + tool + CLIB.A
    # pull), the same shape an on-machine build makes
    tool_sizes = {}
    for tu, name in [("ccat", "CCAT"), ("cwc", "CWC"),
                     ("cgrep", "CGREP"),
                     ("scmsamp", "SCMSAMP"),
                     ("cobase", "COBASE")]:
        # COBASE is two TUs (cobase + cobase2):
        # one TU hit CC's relocation cap
        extra = [f"{OBJ}/cobase2.obj"] \
            if tu == "cobase" else []
        run([sys.executable, TLINK, "--out",
             f"{OUT}/{name}", "--map",
             f"{OUT}/{tu}.map", "--base", "0x4000",
             f"{OBJ}/ccrt.obj", f"{OBJ}/{tu}.obj"] +
            # SCHEME.A first: SCMLIB.OBJ needs string
            # members from CLIB.A, and TLINK archive
            # pulling does not rescan earlier archives
            extra + [os.path.join(OUT, "SCHEME.A"),
                     os.path.join(OUT, "CLIB.A"),
                     os.path.join(OUT, "CLIB2.A"),
                     os.path.join(OUT, "MATHLIB.A"),
                     os.path.join(OUT, "MATHLIB2.A")])
        tool_sizes[name] = os.path.getsize(
            f"{OUT}/{name}")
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
        assert tool_sizes[name] < 0xA000, \
            name + " over the program seat"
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
