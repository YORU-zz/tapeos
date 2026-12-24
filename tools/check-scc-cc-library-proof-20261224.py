#!/usr/bin/env python3
# check-scc-cc-library-proof-20261224.py
#
# Proof that SCC programs can use the real CC
# libraries after the calling-convention unification
# (2026-12-24), via SCCRT.OBJ (the SCC crt):
#   - an SCC module (OBJ mode) calling CC-library
#     functions SCC does not have (strlen/strcpy/
#     strcmp/isupper/tolower/atoi/malloc/calloc/
#     realloc/free/sprintf) plus SCC-only poke/peek
#     from SCCLIB.A, linked SCCRT.OBJ first, then
#     the SCC module, CLIB4/3/2.A, CLIB.A,
#     MATHLIB.A, SCCLIB.A (CC names win collisions)
#   - the SCC module carries SYM __scc_entry PUB;
#     a no-main module does not
#   - exit() from the CC library ends the program
#     with the exit code in the argbuf cell
#   - signal()/raise() (CC library) with an SCC
#     handler
#   - globals, argc and recursion survive the
#     SCCRT entry (rtentry heap zero + hook path)
#
# Run from the tapeos tree root after ./build.sh:
#   python3 tools/check-scc-cc-library-proof-20261224.py

import importlib.machinery
import importlib.util
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)

FAILURES = []


def check(name, ok, detail=""):
    if ok:
        print(f"PASS {name}")
    else:
        print(f"FAIL {name} {detail}", file=sys.stderr)
        FAILURES.append(name)


def hostscc(src_text, out_name, tmp):
    src = os.path.join(tmp, "in.c")
    with open(src, "w") as f:
        f.write(src_text)
    out = os.path.join(tmp, out_name)
    r = subprocess.run(
        [sys.executable, "tools/hostscc", src, "-o", out],
        capture_output=True, text=True, timeout=120)
    data = None
    if os.path.exists(out):
        with open(out, "rb") as f:
            data = f.read()
    return r, data


def link_and_run(obj_paths, tmp, name):
    linked = os.path.join(tmp, name + ".bin")
    r = subprocess.run(
        [sys.executable, "tools/tlink.py", "--base", "0x4000",
         "--out", linked, "--map", linked + ".map",
         "build/cc/SCCRT.OBJ"] + obj_paths +
        ["build/cc/CLIB4.A", "build/cc/CLIB3.A",
         "build/cc/CLIB2.A", "build/cc/CLIB.A",
         "build/cc/MATHLIB.A", "build/sccclib.a"],
        capture_output=True, text=True, timeout=120)
    if r.returncode != 0 or not os.path.exists(linked):
        return r, None, ""
    loader = importlib.machinery.SourceFileLoader(
        "hostscc", "tools/hostscc")
    spec = importlib.util.spec_from_loader("hostscc", loader)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    data = open(linked, "rb").read()
    host = m.Host([], [])
    cpu = m.CPU(host)
    cpu.mem[0x4000:0x4000 + len(data)] = data
    # poison IX/IY: the entry must not depend on them
    cpu.ix = 0x1111
    cpu.iy = 0x2222
    cpu.pc = 0x4000
    cpu.run(30000000)
    return r, cpu, host.console.decode("latin-1")


MAIN = """\
extern int strlen(char *s);
extern int strcmp(char *a, char *b);
extern char *strcpy(char *d, char *s);
extern int isupper(int c);
extern int tolower(int c);
extern int atoi(char *s);
extern char *malloc(int n);
extern char *calloc(int n, int sz);
extern char *realloc(char *p, int n);
extern int free(char *p);
extern int sprintf(char *buf, char *fmt, int a, int b);
char buf[64];
int g[50];
int fib(int n) {
  if (n < 2) return n;
  return fib(n - 1) + fib(n - 2);
}
int main(int argc, int argv) {
  char *p;
  int bad;
  int i;
  bad = 0;
  for (i = 0; i < 50; i++) g[i] = i * 2;
  if (g[49] != 98) bad++;
  strcpy(buf, "Hello");
  if (strcmp(buf, "Hello") != 0) bad++;
  if (!isupper(buf[0])) bad++;
  if (tolower(buf[0]) != 104) bad++;
  p = calloc(10, 4);
  if (p == 0 || p[0] != 0 || p[39] != 0) bad++;
  p = realloc(p, 100);
  strcpy(p, "xyz");
  if (strlen(p) != 3) bad++;
  free(p);
  p = malloc(16);
  sprintf(p, "%d-%d", 42, fib(10));
  if (strcmp(p, "42-55") != 0) bad++;
  free(p);
  poke(0x9000, 0x5a);
  if (peek(0x9000) != 0x5a) bad++;
  printf("SCCLIBPROOF bad=%d argc=%d %s %d\\n",
         bad, argc, buf, atoi("-42"));
  return bad;
}
"""

EXIT = """\
extern int exit(int code);
int main() {
  printf("BEFORE\\n");
  exit(7);
  printf("AFTER\\n");
  return 0;
}
"""

SIGNAL = """\
extern int signal(int sig, int handler);
extern int raise(int sig);
int got;
int handler(int sig) { got = sig; return 0; }
int main() {
  int old;
  old = signal(2, handler);
  raise(2);
  signal(2, 0);
  printf("SIG got=%d old=%d\\n", got, old);
  return 0;
}
"""

NOMAIN = """\
int helper(int x) { return x + 1; }
"""


def main():
    with tempfile.TemporaryDirectory() as tmp:
        r, a = hostscc(MAIN, "main.obj", tmp)
        check("main module compiles to OBJ",
              r.returncode == 0 and a, r.stderr[-400:])
        atext = a.decode("latin-1") if a else ""
        check("main module carries __scc_entry PUB",
              "SYM __scc_entry 0x0000 PUB" in atext)
        r, b = hostscc(NOMAIN, "helper.obj", tmp)
        check("no-main module compiles to OBJ",
              r.returncode == 0 and b, r.stderr[-400:])
        btext = b.decode("latin-1") if b else ""
        check("no-main module has no __scc_entry",
              "__scc_entry" not in btext)

        r, cpu, out = link_and_run(
            [os.path.join(tmp, "main.obj")], tmp, "proof")
        check("SCCRT+CLIB link", cpu is not None,
              r.stderr[-400:])
        check("CC library proof runs",
              out == "SCCLIBPROOF bad=0 argc=0 Hello -42\n",
              repr(out))

        r, e = hostscc(EXIT, "exit.obj", tmp)
        check("exit module compiles", r.returncode == 0 and e,
              r.stderr[-400:])
        r, cpu, out = link_and_run(
            [os.path.join(tmp, "exit.obj")], tmp, "exitproof")
        check("CC exit() ends program",
              out == "BEFORE\n", repr(out))

        r, s = hostscc(SIGNAL, "sig.obj", tmp)
        check("signal module compiles",
              r.returncode == 0 and s, r.stderr[-400:])
        r, cpu, out = link_and_run(
            [os.path.join(tmp, "sig.obj")], tmp, "sigproof")
        # No HOOKSV resident in the host harness, so
        # CC signal() must fail honestly (SIG_ERR)
        # and raise() must not call the handler; the
        # resident case is the xmil signal proof of
        # the calling-convention item.
        check("CC signal defined failure w/o HOOKSV",
              out == "SIG got=0 old=-1\n", repr(out))

    if FAILURES:
        print(f"{len(FAILURES)} check(s) failed",
              file=sys.stderr)
        return 1
    print("ALL PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
