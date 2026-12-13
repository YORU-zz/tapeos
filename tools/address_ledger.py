#!/usr/bin/env python3
"""Address ledger: the build's explicit seat declarations.

Seat addresses that are contract (not link results) live in
address-ledger.json next to this script.  The build takes
the addresses from the ledger and this tool verifies the
assembled symbols in the pasmo listings still match them;
a mismatch fails the build instead of silently following
the listing (the old behaviour: regex-extracting seats such
as RHIOBUF / cursor_hook from the shell listing and seating
dependent programs wherever the shell happened to put them).

Moving a seat means editing the ledger in the same change;
that is a class-B-or-above interface change (interface-spec
section 2.10).

Usage:
  address_ledger.py check [listing ...]
      Verify every ledger seat that has both an address and
      a listing.  With no arguments, each seat's declared
      listing path is used (relative to the tree root, i.e.
      the parent of tools/).  With arguments, only seats
      whose listing basename matches a given file are
      checked, against that file.
  address_ledger.py get <seat-name>
      Print the seat address as a pasmo hex literal
      (e.g. 0e180h) for --equ substitution in build.sh.
  address_ledger.py emit-rhio <listing> <outdir>
      Verify RHIOBUF / cursor_hook in <listing> against
      the ledger, then write bufaddr.inc / fmtorg.inc /
      fmtorg.txt into <outdir> from the ledger values.
  address_ledger.py check-size <listing> <start> <end> <cap-seat>
      Verify (end - start) from <listing> is within the
      size cap declared for <cap-seat>.
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
LEDGER = os.path.join(HERE, "address-ledger.json")
ROOT = os.path.dirname(HERE)

SYM_RE = re.compile(r"^(\S+)\s+EQU 0([0-9A-Fa-f]+)H")


def load():
    with open(LEDGER) as f:
        return json.load(f)["seats"]


def symbols(path):
    syms = {}
    with open(path, errors="replace") as f:
        for line in f:
            m = SYM_RE.match(line)
            if m:
                syms[m.group(1)] = int(m.group(2), 16)
    return syms


def seat(seats, name):
    for s in seats:
        if s["name"] == name:
            return s
    sys.exit(f"address_ledger: no seat named {name}")


def verify(seats, listing_paths):
    """listing_paths: {basename: path}. Returns failure count."""
    fails = 0
    checked = 0
    for s in seats:
        if not s.get("address") or not s.get("listing"):
            continue
        names = [s["listing"]] + s.get("listing_aliases", [])
        base = next((os.path.basename(n) for n in names
                     if os.path.basename(n) in listing_paths),
                    None)
        if base is None:
            continue
        path = listing_paths[base]
        want = int(s["address"], 16)
        got = symbols(path).get(s["symbol"])
        checked += 1
        if got is None:
            print(f"address-ledger: {s['name']}: symbol "
                  f"{s['symbol']} not found in {path} FAIL")
            fails += 1
        elif got != want:
            print(f"address-ledger: {s['name']}: {s['symbol']} "
                  f"is 0x{got:04X}, ledger declares "
                  f"0x{want:04X} FAIL")
            print("  A seat moved. If the move is intended, "
                  "update tools/address-ledger.json in the "
                  "same change (class B, interface-spec 2.10); "
                  "do not let the build follow silently.")
            fails += 1
        else:
            print(f"address-ledger: {s['name']} "
                  f"{s['symbol']}=0x{want:04X} PASS")
    if checked == 0:
        print("address-ledger: nothing checked FAIL")
        return 1
    return fails


def main():
    seats = load()
    cmd = sys.argv[1] if len(sys.argv) > 1 else "check"
    if cmd == "check":
        args = sys.argv[2:]
        if args:
            paths = {os.path.basename(a): a for a in args}
        else:
            paths = {}
            for s in seats:
                if s.get("listing"):
                    paths[os.path.basename(s["listing"])] = \
                        os.path.join(ROOT, s["listing"])
            # Only check listings that exist in this tree
            # (e.g. the PC-8801 front listing lives in the
            # pc88-stage3 suite, not in every tree).
            paths = {k: v for k, v in paths.items()
                     if os.path.exists(v)}
        sys.exit(1 if verify(seats, paths) else 0)
    elif cmd == "get":
        s = seat(seats, sys.argv[2])
        if not s.get("address"):
            sys.exit(f"address_ledger: seat {s['name']} has "
                     "no fixed address")
        print("0%04xh" % int(s["address"], 16))
    elif cmd == "emit-rhio":
        listing, outdir = sys.argv[2], sys.argv[3]
        paths = {os.path.basename(listing): listing}
        # The shell listing carries both RHIO seats; check
        # exactly those two against the ledger first.
        rhio = [s for s in seats
                if s["name"] in ("rhiobuf", "cursor-hook")]
        if verify(rhio, {os.path.basename(
                rhio[0]["listing"]): listing}):
            sys.exit(1)
        buf = int(seat(seats, "rhiobuf")["address"], 16)
        hook = int(seat(seats, "cursor-hook")["address"], 16)
        with open(os.path.join(outdir, "bufaddr.inc"), "w") as f:
            f.write("; generated by tools/address_ledger.py "
                    "from tools/address-ledger.json - the 128 "
                    "bytes after\n; the shell service table, "
                    "RHIO's frame buffer\n")
            f.write("BUF             equ     0%04xh\n" % buf)
        with open(os.path.join(outdir, "fmtorg.inc"), "w") as f:
            f.write("; generated by tools/address_ledger.py "
                    "from tools/address-ledger.json - RHFMT "
                    "lives in the\n; shell's cursor seat\n")
            f.write("FMTORG          equ     0%04xh\n" % (hook + 1))
            f.write("BUF             equ     0%04xh\n" % buf)
        with open(os.path.join(outdir, "fmtorg.txt"), "w") as f:
            f.write("0x%04X\n" % (hook + 1))
        print(f"address-ledger: RHIO seats BUF=0x{buf:04X} "
              f"FMTORG=0x{hook + 1:04X} emitted")
    elif cmd == "check-size":
        listing, start, end, cap_seat = sys.argv[2:6]
        cap = seat(seats, cap_seat)["size"]
        syms = symbols(listing)
        if start not in syms or end not in syms:
            sys.exit(f"address_ledger: {start}/{end} not in "
                     f"{listing}")
        n = syms[end] - syms[start]
        print(f"address-ledger: {cap_seat} stub {n} bytes "
              f"(cap {cap})")
        sys.exit(0 if 0 < n <= cap else 1)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
