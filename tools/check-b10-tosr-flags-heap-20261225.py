#!/usr/bin/env python3
"""Shelf B10 regression check: TOSR flag allocation
(spec 5.4), relocated bit, heap consumer contract.

Host-side only (xmil proof is separate): trailer
shape of the built samples, loader patch simulation
(bit4 + origin + stub +62 immediate + checksum, then
re-relocation from the current page), flag refusal
matrix, heap placement arithmetic, tlink.py --heap,
lstape TOSR identification, seat caps.
"""
import importlib.util
import os
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
fails = []


def check(name, cond):
    print(("PASS " if cond else "FAIL ") + name)
    if not cond:
        fails.append(name)


def trailer(data):
    t = data[-16:]
    assert t[0:2] == b"TR" and t[2] == 1
    body, bitmap, ext = struct.unpack_from("<HHH", t, 8)
    assert body + bitmap + ext + 16 == len(data)
    assert struct.unpack_from("<H", t, 14)[0] == \
        (sum(data[:-2]) & 0xFFFF)
    return t, body, bitmap


def loader_patch(data, load_page):
    """Simulate PATHRUN/DDMAP: apply bitmap for
    delta = load_page - origin, mark relocated."""
    img = bytearray(data)
    t, body, bitmap = trailer(bytes(img))
    flags, origin = t[3], t[4]
    assert not flags & 0x81, "bit7/bit0 must be refused"
    assert flags & 0x0A != 0x0A, "wrap+stub must be refused"
    delta = (load_page - origin) & 0xFF
    if flags & 0x08:
        assert delta == 0, "wrap runs at origin only"
        return bytes(img)
    for o in range(body):
        if img[body + o // 8] & (0x80 >> (o % 8)):
            img[o] = (img[o] + delta) & 0xFF
    trl = len(img) - 16
    img[trl + 3] |= 0x10                    # bit4 relocated
    img[trl + 4] = load_page                # origin = current
    if flags & 0x02:                        # stub +62 immediate
        img[62] = load_page
    csum = sum(img[:-2]) & 0xFFFF
    struct.pack_into("<H", img, trl + 14, csum)
    return bytes(img)


# --- built samples ---
heap = open(os.path.join(ROOT, "build/heapdemo.tosr"), "rb").read()
t, body, bitmap = trailer(heap)
check("HEAPDEMO flags 0x64 (entry+pure+heap)", t[3] == 0x64)
check("HEAPDEMO origin 0x0700 heap 4",
      t[4] == 0x07 and t[7] == 4)
dd = open(os.path.join(ROOT, "build/ddhello.tosr"), "rb").read()
t, _, _ = trailer(dd)
check("DDHELLO flags 0x04 heap 0", t[3] == 0x04 and t[7] == 0)

# --- relocated bit: patch, then re-relocate ---
once = loader_patch(heap, 0x60)
t, _, _ = trailer(once)
check("patched: bit4 set, origin=current page",
      t[3] & 0x10 and t[4] == 0x60)
twice = loader_patch(once, 0x50)
direct = loader_patch(heap, 0x50)
check("re-relocation from current page == direct patch",
      twice == direct)

# stub form: synthetic stub+body image, +62 immediate
stub = bytearray(109)
stub[62] = 0x40
body_b = bytes(stub) + b"\x21\x00\x40\xc9" + bytes(200)
bitmap_b = bytearray((len(body_b) + 7) // 8)
bitmap_b[111 // 8] |= 0x80 >> (111 % 8)     # word high byte
trl = bytearray(16)
trl[0:2] = b"TR"; trl[2] = 1; trl[3] = 0x46; trl[4] = 0x40
struct.pack_into("<H", trl, 5, 109)
trl[7] = 2
struct.pack_into("<HHH", trl, 8, len(body_b), len(bitmap_b), 0)
img = body_b + bytes(bitmap_b) + bytes(trl)
img = img[:-2] + struct.pack("<H", sum(img[:-2]) & 0xFFFF)
patched = loader_patch(img, 0x60)
check("stub image: +62 immediate follows load page",
      patched[62] == 0x60 and patched[111] == 0x60)
check("stub image re-relocation == direct",
      loader_patch(patched, 0x50) == loader_patch(img, 0x50))

# --- refusal matrix ---
for flags, why in ((0x84, "bit7"), (0x05, "bit0"),
                   (0x0E, "wrap+stub")):
    bad = bytearray(heap)
    bad[-13] = flags
    struct.pack_into("<H", bad, len(bad) - 2,
                     sum(bad[:-2]) & 0xFFFF)
    try:
        loader_patch(bytes(bad), 0x60)
        check("refuse " + why, False)
    except AssertionError:
        check("refuse " + why, True)

# --- heap placement arithmetic (PATHRUN rules) ---
def heap_ok(home, size, blocks):
    base = (home + size + 0xFF) & ~0xFF
    end = base + blocks * 256
    if end > 0x10000 or end > 0xE000:
        return False
    if base < 0xB960 and end > 0x9000:
        return False
    return True

check("heap at 0x4000 image fits", heap_ok(0x4000, 0x1234, 4))
check("heap into seat refused", not heap_ok(0x8C00, 0x300, 4))
check("heap past save area fits", heap_ok(0xC000, 0x800, 4))
check("heap into work area refused",
      not heap_ok(0xD800, 0x400, 8))

# --- tlink.py --heap ---
with tempfile.TemporaryDirectory() as td:
    obj = os.path.join(td, "m.obj")
    out = os.path.join(td, "m.tosr")
    open(obj, "w").write(
        "TOSOBJ 1\nMODULE M\nBASE REL\nSIZE 4\n"
        "DATA c9004000\nEND\n")
    r = subprocess.run(
        [sys.executable, os.path.join(ROOT, "tools/tlink.py"),
         "--out", out, "--reloc", "--heap", "3",
         "--base", "0x4000", obj],
        capture_output=True, text=True)
    check("tlink.py --heap runs", r.returncode == 0)
    if r.returncode == 0:
        t, _, _ = trailer(open(out, "rb").read())
        check("tlink.py trailer flags 0x44 heap 3",
              t[3] == 0x44 and t[7] == 3)
    r = subprocess.run(
        [sys.executable, os.path.join(ROOT, "tools/tlink.py"),
         "--out", out, "--heap", "3", "--base", "0x4000", obj],
        capture_output=True, text=True)
    check("tlink.py --heap without --reloc refused",
          r.returncode != 0)

# --- lstape TOSR identification ---
spec = importlib.util.spec_from_loader("lstape", loader=None)
src = open(os.path.join(ROOT, "tools/lstape")).read()
ns = {}
exec(compile(src.split("def main")[0], "lstape", "exec"), ns)
info = ns["tos_r_info"](heap)
check("lstape identifies HEAPDEMO trailer",
      bool(info) and "flags=64" in info and "heap=4" in info)
mut = bytearray(once)
mut[10] ^= 1                      # body mutated by running
try:
    trailer(bytes(mut))
    check("mutated bit4 copy checksum broken", False)
except AssertionError:
    check("mutated bit4 copy checksum broken", True)
check("lstape flat data not TOSR",
      ns["tos_r_info"](bytes(300)) is None)

# --- seat caps ---
for name, cap in (("build/pathrun.bin", 34 + 4096),
                  ("build/ddmap.bin", 14336),
                  ("build/edas.bin", 9216),
                  ("build/newasm.bin", 11263),
                  ("build/tlink.bin", 10240)):
    n = os.path.getsize(os.path.join(ROOT, name))
    check("%s %d <= %d" % (name, n, cap), n <= cap)

print("ALL PASS" if not fails else "FAILURES: %s" % fails)
sys.exit(1 if fails else 0)
