#!/usr/bin/env python3
# check-scc-cc-calling-convention-20261224.py
#
# Proof for the SCC/SCI calling convention unified with
# CC (2026-12-24): argument slots lie in source order at
# ascending addresses, arg1 lowest, as a CC callee reads
# them at (IX+4), (IX+6), ....
#   - an SCC program with 0/1/2/3/4/5-argument user
#     functions, nested multi-argument calls, printf
#     with several conversions (no count register),
#     clib multi-argument externals (poke/rd/wr) and
#     main(argc, argv) compiles to TOSOBJ via hostscc
#   - a hand-written TOSOBJ module in the CC convention
#     (IX frame, right-to-left pushes) both is called
#     from SCC (ccadd) and calls back into an SCC
#     function (call_scc -> sccadd): the two directions
#     of the unified layout
#   - SCCLIB.A (tools/mksccclib, incl. the _revargs
#     member for >= 5 arguments) plus FEM.OBJ
#     (tools/mkfemsclib) link with tools/tlink.py
#   - the linked TOSR runs on the hostscc Z80 core and
#     must print the expected line; the FEM 4-argument
#     read/write round-trip runs with the static-arena
#     fallback (EPADR planted as SCF/RET, no EMM pool)
# scmcall's CC form (name, argc, ...) and signal/raise
# need SCMCORE/HOOKSV resident, so they are proven on
# xmil, not here.  Real CC-compiled library use is the
# next queue item; this check proves the layout itself.
#
# Run from the tapeos tree root after building SCC
# (build/clibtab.inc must exist):
#   PASMO=pasmo python3 \
#     tools/check-scc-cc-calling-convention-20261224.py
# Exit status 0 and one PASS line per check.

import importlib.machinery
import importlib.util
import os
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True

ROOT = os.path.dirname(os.path.dirname(
    os.path.abspath(__file__)))
os.chdir(ROOT)
PASMO = os.environ.get("PASMO", "pasmo")
FAILURES = []


def check(name, ok, detail=""):
    if ok:
        print(f"PASS {name}")
    else:
        print(f"FAIL {name} {detail}", file=sys.stderr)
        FAILURES.append(name)


PROG = """\
extern int ccadd(int a, int b, int c);
extern int call_scc(int a, int b, int c);
extern int fem_alloc(int size);
extern int fem_free(int h);
extern int fem_read(int h, int off, int buf, int len);
extern int fem_write(int h, int off, int buf, int len);
int sccadd(int a, int b, int c) {
  return a * 100 + b * 10 + c;
}
int f0() { return 7; }
int f1(int a) { return a + 1; }
int f2(int a, int b) { return a - b; }
int f4(int a, int b, int c, int d) {
  return a * 1000 + b * 100 + c * 10 + d;
}
int f5(int a, int b, int c, int d, int e) {
  return a * 10000 + b * 1000 + c * 100 + d * 10 + e;
}
char buf[8];
int main(argc, argv)
int argc;
int *argv;
{
  int bad; int h; int i;
  bad = 0;
  if (argc != 0) bad = bad + 1;
  if (f0() != 7) bad = bad + 2;
  if (f1(41) != 42) bad = bad + 4;
  if (f2(10, 3) != 7) bad = bad + 8;
  if (sccadd(1, 2, 3) != 123) bad = bad + 16;
  if (f4(1, 2, 3, 4) != 1234) bad = bad + 32;
  if (f5(1, 2, 3, 4, 5) != 12345) bad = bad + 64;
  if (sccadd(f2(5, 4), f1(1), 3) != 123) bad = bad + 128;
  if (ccadd(4, 5, 6) != 456) bad = bad + 256;
  if (call_scc(7, 8, 9) != 789) bad = bad + 512;
  poke(buf, 65);
  poke(buf + 1, 66);
  if (peek(buf) != 65) bad = bad + 1024;
  wr(buf + 2, 0x1234);
  if (rd(buf + 2) != 0x1234) bad = bad + 2048;
  h = fem_alloc(64);
  if (h == 0) bad = bad + 4096;
  for (i = 0; i < 8; i = i + 1) poke(buf + i, i + 10);
  if (fem_write(h, 8, buf, 8) != 8) bad = bad + 8192;
  for (i = 0; i < 8; i = i + 1) poke(buf + i, 0);
  if (fem_read(h, 8, buf, 8) != 8) bad = bad + 16384;
  if (peek(buf + 7) != 17) bad = bad + 32768;
  fem_free(h);
  printf("CCCONV bad=%d %d %d %d\\n", bad,
         sccadd(9, 8, 7), ccadd(1, 1, 1), f5(1, 2, 3, 4, 5));
  return 0;
}
"""

