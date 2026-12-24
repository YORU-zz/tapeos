#!/usr/bin/env python3
# check-selfbuild-stage5-kits-20261224.py
# Stage-5 on-machine self-build kits (2026-12-24):
# flat-link (b)/(c) programs ship a TLINK list
# src/<NAME>.LST (crt OBJ + TU OBJs + archives in
# ccbuild.py order).  This check relinks each kit
# from the existing TU objects with tools/tlink.py
# and requires byte identity with the shipped image,
# and that every TU source named by the kit exists.
# Overlay programs (CC/TASH/TPERL/TPROLOG) and CPP
# are not flat kits; they are separate child items.
import os, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
KITS = ["COBASE","TUPL","LINT","PROF","SDBG","RGEDIT",
        "TPYTHON","TPJS","TFORTH","THSP","TIAD",
        "TCOBOL","TFORT","TPASCAL","CPP"]
CRT = {"CCRT.OBJ": "build/cc/obj/ccrt.obj",
       "CCRTCC.OBJ": "build/cc/obj/ccrt_cc.obj",
       "CCRTCPP.OBJ": "build/cc/obj/ccrt_cpp.obj"}
fail = []
for name in KITS:
    lines = [l.strip() for l in open(f"src/{name}.LST") if l.strip()]
    inputs = []
    for line in lines:
        if line in CRT:
            inputs.append(CRT[line])
        elif line.endswith(".A"):
            inputs.append(f"build/cc/{line}")
        elif line.endswith(".OBJ"):
            tu = line[:-4].lower()
            if not (os.path.exists(f"src/{tu}.c") or os.path.exists(f"src/{tu}.z80")):
                fail.append(f"{name}: missing src/{tu}.c")
            inputs.append(f"build/cc/obj/{tu}.obj")
        else:
            fail.append(f"{name}: bad LST line {line}")
    with tempfile.TemporaryDirectory() as td:
        out = os.path.join(td, name)
        r = subprocess.run([sys.executable, "tools/tlink.py",
                            "--out", out, "--map", out + ".map",
                            "--base", "0x4000"] + inputs,
                           capture_output=True, text=True)
        if r.returncode != 0:
            fail.append(f"{name}: tlink failed {r.stderr[-200:]}")
            continue
        got = open(out, "rb").read()
        want = open(f"build/cc/{name}", "rb").read()
        if got != want:
            fail.append(f"{name}: relink differs {len(got)} vs {len(want)}")
        else:
            print(f"PASS {name} {len(want)}B kit relink byte-identical")
if fail:
    print("\n".join("FAIL " + f for f in fail), file=sys.stderr)
    sys.exit(1)
print("ALL PASS")
