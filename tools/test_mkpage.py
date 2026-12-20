#!/usr/bin/env python3
"""Tests for tools/mkpage (PGB1 paged binaries).

Run: python3 tools/test_mkpage.py
"""
import os
import subprocess
import sys
import tempfile
import unittest

MKPAGE = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                      "mkpage")
HEADER = 256
PAGE = 2048


def run(*args):
    return subprocess.run([sys.executable, MKPAGE, *args],
                          capture_output=True, text=True)


def header_fields(data):
    return {
        "magic": data[0:4],
        "version": data[4],
        "page_shift": data[5],
        "window_shift": data[6],
        "flags": data[7],
        "npages": int.from_bytes(data[8:10], "little"),
        "entry_page": int.from_bytes(data[10:12], "little"),
        "entry_offset": int.from_bytes(data[12:14], "little"),
        "reserved": data[14:16],
        "name": data[16:32],
        "checksum": int.from_bytes(data[254:256], "little"),
    }


def fix_checksum(data):
    data = bytearray(data)
    data[254:256] = b"\0\0"
    data[254:256] = (sum(data[:HEADER]) & 0xFFFF).to_bytes(
        2, "little")
    return bytes(data)


class MkpageTest(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)

    def path(self, name):
        return os.path.join(self.dir.name, name)

    def read(self, path):
        with open(path, "rb") as f:
            return f.read()

    def write(self, name, body):
        p = self.path(name)
        with open(p, "wb") as f:
            f.write(body)
        return p

    def make_demo(self):
        out = self.path("demo.pgb")
        r = run("demo", out)
        self.assertEqual(r.returncode, 0, r.stderr)
        return out, self.read(out)

    def test_demo_header_and_verify(self):
        out, data = self.make_demo()
        self.assertEqual(len(data), HEADER + 40 * PAGE)
        h = header_fields(data)
        self.assertEqual(h["magic"], b"PGB1")
        self.assertEqual(
            (h["version"], h["page_shift"],
             h["window_shift"], h["flags"]), (1, 11, 13, 0))
        self.assertEqual(h["npages"], 40)
        self.assertEqual((h["entry_page"], h["entry_offset"]),
                         (0, 0))
        self.assertEqual(h["reserved"], b"\0\0")
        self.assertEqual(h["name"],
                         b"PAGEBIN-DEMO\0\0\0\0")
        self.assertEqual(data[32:254], b"\0" * (254 - 32))
        zeroed = bytearray(data[:HEADER])
        zeroed[254:256] = b"\0\0"
        self.assertEqual(h["checksum"], sum(zeroed) & 0xFFFF)
        r = run("verify", out)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("verify OK", r.stdout)

    def test_demo_page_code_and_execution(self):
        _, data = self.make_demo()
        pages = [data[HEADER + i * PAGE:
                      HEADER + (i + 1) * PAGE]
                 for i in range(40)]
        # page 1: ld a,'1' / call 0xE406 / ld hl,2 /
        # ld de,0 / call 0x4003 / ret
        self.assertEqual(
            pages[1][:15],
            bytes([0x3E, ord("1"), 0xCD, 0x06, 0xE4,
                   0x21, 2, 0, 0x11, 0, 0,
                   0xCD, 0x03, 0x40, 0xC9]))
        self.assertEqual(pages[1][15:], b"\0" * (PAGE - 15))
        # page 0 second entry at offset 16: ld a,'0' /
        # call 0xE406 / ret
        self.assertEqual(
            pages[0][16:22],
            bytes([0x3E, ord("0"), 0xCD, 0x06, 0xE4, 0xC9]))
        # page 39: '7', gate to page 0 offset 16, '!', ret
        self.assertEqual(
            pages[39][:20],
            bytes([0x3E, ord("7"), 0xCD, 0x06, 0xE4,
                   0x21, 0, 0, 0x11, 16, 0,
                   0xCD, 0x03, 0x40,
                   0x3E, ord("!"), 0xCD, 0x06, 0xE4, 0xC9]))
        self.assertEqual(self.simulate(pages),
                         "0123456789ABCDEF" * 2
                         + "01234567" + "0!")

    def simulate(self, pages):
        """Run the demo opcodes with a gate-call stack."""
        out = []
        stack = []
        page, pc = 0, 0
        a = hl = de = 0
        for _ in range(10000):
            op = pages[page][pc]
            if op == 0x00:            # nop
                pc += 1
            elif op == 0x3E:          # ld a,n
                a = pages[page][pc + 1]
                pc += 2
            elif op == 0x21:          # ld hl,nn
                hl = int.from_bytes(
                    pages[page][pc + 1:pc + 3], "little")
                pc += 3
            elif op == 0x11:          # ld de,nn
                de = int.from_bytes(
                    pages[page][pc + 1:pc + 3], "little")
                pc += 3
            elif op == 0xCD:          # call nn
                addr = int.from_bytes(
                    pages[page][pc + 1:pc + 3], "little")
                pc += 3
                if addr == 0xE406:    # CONOUT
                    out.append(chr(a))
                elif addr == 0x4003:  # gate
                    stack.append((page, pc))
                    page, pc = hl, de
                else:
                    self.fail(f"call to {addr:#06x}")
            elif op == 0xC9:          # ret
                if not stack:
                    return "".join(out)
                page, pc = stack.pop()
            else:
                self.fail(f"opcode {op:#04x} page {page} "
                          f"offset {pc}")
        self.fail("demo did not terminate")

    def test_list(self):
        out, _ = self.make_demo()
        r = run("list", out)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("npages=40", r.stdout)
        self.assertIn("entry=0:0", r.stdout)
        page_lines = [ln for ln in r.stdout.splitlines()
                      if ln.startswith("  page ")]
        self.assertEqual(len(page_lines), 40)
        self.assertIn("page 0: nonzero=", page_lines[0])
        self.assertIn("first=0x3E", page_lines[0])

    def test_pack(self):
        p0 = self.write("a.bin", b"\x3E\x41\xC9")
        p1 = self.write("b.bin", bytes(range(256)) * 8)
        out = self.path("prog.pgb")
        r = run("pack", out, "--name", "PROG",
                "--entry", "1:16", p0, p1)
        self.assertEqual(r.returncode, 0, r.stderr)
        data = self.read(out)
        self.assertEqual(len(data), HEADER + 2 * PAGE)
        h = header_fields(data)
        self.assertEqual(h["npages"], 2)
        self.assertEqual((h["entry_page"], h["entry_offset"]),
                         (1, 16))
        self.assertEqual(h["name"], b"PROG" + b"\0" * 12)
        self.assertEqual(data[HEADER:HEADER + 3],
                         b"\x3E\x41\xC9")
        self.assertEqual(data[HEADER + 3:HEADER + PAGE],
                         b"\0" * (PAGE - 3))
        self.assertEqual(data[HEADER + PAGE:],
                         bytes(range(256)) * 8)
        self.assertEqual(run("verify", out).returncode, 0)

    def test_pack_default_name_and_entry(self):
        p0 = self.write("a.bin", b"\xC9")
        out = self.path("hello.pgb")
        r = run("pack", out, p0)
        self.assertEqual(r.returncode, 0, r.stderr)
        h = header_fields(self.read(out))
        self.assertEqual(h["name"], b"HELLO" + b"\0" * 11)
        self.assertEqual((h["entry_page"], h["entry_offset"]),
                         (0, 0))

    def test_packbin_over_64k(self):
        body = bytes((i * 7) & 0xFF for i in range(70001))
        src = self.write("big.bin", body)
        out = self.path("big.pgb")
        r = run("packbin", out, src)
        self.assertEqual(r.returncode, 0, r.stderr)
        data = self.read(out)
        h = header_fields(data)
        self.assertEqual(h["npages"], 35)
        self.assertEqual(len(data), HEADER + 35 * PAGE)
        self.assertEqual(data[HEADER:HEADER + len(body)], body)
        self.assertEqual(data[HEADER + len(body):],
                         b"\0" * (35 * PAGE - len(body)))
        r = run("verify", out)
        self.assertEqual(r.returncode, 0, r.stdout)
        self.assertIn("verify OK", r.stdout)

    def test_verify_ng(self):
        _, data = self.make_demo()
        cases = {}
        bad = bytearray(data)
        bad[0:4] = b"XXXX"
        cases["magic"] = fix_checksum(bad)
        bad = bytearray(data)
        bad[4] = 2
        cases["version"] = fix_checksum(bad)
        bad = bytearray(data)
        bad[5] = 10
        cases["page_shift"] = fix_checksum(bad)
        bad = bytearray(data)
        bad[10:12] = (40).to_bytes(2, "little")
        cases["entry_page"] = fix_checksum(bad)
        bad = bytearray(data)
        bad[12:14] = (2048).to_bytes(2, "little")
        cases["entry_offset"] = fix_checksum(bad)
        bad = bytearray(data)
        bad[16] ^= 1                     # checksum breaks
        cases["checksum"] = bytes(bad)
        cases["truncated"] = data[:-1]
        cases["appended"] = data + b"\0"
        cases["short"] = data[:100]
        for name, body in cases.items():
            with self.subTest(case=name):
                p = self.write(name + ".pgb", body)
                r = run("verify", p)
                self.assertEqual(r.returncode, 1, r.stdout)
                self.assertIn("NG", r.stdout)

    def test_usage_errors(self):
        big_page = self.write("big.bin", b"\0" * (PAGE + 1))
        small = self.write("small.bin", b"\xC9")
        out = self.path("x.pgb")
        cases = [
            (),
            ("bogus",),
            ("pack", out),
            ("pack", out, big_page),
            ("pack", out, "--entry", "1:0", small),
            ("pack", out, "--entry", "0:2048", small),
            ("pack", out, "--entry", "zero", small),
            ("pack", out, "--name", "X" * 17, small),
            ("pack", out, "--bogus", "1", small),
            ("packbin", out),
            ("packbin", out, self.path("missing.bin")),
            ("list",),
            ("verify", self.path("missing.pgb")),
            ("demo",),
            ("demo", out, out),
        ]
        for args in cases:
            with self.subTest(args=args):
                r = run(*args)
                self.assertEqual(r.returncode, 2,
                                 r.stdout + r.stderr)
                self.assertTrue(r.stderr)


if __name__ == "__main__":
    unittest.main(verbosity=2)
