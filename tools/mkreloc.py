#!/usr/bin/env python3
"""Generate a TOSR (spec section 5) relocatable image of a
TapeOS monitor/shell binary by the multi-ORG diff method
(roadmap 50).

The shell sources are assembled three times: at the standard
LOADADDR (the caller's canonical build, passed in as <std.bin>)
and at LOADADDR + 0x100 / + 0x200 (page deltas +1 / +2, in a
scratch copy of src/ whose machine inc has its LOADADDR equ
rewritten).  A byte that changes by exactly the page delta in
both variant builds, sits at the high byte of a 16-bit word
whose low byte does not change, and whose standard-build value
points inside the body, is a relocation mark.  Three builds
make coincidental matches (values that merely happen to differ
by the delta) practically impossible, and the generator
refuses to emit an image when any differing byte cannot be
classified this way -- a source change that introduces a
construct the page-delta scheme cannot relocate (e.g. a label
used as two separate page/count bytes) fails loudly here
instead of producing a silently wrong table.

Correctness is proven, not assumed: before writing the image
the generator applies the bitmap to the standard binary with
delta +1 and +2 and requires byte-identity with the two
independently assembled variant binaries.

Output layout is TOSR v1 (interface-spec.md section 5):
body, relocation bitmap (MSB-first, one bit per body byte,
bits only at high-byte offsets of marked words), 16-byte
trailer ("TR", version 1, flags 0x04 = entry offset valid,
no self-relocation stub -- the boot stub is the loader),
origin page, entry offset 0, body/bitmap sizes, checksum.

usage (run from the tapeos/ directory):
    mkreloc.py <entry.z80> <machine.inc> <std.bin> <out.tosr>

    entry.z80    assembler entry in src/ (e.g. tapeos.z80)
    machine.inc  machine inc in src/ carrying the LOADADDR equ
                 (e.g. machine_x1.inc)
    std.bin      the canonical standard-base build of the entry
    out.tosr     the TOSR image to write

PASMO env var overrides the assembler path.
"""
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

PASMO = os.environ.get("PASMO", os.path.expanduser(
    "~/workspace/tools/bin/pasmo"))


def parse_number(text):
    """Parse a pasmo-style number: 0c100h / 2000h / 4096 / 0x2000."""
    text = text.strip()
    if text.startswith("$"):
        return int(text[1:], 16)
    if text.lower().startswith("0x"):
        return int(text, 16)
    if text[-1:] in ("h", "H"):
        return int(text[:-1], 16)
    if text[-1:] in ("b", "B") and all(c in "01" for c in text[:-1]):
        return int(text[:-1], 2)
    return int(text, 10)


def find_loadaddr(machine_inc_path):
    """Return (base, line_regex) for the LOADADDR equ line."""
    pat = re.compile(r"^(\s*LOADADDR\s+equ\s+)(\S+)(.*)$")
    with open(machine_inc_path) as f:
        for line in f:
            m = pat.match(line.rstrip("\n"))
            if m:
                return parse_number(m.group(2)), pat
    raise SystemExit(f"LOADADDR equ not found in {machine_inc_path}")


def assemble(cwd, entry, out_bin):
    r = subprocess.run([PASMO, os.path.join("src", entry), out_bin],
                       cwd=cwd, capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f"pasmo failed for {entry} in {cwd}:\n"
                         f"{r.stdout}{r.stderr}")


def build_variant(tapeos_dir, entry, machine_inc, new_base, work):
    """Copy src/ into work/, rewrite LOADADDR, assemble."""
    src_copy = os.path.join(work, "src")
    shutil.copytree(os.path.join(tapeos_dir, "src"), src_copy)
    inc_path = os.path.join(src_copy, machine_inc)
    base, pat = find_loadaddr(inc_path)
    lines = []
    done = False
    with open(inc_path) as f:
        for line in f:
            m = pat.match(line.rstrip("\n"))
            if m and not done:
                line = f"{m.group(1)}0{new_base:04x}h{m.group(3)}\n"
                done = True
            lines.append(line)
    if not done:
        raise SystemExit(f"LOADADDR rewrite failed in {inc_path}")
    with open(inc_path, "w") as f:
        f.writelines(lines)
    out_bin = os.path.join(work, "variant.bin")
    assemble(work, entry, out_bin)
    with open(out_bin, "rb") as f:
        return f.read()