# CC-convention module, hand-assembled.  ccadd builds an
# IX frame exactly as CC's __enter does (saved IX at
# IX+0, return at IX+2, arg1 at IX+4) and preserves IY
# by not touching it.  call_scc pushes its arguments
# right to left, as CC code does, and calls the SCC
# function sccadd (IY frame, arg1 at IY+4).
CCASM = """\
        org     0
ccadd:
        push    ix
        ld      ix, 0
        add     ix, sp
        ld      l, (ix + 4)
        ld      h, (ix + 5)     ; a
        ld      e, l
        ld      d, h
        add     hl, hl
        add     hl, hl
        add     hl, de          ; 5a
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl          ; 80a
        ld      e, (ix + 4)
        ld      d, (ix + 5)
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de          ; 90a
        ld      e, (ix + 4)
        ld      d, (ix + 5)
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de
        add     hl, de          ; 100a
        push    hl
        ld      l, (ix + 6)
        ld      h, (ix + 7)     ; b
        ld      e, l
        ld      d, h
        add     hl, hl
        add     hl, hl
        add     hl, de          ; 5b
        add     hl, hl          ; 10b
        pop     de
        add     hl, de          ; 100a + 10b
        ld      e, (ix + 8)
        ld      d, (ix + 9)     ; c
        add     hl, de
        pop     ix
        ret
call_scc:
        push    ix
        ld      ix, 0
        add     ix, sp
        ld      l, (ix + 8)
        ld      h, (ix + 9)
        push    hl              ; c first (right to left)
        ld      l, (ix + 6)
        ld      h, (ix + 7)
        push    hl              ; b
        ld      l, (ix + 4)
        ld      h, (ix + 5)
        push    hl              ; a last: lowest address
        call    sccadd_ext
        pop     de
        pop     de
        pop     de
        pop     ix
        ret
sccadd_ext:
        jp      0               ; patched by REL to sccadd
"""


