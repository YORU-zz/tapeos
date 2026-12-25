#!/usr/bin/env python3
# check-b9-ddmap-exec-20261225.py
# Shelf B9 dd-mmap execution proofs (2026-12-25):
# host-side regression guard for the three proofs
# whose guest (xmil) runs are recorded in the B9
# report.
#  1. CC-generated image under DDMAP exec:
#     build/cc/CCHELLO is a TOSR image that fits
#     the 64-block SYS: run from the released
#     pool seat but exceeds the 19-block MM0:
#     low zone and the 6-block seat-tail borrow,
#     so the proof exercises the seat SYS: path.
#     The sample-grade CC image (ccsample linked
#     the documented way) exceeds even the seat
#     run: that empty cell stays PATHRUN-only.
#  2. RREL in-place on MM0:: RRELDEMO fits the
#     19-block low zone (it did not fit the old
#     1-block initial free run).
#  3. On-machine TLINK -r span: IMGMAX covers a
#     sample-grade span plus bitmap and trailer,
#     and a synthetic 27,000-byte module (whose
#     -r output exceeds the old 27,648-byte cap)
#     links --reloc on the host; the guest link
#     of the same module is byte-compared in the
#     B9 xmil evidence.
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(
    os.path.abspath(__file__)))
os.chdir(ROOT)
fail = []
def check(name, ok, detail=""):
    print(("PASS " if ok else "FAIL ") + name +
          ((" " + detail) if detail else ""))
    if not ok:
        fail.append(name)

# 1. CCHELLO TOSR shape and size window
img = open("build/cc/CCHELLO", "rb").read()
check("CCHELLO size window",
      19 * 256 < len(img) <= 64 * 256,
      f"{len(img)}B")
trailer = img[-16:]
check("CCHELLO TOSR trailer",
      trailer[:2] == b"TR" and trailer[2] == 1
      and trailer[3] == 0x04,
      trailer[:4].hex())
origin = trailer[4]
check("CCHELLO origin page 0x40", origin == 0x40,
      f"0x{origin:02x}")

# sample-grade CC image exceeds the seat run
with tempfile.TemporaryDirectory() as td:
    out = os.path.join(td, "SAMPLE")
    subprocess.run(
        [sys.executable, "tools/tlink.py",
         "--reloc", "--out", out,
         "--base", "0x4000",
         "build/cc/CCRT.OBJ",
         "build/cc/obj/ccsample.obj",
         "build/cc/CLIB4.A", "build/cc/CLIB3.A",
         "build/cc/CLIB2.A", "build/cc/CLIB.A",
         "build/cc/MATHLIB.A"],
        check=True, capture_output=True)
    sample = os.path.getsize(out)
check("SAMPLE TOSR exceeds seat SYS run",
      sample > 64 * 256, f"{sample}B")

# 2. RRELDEMO fits the MM0: low zone
rrel = os.path.getsize("build/rreldemo.bin")
check("RRELDEMO fits low zone",
      rrel <= 19 * 256, f"{rrel}B")
head = open("build/rreldemo.bin", "rb").read(64)
check("RRELDEMO RREL header", b"RREL" in head)

# 3. TLINK -r span ceiling
src = open("src/tlink.z80").read()
m = re.search(r"^IMGMAX\s+equ\s+0([0-9a-f]+)h\b",
              src, re.M)
imgmax = int(m.group(1), 16)
check("IMGMAX covers SAMPLE TOSR",
      sample <= imgmax,
      f"{sample} <= {imgmax}")
span = 27000
synth_out = span + (span + 7) // 8 + 16
check("synthetic -r output over old cap",
      27648 < synth_out <= imgmax,
      f"{synth_out}B")
with tempfile.TemporaryDirectory() as td:
    obj = os.path.join(td, "bigspan.obj")
    with open(obj, "w") as f:
        f.write("TOSOBJ 1\nMODULE bigspan\n"
                "BASE REL\nSIZE %d\n" % span)
        data = bytearray(span)
        data[0] = 0xC9  # RET at entry
        for i in range(0, span, 32):
            f.write("DATA " +
                    data[i:i + 32].hex().upper() +
                    "\n")
        f.write("SYM bigspan 0 PUB\n")
        f.write("REL 1 A16 bigspan 0\n")
        f.write("REL %d A16 bigspan 0\n"
                % (span - 2))
        f.write("END\n")
    out = os.path.join(td, "BIGSPAN")
    subprocess.run(
        [sys.executable, "tools/tlink.py",
         "--reloc", "--out", out,
         "--base", "0x4000", obj],
        check=True, capture_output=True)
    got = os.path.getsize(out)
check("synthetic host -r size", got == synth_out,
      f"{got}B")

if fail:
    print("FAIL " + ", ".join(fail), file=sys.stderr)
    sys.exit(1)
print("ALL PASS")
