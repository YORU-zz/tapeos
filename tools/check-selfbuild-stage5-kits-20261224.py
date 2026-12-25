#!/usr/bin/env python3
# check-selfbuild-stage5-kits-20261224.py
# Stage-5 on-machine self-build kits (2026-12-24):
# flat-link (b)/(c) programs ship a TLINK list
# src/<NAME>.LST (crt OBJ + TU OBJs + archives in
# ccbuild.py order).  This check relinks each kit
# from the existing TU objects with tools/tlink.py
# and requires byte identity with the shipped image,
# and that every TU source named by the kit exists.
# CPP is a flat kit like the rest.  The overlay
# program CC got its kit 2026-12-25 (src/CC.LST for
# the resident image, src/CC1.LST..CCD.LST for the
# 13 overlays at seat 0xC000; the manager/stub/ABS
# objects are generated and ship in the kit, staged
# by ccbuild.py as build/cc/CCMGR.OBJ etc.).
# TASH/TPERL/TPROLOG overlay kits landed
# 2026-12-25 the same shape (resident LST +
# TA/TP/TQ overlay LSTs at seat 0xC000).
import os, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
KITS = ["COBASE","TUPL","LINT","PROF","SDBG","RGEDIT",
        "TPYTHON","TPJS","TFORTH","THSP","TIAD",
        "TCOBOL","TFORT","TPASCAL","CPP",
        "TCASL","TLUCID"]
CRT = {"CCRT.OBJ": "build/cc/obj/ccrt.obj",
       "CCRTCC.OBJ": "build/cc/CCRTCC.OBJ",
       "CPPRT.OBJ": "build/cc/obj/ccrt_cpp.obj"}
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
# CC overlay kit: resident packs from 0x4000 (the
# manager/stub modules are absolute and land at
# their own BASE, exactly the on-machine TLINK
# placement rule), overlays pack from the 0xC000
# seat behind their ABS module.
CCKIT = {"CCRTCC.OBJ": "build/cc/CCRTCC.OBJ",
         "CCFS2.OBJ": "build/cc/CCFS2.OBJ",
         "CCOSRT.OBJ": "build/cc/CCOSRT.OBJ",
         "CCMGR.OBJ": "build/cc/CCMGR.OBJ",
         "CCSTUB.OBJ": "build/cc/CCSTUB.OBJ"}
for tag in "123456789ABCD":
    CCKIT[f"CCABS{tag}.OBJ"] = f"build/cc/CCABS{tag}.OBJ"
for lst, base, image in [("CC", "0x4000", "CC")] + [
        (f"CC{t}", "0xc000", f"CC{t}.OVL")
        for t in "123456789ABCD"]:
    lines = [l.strip() for l in open(f"src/{lst}.LST") if l.strip()]
    inputs = []
    for line in lines:
        if line in CCKIT:
            inputs.append(CCKIT[line])
        elif line.endswith(".OBJ"):
            tu = line[:-4].lower()
            if not os.path.exists(f"src/{tu}.c"):
                fail.append(f"{lst}: missing src/{tu}.c")
            inputs.append(f"build/cc/obj/{tu}.obj")
        else:
            fail.append(f"{lst}: bad LST line {line}")
    with tempfile.TemporaryDirectory() as td:
        out = os.path.join(td, lst)
        r = subprocess.run([sys.executable, "tools/tlink.py",
                            "--out", out, "--map", out + ".map",
                            "--base", base] + inputs,
                           capture_output=True, text=True)
        if r.returncode != 0:
            fail.append(f"{lst}: tlink failed {r.stderr[-200:]}")
            continue
        got = open(out, "rb").read()
        want = open(f"build/cc/{image}", "rb").read()
        if got != want:
            fail.append(f"{lst}: relink differs {len(got)} vs {len(want)}")
        else:
            print(f"PASS {lst} {len(want)}B kit relink byte-identical")
# TASH/TPERL/TPROLOG overlay kits: same shape
# as CC.  Kit objects staged by ccbuild.py in
# build/cc/ (crt/manager/stub/ABS, plus the
# asm tashexec as TAEXEC.OBJ); C TUs relink
# from their host objects here and compile
# on-machine in the xmil proof.
OVLKITS = [
    ("TASH", "TA", "123456789ABCD", ".TA%s.OVL"),
    ("TPERL", "TP", "123456789ABCDEFGHIJKL",
     ".TP%s.OVL"),
    ("TPROLOG", "TQ", "12345678", ".TQ%s.OVL"),
    ("TLUA", "TL", "12345678", ".TL%s.OVL"),
    ("TERL", "TE", "1234567", ".TE%s.OVL"),
    ("TOZ", "TO", "123456789", ".TO%s.OVL"),
    ("TGO", "TG", "123456789AB", ".TG%s.OVL"),
    ("TRUST", "TR", "123456789AB", ".TR%s.OVL"),
]
KITOBJ = {"CCRTTP.OBJ", "TAMGR.OBJ", "TASTUB.OBJ",
          "TAEXEC.OBJ", "TPMGR.OBJ", "TPSTUB.OBJ",
          "TQMGR.OBJ", "TQSTUB.OBJ", "CCRTTL.OBJ",
          "TLMGR.OBJ", "TLSTUB.OBJ", "CCRTE.OBJ",
          "TEMGR.OBJ", "TESTUB.OBJ", "CCROZ.OBJ",
          "TOMGR.OBJ", "TOSTUB.OBJ", "CCRTTG.OBJ",
          "TGMGR.OBJ", "TGSTUB.OBJ", "CCRTR.OBJ",
          "TRMGR.OBJ", "TRSTUB.OBJ", "CCOSRT.OBJ"}
for _prog, _pre, _tags, _img in OVLKITS:
    for _t in _tags:
        KITOBJ.add(f"{_pre}ABS{_t}.OBJ")
for prog, pre, tags, img in OVLKITS:
    for lst, base, image in [(prog, "0x4000", prog)] + [
            (f"{pre}{t}", "0xc000", img % t)
            for t in tags]:
        lines = [l.strip() for l in
                 open(f"src/{lst}.LST") if l.strip()]
        inputs = []
        for line in lines:
            if line in KITOBJ or os.path.exists(
                    f"build/cc/{line}"):
                inputs.append(f"build/cc/{line}")
            elif line.endswith(".OBJ"):
                tu = line[:-4].lower()
                if not os.path.exists(f"src/{tu}.c"):
                    fail.append(
                        f"{lst}: missing src/{tu}.c")
                inputs.append(
                    f"build/cc/obj/{tu}.obj")
            else:
                fail.append(
                    f"{lst}: bad LST line {line}")
        with tempfile.TemporaryDirectory() as td:
            out = os.path.join(td, lst)
            r = subprocess.run(
                [sys.executable, "tools/tlink.py",
                 "--out", out, "--map", out + ".map",
                 "--base", base] + inputs,
                capture_output=True, text=True)
            if r.returncode != 0:
                fail.append(
                    f"{lst}: tlink failed "
                    f"{r.stderr[-200:]}")
                continue
            got = open(out, "rb").read()
            want = open(f"build/cc/{image}",
                        "rb").read()
            if got != want:
                fail.append(
                    f"{lst}: relink differs "
                    f"{len(got)} vs {len(want)}")
            else:
                print(f"PASS {lst} {len(want)}B kit "
                      "relink byte-identical")
if fail:
    print("\n".join("FAIL " + f for f in fail), file=sys.stderr)
    sys.exit(1)
print("ALL PASS")
