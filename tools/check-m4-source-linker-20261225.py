#!/usr/bin/env python3
"""Check the m4 source linker (docs/m4-source-linker.md).

Expands the migrated programs and asserts that only the
routines they use are emitted: no get_argv in the
arglib/veropt consumers, no pool auto-grow body in the
nm_find-only consumer, and every USE_ macro emits its
routine exactly once even when invoked twice.
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def expand(path):
    r = subprocess.run(
        [sys.executable, "tools/m4expand.py", path],
        cwd=ROOT, capture_output=True, text=True)
    assert r.returncode == 0, (path, r.stderr)
    return r.stdout


def main():
    for name in ("echo", "true", "false"):
        out = expand(f"src/{name}.z80")
        assert out.count("\nver_check:") == 1, name
        assert out.count("\nget_argc:") == 1, name
        assert out.count("\narg_nth:") == 1, name
        assert "\nget_argv:" not in out, name
    out = expand("src/jcontst.z80")
    assert out.count("\nnm_find:") == 1
    assert out.count("\nnm_call:") == 1
    for absent in ("nm_ensure:", "nm_alloc:", "nm_free:",
                   "nm_query:", "nm_resolve:", "nm_release:",
                   "nm_call_grow:", "pg_ensure:", "get_argv:"):
        assert f"\n{absent}" not in out, absent
    # Once-guard + dependency closure on a synthetic user.
    probe = os.path.join(ROOT, "build", "m4link-probe.z80")
    os.makedirs(os.path.dirname(probe), exist_ok=True)
    with open(probe, "w") as f:
        f.write("changequote(`[[', `]]')dnl\n"
                "include([[src/m4lib/nmlib.m4]])dnl\n"
                "USE_NM_ENSURE()dnl\nUSE_NM_ENSURE()dnl\n"
                "USE_NM_FIND()dnl\n")
    out = expand("build/m4link-probe.z80")
    assert out.count("\nnm_ensure:") == 1
    assert out.count("\nnm_call_grow:") == 1
    assert out.count("\nnm_call:") == 1
    assert "poolgrow.inc" in out  # grow pulls its body
    print("m4 source linker check PASS")


if __name__ == "__main__":
    main()