def main():
    with tempfile.TemporaryDirectory() as tmp:
        src = os.path.join(tmp, "ccconv.c")
        with open(src, "w") as f:
            f.write(PROG)
        obj = os.path.join(tmp, "ccconv.obj")
        r = subprocess.run(
            [sys.executable, "tools/hostscc", src,
             "-o", obj],
            capture_output=True, text=True, timeout=120)
        check("SCC program compiles to OBJ",
              r.returncode == 0 and os.path.exists(obj),
              r.stderr[-400:])
        if os.path.exists(obj):
            text = open(obj).read()
            check("EXT _revargs (5-argument call)",
                  "\nEXT _revargs\n" in text)
            check("EXT ccadd", "\nEXT ccadd\n" in text)
            check("PUB sccadd", "SYM sccadd" in text and "PUB" in text)

        # CC-convention module as TOSOBJ text: assemble
        # with pasmo, then spell DATA/PUB/EXT/REL in the
        # TOSOBJ 1 form (see tools/mksccclib).
        asm = os.path.join(tmp, "ccmod.z80")
        with open(asm, "w") as f:
            f.write(CCASM)
        binp = os.path.join(tmp, "ccmod.bin")
        symp = os.path.join(tmp, "ccmod.sym")
        r = subprocess.run([PASMO, asm, binp, symp],
                           capture_output=True, text=True,
                           timeout=60)
        check("CC module assembles", r.returncode == 0,
              r.stderr[-400:])
        ccobj = os.path.join(tmp, "ccmod.obj")
        if r.returncode == 0:
            data = open(binp, "rb").read()
            syms = {}
            for line in open(symp):
                parts = line.split()
                if len(parts) == 3 and parts[1] == "EQU":
                    syms[parts[0]] = int(
                        parts[2].rstrip("Hh"), 16)
            # the JP sccadd_ext operand is the last word
            relpos = len(data) - 2
            lines = ["TOSOBJ 1", "MODULE CCMOD",
                     "BASE REL", f"SIZE {len(data)}",
                     "DATA " + data.hex(),
                     f"SYM ccadd {syms['ccadd']} PUB",
                     f"SYM call_scc {syms['call_scc']} PUB",
                     "EXT sccadd",
                     # CALL sccadd_ext operand -> own stub
                     f"REL {syms['sccadd_ext'] - 8} A16 "
                     f"@SEG {syms['sccadd_ext']}",
                     f"REL {relpos} A16 sccadd 0",
                     "END"]
            with open(ccobj, "w") as f:
                f.write("\n".join(lines) + "\n")
            check("CC module TOSOBJ written", True)

        clib_a = os.path.join(tmp, "sccclib.a")
        r = subprocess.run(
            [sys.executable, "tools/mksccclib",
             "build/clibtab.inc", clib_a],
            capture_output=True, text=True, timeout=60)
        check("mksccclib generates archive",
              r.returncode == 0, r.stderr[-400:])
        if os.path.exists(clib_a):
            check("SCCLIB.A has _revargs member",
                  "_revargs" in open(clib_a).read())
        r = subprocess.run(
            [sys.executable, "tools/mkfemsclib", PASMO,
             "src/femsc.z80", clib_a],
            capture_output=True, text=True, timeout=60)
        check("mkfemsclib appends FEM.OBJ",
              r.returncode == 0 and
              "MEMBER FEM.OBJ" in open(clib_a).read(),
              r.stderr[-400:])

        linked = os.path.join(tmp, "linked.tosr")
        r = subprocess.run(
            [sys.executable, "tools/tlink.py", "--reloc",
             "--base", "0x8000", "--out", linked, obj,
             ccobj, clib_a],
            capture_output=True, text=True, timeout=60)
        check("tlink.py links SCC + CC module + SCCLIB.A",
              r.returncode == 0 and
              os.path.exists(linked),
              r.stderr[-400:] + r.stdout[-400:])

        if os.path.exists(linked):
            loader = importlib.machinery.SourceFileLoader(
                "hostscc", "tools/hostscc")
            spec = importlib.util.spec_from_loader(
                "hostscc", loader)
            m = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(m)
            data = open(linked, "rb").read()
            host = m.Host([], [])
            cpu = m.CPU(host)
            cpu.mem[0x8000:0x8000 + len(data)] = data
            # EPADR with no pool: SCF; RET (FEM fallback)
            cpu.mem[0xE466] = 0x37
            cpu.mem[0xE467] = 0xC9
            cpu.pc = 0x8000
            try:
                cpu.run(10000000)
            except Exception as e:
                check("run completes", False,
                      f"{e} console={host.console!r} "
                      f"pc={cpu.pc:#x} sp={cpu.sp:#x}")
                return 1
            out = host.console.decode("latin-1")
            check("run: CCCONV bad=0 987 111 12345",
                  out == "CCCONV bad=0 987 111 12345\n",
                  repr(out))

    if FAILURES:
        print(f"{len(FAILURES)} FAILURES",
              file=sys.stderr)
        return 1
    print("ALL PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