def main():
    if len(sys.argv) != 5:
        raise SystemExit(__doc__)
    entry, machine_inc, std_path, out_path = sys.argv[1:5]
    tapeos_dir = os.getcwd()
    if not os.path.isdir(os.path.join(tapeos_dir, "src")):
        raise SystemExit("run from the tapeos/ directory")

    with open(std_path, "rb") as f:
        std = f.read()
    size = len(std)
    base, _ = find_loadaddr(os.path.join(tapeos_dir, "src", machine_inc))
    if base % 256 != 0:
        raise SystemExit(f"LOADADDR 0x{base:04x} is not page aligned; "
                         "TOSR cannot express it")

    variants = {}
    for delta in (1, 2):
        with tempfile.TemporaryDirectory(prefix="mkreloc-") as work:
            variants[delta] = build_variant(
                tapeos_dir, entry, machine_inc, base + delta * 256, work)
        if len(variants[delta]) != size:
            raise SystemExit(
                f"variant build (delta +{delta}) has size "
                f"{len(variants[delta])}, standard has {size}; "
                "size must not depend on ORG")

    # --- classify the differences ---
    marks = set()
    anomalies = []
    diff_offsets = [o for o in range(size)
                    if std[o] != variants[1][o] or std[o] != variants[2][o]]
    for o in diff_offsets:
        ok = False
        if o >= 1:
            word = std[o - 1] | (std[o] << 8)
            if (std[o - 1] == variants[1][o - 1] == variants[2][o - 1]
                    and (variants[1][o] - std[o]) & 0xFF == 1
                    and (variants[2][o] - std[o]) & 0xFF == 2
                    and base <= word < base + size):
                marks.add(o)
                ok = True
        if not ok:
            anomalies.append(o)
    if anomalies:
        detail = ", ".join(
            f"0x{o:04x} (std {std[o]:02x} / +1 {variants[1][o]:02x} / "
            f"+2 {variants[2][o]:02x})" for o in anomalies[:16])
        raise SystemExit(
            f"FAIL: {len(anomalies)} differing byte(s) are not "
            f"page-delta word high bytes; refusing to emit a table "
            f"that might be wrong: {detail}")

    # --- prove it: simulated relocation must equal the variants ---
    for delta in (1, 2):
        sim = bytearray(std)
        for o in marks:
            sim[o] = (sim[o] + delta) & 0xFF
        if bytes(sim) != variants[delta]:
            raise SystemExit(f"internal error: simulated relocation "
                             f"(delta +{delta}) != variant build")

    # --- emit the TOSR image ---
    bitmap = bytearray((size + 7) // 8)
    for o in marks:
        bitmap[o // 8] |= 0x80 >> (o % 8)
    trailer = bytearray(16)
    trailer[0:2] = b"TR"
    trailer[2] = 1                    # format version
    trailer[3] = 0x04                 # flags: entry offset valid
    trailer[4] = (base >> 8) & 0xFF   # origin page
    struct.pack_into("<H", trailer, 5, 0)          # entry offset
    trailer[7] = 0                                 # heap blocks
    struct.pack_into("<H", trailer, 8, size)       # body size
    struct.pack_into("<H", trailer, 10, len(bitmap))
    struct.pack_into("<H", trailer, 12, 0)         # external refs
    image = bytes(std) + bytes(bitmap) + bytes(trailer)
    cksum = sum(image[:-2]) & 0xFFFF
    image = image[:-2] + struct.pack("<H", cksum)
    with open(out_path, "wb") as f:
        f.write(image)
    print(f"{out_path}: body {size} B @ origin 0x{base:04x}, "
          f"{len(marks)} relocation marks, bitmap {len(bitmap)} B, "
          f"total {len(image)} B (relocation proven against "
          f"+1/+2 page variant builds)")


if __name__ == "__main__":
    main()
