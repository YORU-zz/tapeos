#!/usr/bin/env python3
"""B25: formerly-undefined spec points are now defined.

Checks that docs/interface-spec.md carries the normative
statements (stack bound, AF/flag preservation, work-area
diagnostic ABI, PC-8801 FD error semantics, tape timing
tolerance, printer tag reservation) and that the code
facts they rest on still hold (RST 08H dispatcher reaches
seat 36, CURGET templates where present, MZ tape write
carry clear where present).
"""
import pathlib
import sys

root = pathlib.Path(__file__).resolve().parent.parent
spec = (root / "docs/interface-spec.md").read_text()
fails = []

required = [
    "64 バイト以内",            # IOCS stack bound
    "16 バイト\n以内",          # hook stack bound
    "AF 完全保存は席 4 CRLF",   # AF preservation
    "HEXOUT／HEX16 の\n    A も保存されない",
    "診断 ABI",                  # work area
    "常に\nキャリクリア",       # PC-8801 FD
    "±20% 以内",                # tape tolerance
    "MZ-80K の 4800 読込は未達",
    "FS1T 4800 は",
    "第 2 判別子",               # printer tag reservation
    "37 エントリに拡張した",
]
for needle in required:
    if needle not in spec:
        fails.append(f"spec missing: {needle!r}")

for stale in ["全エントリのスタック消費量**には数値規定が無い",
              "HEXOUT の A の戻り状態も未規定",
              "許容範囲（公差）の数値はクラシック／4800 とも定めが無い"]:
    if stale in spec:
        fails.append(f"spec still undefined: {stale!r}")

svc = (root / "src/shellsvc.inc").read_text()
if svc.count("cp      025h") < 2:
    fails.append("RST 08H dispatcher does not reach seat 36")

for name in ("template_mz80b.inc", "template_mz80k.inc",
             "template_pc88.inc"):
    p = root / "src" / name
    if p.exists() and "jp      i_curget" not in p.read_text():
        fails.append(f"{name}: CURGET seat missing")

tape_mz = root / "src/tape_mz.inc"
if tape_mz.exists() and tape_mz.read_text().count(
        "success: carry clear (B25)") < 2:
    fails.append("tape_mz.inc: TWINF/TWDAT carry not cleared")

if fails:
    for f in fails:
        print("FAIL", f)
    sys.exit(1)
print("PASS b25 spec-defined checks")
