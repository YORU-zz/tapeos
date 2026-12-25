#!/usr/bin/env python3
# check-sccself-fixed-point-20261225.py
#
# SCCSELF generated code follows the current SCC/CC
# calling convention (arg1 at the lowest address,
# (IY+4), (IY+6), ...; sole argument on the stack;
# printf without a count register; fsave/fload in
# source order).  The five SCCSELF stages are built
# with the host C compiler, each SCCSELF source is
# run through the five-stage pipeline, and a sample
# exercising 1/2/5-argument user functions, nested
# calls and variadic printf is compiled by the
# pipeline and executed on the hostscc Z80 core.
# The on-machine fixed point (the pipeline output
# stages recompiling their own sources byte for
# byte) is proven on xmil; see the report
# sccself-fixed-point-report-20261225.md.
#
# Run from the tapeos tree root:
#   python3 tools/check-sccself-fixed-point-20261225.py

import importlib.machinery
import importlib.util
import os
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)

SAMPLE = """\
f(a,b){return a-b;}
g(a){return a+1;}
h(a,b,c,d,e){return a*10000+b*1000+c*100+d*10+e;}
main(){printf("%d %d %d %s %c\\n",f(10,3),g(4),h(1,2,3,4,5),"ok",65);puts("done");}
"""


def run_stage(exe, src, out, cwd):
    r = subprocess.run([exe], input=f"{src}\n{out}\n",
                       capture_output=True, text=True, cwd=cwd)
    return r.stdout


def pipeline(exes, src_path, out_name, cwd):
    with open(src_path, "rb") as fh:
        data = fh.read()
    with open(os.path.join(cwd, "in.c"), "wb") as fh:
        fh.write(data)
    names = [("in.c", "out.tk"), ("out.tk", "out.ir2"),
             ("out.ir2", "out.ir3"), ("out.ir3", "out.ob"),
             ("out.ob", out_name)]
    for exe, (src, out) in zip(exes, names):
        log = run_stage(exe, src, out, cwd)
        if "OK " not in log:
            return None, log
    with open(os.path.join(cwd, out_name), "rb") as fh:
        return fh.read(), ""


def main():
    failures = []
    with tempfile.TemporaryDirectory() as tmp:
        exes = []
        for i in range(1, 6):
            exe = os.path.join(tmp, f"self{i}")
            r = subprocess.run(
                ["gcc", "-no-pie", "-w", "-o", exe,
                 os.path.join(ROOT, "src", f"sccself{i}.c")],
                capture_output=True, text=True)
            if r.returncode != 0:
                print(f"FAIL host build stage{i}: {r.stderr[-300:]}")
                return 1
            exes.append(exe)
        print("PASS host build SCCSELF1-5")
        for i in range(1, 6):
            img, log = pipeline(
                exes, os.path.join(ROOT, "src", f"sccself{i}.c"),
                f"SELF{i}", tmp)
            ok = img is not None and 970 < len(img) < 13824
            print(f"{'PASS' if ok else 'FAIL'} pipeline sccself{i}.c"
                  f" {len(img) if img else log}")
            if not ok:
                failures.append(i)
        src = os.path.join(tmp, "t.c")
        with open(src, "w") as fh:
            fh.write(SAMPLE)
        img, log = pipeline(exes, src, "TSELF", tmp)
        if img is None:
            print(f"FAIL sample pipeline {log}")
            return 1
        loader = importlib.machinery.SourceFileLoader(
            "hostscc", os.path.join(ROOT, "tools", "hostscc"))
        spec = importlib.util.spec_from_loader("hostscc", loader)
        m = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(m)
        host = m.Host([], [])
        cpu = m.CPU(host)
        cpu.mem[0x8000:0x8000 + len(img)] = img
        cpu.pc = 0x8000
        try:
            cpu.run(20000000)
        except Exception as e:
            print(f"FAIL sample run {e} pc={cpu.pc:#x}")
            return 1
        out = host.console.decode("latin-1")
        ok = out == "7 5 12345 ok A\ndone\r\n"
        print(f"{'PASS' if ok else 'FAIL'} sample run {out!r}")
        if not ok:
            failures.append("sample")
    if failures:
        print(f"{len(failures)} FAILURES", file=sys.stderr)
        return 1
    print("ALL PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
