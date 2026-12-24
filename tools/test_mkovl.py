#!/usr/bin/env python3
"""Tests for tools/mkovl (OVLS containers / OVLA
overlay-attached single files, spec 3.7.8).

Run: python3 tools/test_mkovl.py
"""
import os
import subprocess
import sys
import tempfile
import unittest

MKOVL = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                     "mkovl")


def run(*args):
    return subprocess.run([sys.executable, MKOVL, *args],
                          capture_output=True, text=True)


class MkovlTest(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.body = self.write("body.bin", bytes(range(56)))
        self.mod_a = self.write("moda.bin", b"A" * 300)
        self.mod_b = self.write("modb.bin", b"B" * 100)

    def write(self, name, data):
        path = os.path.join(self.dir, name)
        open(path, "wb").write(data)
        return path

    def path(self, name):
        return os.path.join(self.dir, name)

    def test_pack_list_extract_verify(self):
        out = self.path("ddovl.ovl")
        r = run("pack", out, f"MODA={self.mod_a}",
                f"MODB={self.mod_b}")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(open(out, "rb").read()[:4], b"OVLS")
        r = run("list", out)
        self.assertIn("2 modules x 512B", r.stdout)
        r = run("verify", out)
        self.assertIn("OVLS verify PASS", r.stdout)
        ext = self.path("ext.bin")
        r = run("extract", out, "MODB", ext)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(open(ext, "rb").read(), b"B" * 100)

    def test_attach_detach_roundtrip(self):
        out = self.path("ovldemo.ovla")
        r = run("attach", out, self.body, f"MODA={self.mod_a}",
                f"MODB={self.mod_b}")
        self.assertEqual(r.returncode, 0, r.stderr)
        data = open(out, "rb").read()
        self.assertEqual(data[:4], b"OVLA")
        # header 256 + body padded 256 + 2 x 512 modules
        self.assertEqual(len(data), 256 + 256 + 1024)
        # body descriptor: size/load/entry/kind
        self.assertEqual(int.from_bytes(data[32:34], "little"), 56)
        self.assertEqual(int.from_bytes(data[34:36], "little"),
                         0x4000)
        r = run("list", out)
        self.assertIn("OVLA v1", r.stdout)
        self.assertIn("BODY size 56 load 4000", r.stdout)
        r = run("verify", out)
        self.assertIn("OVLA verify PASS", r.stdout)
        # extract BODY and a module
        ext = self.path("body-out.bin")
        r = run("extract", out, "BODY", ext)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(open(ext, "rb").read(), bytes(range(56)))
        ext = self.path("moda-out.bin")
        r = run("extract", out, "0", ext)
        self.assertEqual(open(ext, "rb").read(), b"A" * 300)
        # detach: body + container, container verifies
        body_out = self.path("detach-body.bin")
        cont_out = self.path("detach.ovl")
        r = run("detach", out, body_out, cont_out)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(open(body_out, "rb").read(),
                         bytes(range(56)))
        self.assertEqual(open(cont_out, "rb").read()[:4], b"OVLS")
        r = run("verify", cont_out)
        self.assertIn("OVLS verify PASS", r.stdout)

    def test_attach_body_options(self):
        out = self.path("opt.ovla")
        r = run("attach", out, self.body, f"MODA={self.mod_a}",
                "--body-load", "0x8000", "--body-entry", "3")
        self.assertEqual(r.returncode, 0, r.stderr)
        r = run("list", out)
        self.assertIn("BODY size 56 load 8000 entry +3", r.stdout)

    def test_verify_rejects_corruption(self):
        out = self.path("bad.ovla")
        run("attach", out, self.body, f"MODA={self.mod_a}")
        data = bytearray(open(out, "rb").read())
        data[256] ^= 0xFF          # body byte
        open(out, "wb").write(data)
        r = run("verify", out)
        self.assertNotEqual(r.returncode, 0)

    def test_attach_variable_slots(self):
        # OVLA v2 variable slots (2026-12-24): modules
        # keep own block-padded slots; extract/detach
        # round-trip byte-identical, verify passes.
        out = self.path("var.ovla")
        r = run("attach", out, self.body,
                f"MODA={self.mod_a}", f"MODB={self.mod_b}",
                "--variable")
        self.assertEqual(r.returncode, 0, r.stderr)
        data = open(out, "rb").read()
        self.assertEqual(data[4], 2)        # version
        self.assertTrue(data[14] & 16)      # variable flag
        r = run("verify", out)
        self.assertIn("OVLA verify PASS", r.stdout)
        r = run("list", out)
        self.assertIn("MODB", r.stdout)
        ext = self.path("var-ext.bin")
        r = run("extract", out, "MODB", ext)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(open(ext, "rb").read(),
                         open(self.mod_b, "rb").read())
        body_out = self.path("var-body.bin")
        cont_out = self.path("var.ovl")
        r = run("detach", out, body_out, cont_out)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(open(body_out, "rb").read(),
                         bytes(range(56)))
        r = run("verify", cont_out)
        self.assertIn("OVLS verify PASS", r.stdout)

    def test_detach_rejects_ovls(self):
        out = self.path("plain.ovl")
        run("pack", out, f"MODA={self.mod_a}")
        r = run("detach", out, self.path("x.bin"))
        self.assertNotEqual(r.returncode, 0)
        r = run("extract", out, "BODY", self.path("x.bin"))
        self.assertNotEqual(r.returncode, 0)


if __name__ == "__main__":
    unittest.main()
