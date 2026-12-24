#!/usr/bin/env python3
# check-tlink-span-expansion-20261224.py
# TLINK span/symbol expansion (2026-12-24): the
# on-machine linker limits must cover the stage-5
# kits (largest image TIAD 40,831B, longest list
# 14 inputs) and the CC resident modules (~510
# symbols each, 537 unique PUB/ABS).  Parses the
# constants out of src/tlink.z80 and the kit/CC
# objects, and asserts coverage.  Guest (xmil)
# verification of a 40,016B EMM-staged link and
# its -r form against the host image is recorded
# in the expansion report; this check is the
# host-side regression guard.
import glob, os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
src = open("src/tlink.z80").read()
def const(name):
    m = re.search(rf"^{name}\s+equ\s+([0-9a-fx]+)h?\b", src, re.M)
    assert m, name
    v = m.group(1)
    return int(v, 16) if v.endswith("h") or "x" in v else int(v)
# hex equ values are written like 0c000h
def const_hex(name):
    m = re.search(rf"^{name}\s+equ\s+0([0-9a-f]+)h\b", src, re.M)
    assert m, name
    return int(m.group(1), 16)
maxmod, gmax, lmax = const("MAXMOD"), const("GMAX"), const("LMAX")
imgmax = const_hex("IMGMAX")
fail = []
# kits: list length and image size coverage
for lst in glob.glob("src/*.LST"):
    n = len([l for l in open(lst) if l.strip()])
    if n > maxmod:
        fail.append(f"{lst}: {n} inputs > MAXMOD {maxmod}")
for name in ["CPP","TPYTHON","TPJS","TFORTH","THSP",
             "TIAD","TCOBOL","TFORT","TPASCAL"]:
    size = os.path.getsize(f"build/cc/{name}")
    if size > imgmax:
        fail.append(f"{name}: {size}B > IMGMAX {imgmax}")
    else:
        print(f"PASS {name} {size}B <= IMGMAX {imgmax}")
# CC resident symbols
names = set(); worst = 0
for f in glob.glob("build/cc/obj/ccabs*.obj"):
    t = open(f, errors="ignore").read()
    syms = re.findall(r"^SYM (\S+) .* (PUB|ABS)$", t, re.M)
    worst = max(worst, len(re.findall(r"^SYM ", t, re.M)))
    names.update(n for n, _ in syms)
if len(names) > gmax:
    fail.append(f"CC globals {len(names)} > GMAX {gmax}")
if worst > lmax:
    fail.append(f"CC module symbols {worst} > LMAX {lmax}")
print(f"PASS CC globals {len(names)} <= {gmax}, "
      f"module symbols {worst} <= {lmax}, MAXMOD {maxmod}")
if fail:
    print("\n".join("FAIL " + f for f in fail), file=sys.stderr)
    sys.exit(1)
print("ALL PASS")
