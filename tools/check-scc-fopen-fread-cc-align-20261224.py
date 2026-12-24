#!/usr/bin/env python3
# check-scc-fopen-fread-cc-align-20261224.py
#
# Proof for the SCC fopen/fread alignment with CC
# (2026-12-24): a source using fopen/fread means the
# same in SCC and CC, whichever library it links.
#   - SCC fopen(name, mode) returns an opaque FILE *
#     (nonzero) on success, 0 on failure / no CFIO,
#     as CC's fopen does (was the bare handle 1)
#   - SCC fread(ptr, size, n, fp) is the CC stdio
#     form (new clib id 42, SCC only): complete items
#     counted, a partial final item stored but not
#     counted, 0 for size/n/fp == 0
#   - the former whole-file fread(name, addr, max)
#     is renamed fload (id 39), the fsave counterpart;
#     fsave/fload share one template, distinguished by
#     a stack marker, so fsave-first (before any
#     fload, with DIRBUF holding a directory sector)
#     cannot misroute
#   - fgets (rewritten register form to fit scc.bin
#     under the gtab cap): newline kept, capacity
#     stop, n == 1 stores only the NUL, EOF partial
#     line returned, EOF with nothing read returns 0
# The program runs on the hostscc Z80 core against
# the real CFIO module (build/cfio.bin) staged as
# .CFIO on the virtual disk, plus a custom
# SVC_FS_FIND trap (entry 7) over the same directory
# for fload.  fopen "w" needs SVC_FS_ALLOC/COMMIT,
# which the host harness stubs as defined failure,
# so the write stream is not exercised here; its
# code changed only in the "CF" magic word compare.
# SCI has no fread (empty cell, undefined-function
# error); its fopen returns the same FILE * through
# the shared clib template.
#
# Run from the tapeos tree root after ./build.sh:
#   python3 tools/check-scc-fopen-fread-cc-align-20261224.py

import importlib.machinery
import importlib.util
import os
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
FAILURES = []


def check(name, ok, detail=""):
    if ok:
        print(f"PASS {name}")
    else:
        print(f"FAIL {name} {detail}", file=sys.stderr)
        FAILURES.append(name)


PROG = """\
char buf[64];
char line[32];
int main()
{
  int h; int n; int m; int k; int bad;
  bad = 0;
  h = fopen("DATA.TXT", "r");
  if (h == 0) bad = bad + 2;
  n = fread(buf, 1, 10, h);
  if (n != 10) bad = bad + 4;
  if (buf[0] != 48 || buf[9] != 57) bad = bad + 8;
  m = fread(buf + 10, 4, 2, h);
  if (m != 2) bad = bad + 16;
  if (buf[10] != 65 || buf[17] != 72) bad = bad + 32;
  k = fread(buf + 18, 4, 10, h);
  if (k != 0) bad = bad + 64;
  if (buf[18] != 73 || buf[19] != 74) bad = bad + 128;
  if (fgetc(h) != -1) bad = bad + 256;
  if (fclose(h) != 0) bad = bad + 512;
  if (fread(buf, 1, 5, 0) != 0) bad = bad + 1024;
  if (fread(buf, 0, 5, h) != 0) bad = bad + 2048;
  if (fread(buf, 1, 0, h) != 0) bad = bad + 4096;
  if (fopen("NOSUCH.TXT", "r") != 0) bad = bad + 8192;
  fclose(h);
  printf("FF bad=%d m=%d k=%d %c%c\\n",
         bad, m, k, buf[0], buf[19]);
  return 0;
}
"""

PROG1B = """\
char line[32];
int main()
{
  int h; int bad;
  bad = 0;
  h = fopen("LINE.TXT", "r");
  if (h == 0) bad = bad + 16384;
  if (fgets(line, 32, h) == 0) bad = bad + 32768;
  if (line[0] != 97 || line[3] != 10 || line[4] != 0)
    bad = bad + 1;
  if (fgets(line, 3, h) == 0) bad = bad + 2;
  if (line[0] != 100 || line[1] != 101 || line[2] != 0)
    bad = bad + 4;
  if (fgets(line, 1, h) == 0) bad = bad + 8;
  if (line[0] != 0) bad = bad + 16;
  if (fgets(line, 32, h) == 0) bad = bad + 32;
  if (line[0] != 102 || line[1] != 10 || line[2] != 0)
    bad = bad + 64;
  if (fgets(line, 32, h) == 0) bad = bad + 128;
  if (line[0] != 120 || line[2] != 122 || line[3] != 0)
    bad = bad + 256;
  if (fgets(line, 32, h) != 0) bad = bad + 512;
  fclose(h);
  printf("FG bad=%d %c%c\\n", bad, line[0], line[2]);
  return 0;
}
"""

