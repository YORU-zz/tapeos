#!/usr/bin/env python3
"""Parse a .cmt recorded by MKTAPE and check the program set.

usage: checkmktape.py recorded.cmt reference-nucleus.bin

The tape must carry TAPEOS / SHELL / EPOOL / GTLEDIT /
MKTAPE in order, TAPEOS at load/exec 0x1C00 with bytes
identical to the reference nucleus, SHELL at 0x4000.
Bitstream layout is spec section 4.2 (see mkcmt.py).
"""
import struct
import sys


def main():
    raw = open(sys.argv[1], "rb").read()
    bits = []
    for b in raw:
        bits += [(b >> (7 - i)) & 1 for i in range(8)]
    pos = [0]

    def read_byte():
        assert bits[pos[0]] == 1, ("start bit", pos[0])
        pos[0] += 1
        v = 0
        for _ in range(8):
            v = (v << 1) | bits[pos[0]]
            pos[0] += 1
        return v

    def leader(zeros, ones):
        n = 0
        while pos[0] < len(bits) and bits[pos[0]] == 1:
            pos[0] += 1
            n += 1
        assert n >= 255, ("leader ones", n)
        z = 0
        while bits[pos[0]] == 0:
            pos[0] += 1
            z += 1
        assert z == zeros, ("leader zeros", z, zeros)
        # exactly `ones` leader 1s; the next bit is the
        # first byte's start bit (also 1, so the run is
        # longer than the leader - count, do not scan)
        pos[0] += ones

    progs = []
    while pos[0] < len(bits) - 8:
        try:
            leader(40, 41)
        except (AssertionError, IndexError):
            break
        info = bytes(read_byte() for _ in range(34))
        name = info[1:14].decode().strip()
        size, load, exe = struct.unpack_from("<HHH", info, 0x12)
        leader(20, 21)
        body = bytes(read_byte() for _ in range(size))
        progs.append((name, size, load, exe, body))

    names = [p[0] for p in progs]
    assert names == ["TAPEOS", "SHELL", "EPOOL", "GTLEDIT",
                     "MKTAPE"], names
    assert progs[0][2] == 0x1C00 and progs[0][3] == 0x1C00
    ref = open(sys.argv[2], "rb").read()
    assert progs[0][4] == ref, "nucleus differs from host tape body"
    assert progs[1][2] == 0x4000
    print("MKTAPE tape layout: PASS",
          [(p[0], p[1]) for p in progs])


if __name__ == "__main__":
    main()
