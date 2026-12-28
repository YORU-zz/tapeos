#!/usr/bin/env python3
# check-scc-signal-fwrite-20261224.py
#
# Proof for the SCC signal item plus the fwrite /
# SCI fread additions (2026-12-24):
#   - SCC signal()/raise() with no HOOKSV resident
#     fail honestly (-1), the handler is not called,
#     and raise() under SIG_DFL returns -1.  The
#     other standard signals stay -1 in SCC/SCI
#     (B35, 2026-12-29: the generic code measured
#     +138 bytes over the scc/sci image cap; CC
#     registers and raises them).  The
#     resident KEYIN delivery (ESC at gets(), SIG_IGN
#     consumption, unregister, raise under SIG_IGN
#     returning 0) is proven on xmil with the SIG.C
#     sample now shipped on smallc.d88 together with
#     USE/HOOKSV; see the report.
#   - SCC fread/fwrite share one clib body (ids
#     42/43); SCI maps the same templates to ids
#     38/39.  Host-side here: fread reads complete
#     items, fwrite with size 0 / fp 0 returns 0 and
#     fwrite to a read stream returns 0 (error before
#     the first item).  The fwrite/fread round trip
#     through a real file, SCC and SCI (-s), is the
#     xmil proof in the report (the host harness
#     stubs fopen "w" as a defined failure).
#   - The clib dependency closure walks the libdum
#     target list (dep mask dropped); a program using
#     only fwrite must still pull x_fread/x_fputc/
#     x_fload, which the compile below exercises.
#
# Run from the tapeos tree root after ./build.sh:
#   python3 tools/check-scc-signal-fwrite-20261224.py

import importlib.machinery
import importlib.util
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(
    os.path.abspath(__file__)))
os.chdir(ROOT)
FAILURES = []


def check(name, ok, detail=""):
    if ok:
        print(f"PASS {name}")
    else:
        print(f"FAIL {name} {detail}", file=sys.stderr)
        FAILURES.append(name)


SIG = """\
int got;
int handler(int sig) { got = sig; return 0; }
int main() {
  int bad;
  bad = 0;
  got = 0;
  if (signal(2, handler) != -1) bad = bad + 1;
  if (raise(2) != -1) bad = bad + 2;
  if (got != 0) bad = bad + 4;
  if (signal(3, handler) != -1) bad = bad + 8;
  if (raise(3) != -1) bad = bad + 16;
  if (signal(15, handler) != -1) bad = bad + 32;
  if (raise(15) != -1) bad = bad + 64;
  if (raise(6) != -1) bad = bad + 128;
  printf("SIG bad=%d got=%d\\n", bad, got);
  return 0;
}
"""

FW = """\
char buf[32];
int main() {
  int h; int bad;
  bad = 0;
  h = fopen("DATA.TXT", "r");
  if (h == 0) bad = bad + 1;
  if (fread(buf, 4, 2, h) != 2) bad = bad + 2;
  if (buf[0] != 48 || buf[7] != 55) bad = bad + 4;
  if (fwrite(buf, 0, 5, h) != 0) bad = bad + 8;
  if (fwrite(buf, 1, 0, h) != 0) bad = bad + 16;
  if (fwrite(buf, 1, 5, 0) != 0) bad = bad + 32;
  if (fwrite(buf, 4, 2, h) != 0) bad = bad + 64;
  fclose(h);
  printf("FW bad=%d %c%c\\n", bad, buf[0], buf[7]);
  return 0;
}
"""


def load_hostscc():
    loader = importlib.machinery.SourceFileLoader(
        "hostscc", "tools/hostscc")
    spec = importlib.util.spec_from_loader(
        "hostscc", loader)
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
        return None
    data = open(out, "rb").read()
    cfio = open("build/cfio.bin", "rb").read()
    m = load_hostscc()
    host = m.Host(
        [(".CFIO", cfio, 0x9000),
         ("DATA.TXT", b"0123456789ABCDEFGHIJ", 0x8000)],
        [])
    cpu = m.CPU(host)
    cpu.mem[0x8000:0x8000 + len(data)] = data
    cpu.pc = 0x8000
    try:
        cpu.run(30000000)
    except Exception as e:
        check(f"{name} run completes", False,
              f"{e} console={host.console!r}")
        return None
    return host.console.decode("latin-1")


def main():
    with tempfile.TemporaryDirectory() as tmp:
        text = compile_and_run(SIG, "sig", tmp)
        check("signal defined failure w/o HOOKSV",
              text == "SIG bad=0 got=0\n", repr(text))
        text = compile_and_run(FW, "fw", tmp)
        check("fread/fwrite host semantics",
              text == "FW bad=0 07\n", repr(text))
    if FAILURES:
        print(f"{len(FAILURES)} check(s) failed",
              file=sys.stderr)
        return 1
    print("ALL PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