PROG2 = """\
char buf[64];
int main()
{
  int n; int bad;
  bad = 0;
  buf[0] = 65; buf[1] = 66;
  if (fsave("FIRST.TXT", buf, 2, 16384) != 0)
    bad = bad + 1;
  n = fload("DATA.TXT", buf, 64);
  if (n != 20) bad = bad + 2;
  if (buf[0] != 48 || buf[19] != 74) bad = bad + 4;
  if (fsave("OUT.TXT", buf, 20, 16384) != 0)
    bad = bad + 8;
  n = fload("DATA.TXT", buf, 64);
  if (n != 20 || buf[19] != 74) bad = bad + 16;
  if (fload("NOSUCH.TXT", buf, 64) != -1)
    bad = bad + 32;
  if (fload("DATA.TXT", buf, 10) != -1)
    bad = bad + 64;
  printf("FL bad=%d n=%d %c%c\\n", bad, n, buf[0], buf[19]);
  return 0;
}
"""


def load_hostscc():
    loader = importlib.machinery.SourceFileLoader(
        "hostscc", "tools/hostscc")
    spec = importlib.util.spec_from_loader("hostscc", loader)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def compile_and_run(prog, name, tmp):
    src = os.path.join(tmp, name + ".c")
    with open(src, "w") as f:
        f.write(prog)
    out = os.path.join(tmp, name + ".tosr")
    r = subprocess.run(
        [sys.executable, "tools/hostscc", src, "-o", out],
        capture_output=True, text=True, timeout=120)
    check(f"{name} compiles via hostscc",
          r.returncode == 0 and os.path.exists(out),
          r.stderr[-400:])
    if not os.path.exists(out):
        return None, None
    data = open(out, "rb").read()
    cfio = open("build/cfio.bin", "rb").read()
    m = load_hostscc()
    host = m.Host(
        [(".CFIO", cfio, 0x9000),
         ("DATA.TXT", b"0123456789ABCDEFGHIJ", 0x8000),
         ("LINE.TXT", b"abc\ndef\nxyz", 0x8000)],
        [])
    cpu = m.CPU(host)

    def t_fs_find(cpu):
        name10 = bytes(cpu.mem[0xE358:0xE358 + 10])
        for i in range(15):
            e = host.directory[16 + 16 * i:32 + 16 * i]
            if e[:10] == name10 and e[0] != 0:
                cpu.mem[0xD600:0xD610] = e
                cpu.set_hl(0xD600)
                cpu.f &= ~1
                return
        cpu.f |= 1

    def t_dwrite(cpu):
        rec = cpu.de()
        hl = cpu.hl()
        host.records[rec] = bytes(cpu.mem[hl:hl + 256])
        cpu.f &= ~1

    cpu.traps[m.SVC_BASE + 16 * 7] = t_fs_find
    cpu.traps[0xE430] = t_dwrite  # DWRITE
    cpu.mem[0x8000:0x8000 + len(data)] = data
    cpu.mem[0xD53C] = 0xFF  # old flag cell: poison
    cpu.pc = 0x8000
    try:
        cpu.run(30000000)
    except Exception as e:
        check(f"{name} run completes", False,
              f"{e} console={host.console!r} "
              f"pc={cpu.pc:#x} sp={cpu.sp:#x}")
        return None, None
    return host.console.decode("latin-1"), host


def main():
    with tempfile.TemporaryDirectory() as tmp:
        text, host = compile_and_run(PROG, "ff", tmp)
        check("FF bad=0 m=2 k=0 0J",
              text == "FF bad=0 m=2 k=0 0J\n", repr(text))
        text, host = compile_and_run(PROG1B, "fg", tmp)
        check("FG bad=0 xz",
              text == "FG bad=0 xz\n", repr(text))
        text, host = compile_and_run(PROG2, "fl", tmp)
        check("FL bad=0 n=20 0J",
              text == "FL bad=0 n=20 0J\n", repr(text))
        check("fsave captured OUT.TXT 20 bytes",
              host is not None and host.captured is not None
              and host.captured[0] == "OUT.TXT"
              and host.captured[2] == b"0123456789ABCDEFGHIJ",
              repr(host.captured if host else None))

        # Consumers of the renamed fload / new fopen
        # return must still compile.
        for name in ("sgrep", "swc", "scat", "fio"):
            path = f"src/{name}.c"
            if not os.path.exists(path):
                continue
            o = os.path.join(tmp, name + ".tosr")
            r = subprocess.run(
                [sys.executable, "tools/hostscc", path,
                 "-o", o],
                capture_output=True, text=True, timeout=180)
            check(f"{name}.c compiles",
                  r.returncode == 0 and os.path.exists(o),
                  r.stderr[-300:])

    if FAILURES:
        print(f"{len(FAILURES)} FAILURES", file=sys.stderr)
        return 1
    print("ALL PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
