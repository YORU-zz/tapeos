#!/usr/bin/env python3
# kcgen.py -- KernelConfig configurator (build-stage only).
#
# KernelConfig is the build-stage configuration selection for
# TapeOS: which shell is packaged with the kernel, tape speed,
# persona preset, and resident-module selection are fixed when
# the image is built.  It is NOT a runtime setting read at boot
# (interface-spec 11.0).  A persona (CP/M / S-OS compressed
# build) is a KernelConfig preset, not a separate image line.
#
# Usage:
#   kcgen.py [--config config/default.kcfg]
#            [--outdir build] [--check] [--show]
#
# Reads a .kcfg file (KEY = VALUE, '#' comments), validates it
# against the registry below, and generates into --outdir:
#   kcfg.sh    shell fragment sourced by build.sh
#   kcfg.inc   pasmo equates (KCFG_*)
#   kcfg.json  machine-readable manifest of the selection
# Generated files are write-if-changed, so re-running with an
# unchanged config leaves timestamps (and rebuilds) alone.
#
# Wired selections (build.sh consumes kcfg.sh):
#   FRONT      tmsh | yahbi   source of the packaged .SHELL front
#   RAMDISK    lifted | novel64
#              EMM-backed RAMDISK size default: lifted removes
#              the novel's 64 KB (256-block) cap (exhibit sets
#              B/C, the protagonist configuration); novel64
#              keeps it (exhibit set A, stock X1).  GRAM/MM
#              backing stays at its physical cap either way.
#   PROFILER   none | kprof   kprof assembles the nucleus
#              with KPROF defined (kernel profiler variant,
#              docs/kprof.md; debug stub dropped).
#   TAPE_BAUD  1200 | 4800    4800 assembles the same
#              nucleus source with TAPE4800 defined; the
#              4800 tape routines are size-balanced against
#              the classic ones, so the nucleus size and
#              contract seats are identical in both builds
#              (src/tape_x1.inc).  The IPL CMT boot stays
#              classic-speed either way.
#   PERSONA    none | cpm | sos   (inventory B18: build.sh
#              branches to tools/mkpersona.py, which builds
#              one compressed shell-less disk -- nucleus +
#              the CPMWRAP/SOSWRAP wrapper itself as the
#              .SHELL front + default guest + the selected
#              MODULES -- and exits; the standard disk set
#              is not rebuilt)
#   MODULES    resident-module selection, registry-checked,
#              recorded in the manifest, and wired into the
#              persona disk packing (selected present /
#              unselected absent, verified on the finished
#              disk by mkpersona.py).  Standard disks keep
#              their curated packing so the default preset
#              stays byte-identical.  "stdio" is a link-in
#              library with no installer file; selecting it
#              in a persona build is refused explicitly.

import json
import os
import sys

# Resident modules a configuration may select.  Names match the
# TOSD file / installer names used on the disks.
MODULE_REGISTRY = {
    "gtledit", "epool", "hooksv", "jcon", "ime", "stdio",
    "rmm", "blink", "keymon", "mmldrv", "hddrv", "gramsv",
    "gwdrv", "fsmven",
}

CHOICES = {
    "MACHINE": {"x1"},
    "SHELL": {"tmsh", "none"},
    "FRONT": {"tmsh", "yahbi", "none"},
    "TAPE_BAUD": {"1200", "4800"},
    "PERSONA": {"none", "cpm", "sos"},
    "RAMDISK": {"lifted", "novel64"},
    "PROFILER": {"none", "kprof"},
}

DEFAULTS = {
    "NAME": "default",
    "MACHINE": "x1",
    "SHELL": "tmsh",
    "FRONT": "tmsh",
    "TAPE_BAUD": "1200",
    "PERSONA": "none",
    "RAMDISK": "lifted",
    "MODULES": "",
    "PROFILER": "none",
}

FRONT_SRC = {
    "tmsh": "src/front_x1.z80",
    "yahbi": "src/front_yahbi.z80",
    "none": "",
}

# The nucleus source is the same at both tape speeds;
# TAPE_BAUD=4800 only adds the TAPE4800 define (build.sh
# passes it as a pasmo --equ).  src/tapeos_4800.z80 is
# the legacy single-image monitor variant, built by
# build.sh as tapeos-4800.bin regardless of preset; it
# is not the KernelConfig nucleus.
NUCLEUS_SRC = "src/tapeos.z80"


def fail(msg):
    sys.stderr.write("kcgen: %s\n" % msg)
    return 1


def load_config(path):
    cfg = dict(DEFAULTS)
    seen = set()
    with open(path, encoding="utf-8") as f:
        for lineno, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            name, eq, val = line.partition("=")
            name, val = name.strip(), val.strip()
            if not eq or name not in DEFAULTS:
                raise ValueError("%s:%d: unknown key %r"
                                 % (path, lineno, name))
            if name in seen:
                raise ValueError("%s:%d: duplicate key %s"
                                 % (path, lineno, name))
            seen.add(name)
            cfg[name] = val
    return cfg


def validate(cfg):
    for key, allowed in CHOICES.items():
        if cfg[key] not in allowed:
            raise ValueError("%s=%s not in %s"
                             % (key, cfg[key], sorted(allowed)))
    modules = cfg["MODULES"].split()
    unknown = [m for m in modules if m not in MODULE_REGISTRY]
    if unknown:
        raise ValueError("unknown MODULES: %s (registry: %s)"
                         % (" ".join(unknown),
                            " ".join(sorted(MODULE_REGISTRY))))
    if len(set(modules)) != len(modules):
        raise ValueError("duplicate MODULES entry")
    if cfg["PERSONA"] != "none" and cfg["SHELL"] != "none":
        raise ValueError("persona presets package no shell "
                         "(SHELL must be none)")
    if cfg["SHELL"] == "tmsh" and cfg["FRONT"] == "none":
        raise ValueError("SHELL=tmsh requires a FRONT")
    return modules


def write_if_changed(path, text):
    try:
        with open(path, encoding="utf-8") as f:
            if f.read() == text:
                return False
    except OSError:
        pass
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    return True


def generate(cfg, modules, config_path):
    header = "# generated by kcgen.py from %s -- do not edit\n" \
        % os.path.basename(config_path)
    sh = header + "".join(
        "%s='%s'\n" % (k, v) for k, v in [
            ("KCFG_NAME", cfg["NAME"]),
            ("KCFG_MACHINE", cfg["MACHINE"]),
            ("KCFG_SHELL", cfg["SHELL"]),
            ("KCFG_FRONT", cfg["FRONT"]),
            ("KCFG_FRONT_SRC", FRONT_SRC[cfg["FRONT"]]),
            ("KCFG_TAPE_BAUD", cfg["TAPE_BAUD"]),
            ("KCFG_NUCLEUS_SRC", NUCLEUS_SRC),
            ("KCFG_TAPE4800",
             "1" if cfg["TAPE_BAUD"] == "4800" else "0"),
            ("KCFG_PERSONA", cfg["PERSONA"]),
            ("KCFG_RAMDISK", cfg["RAMDISK"]),
            ("KCFG_RAMDISK_NOVEL64",
             "1" if cfg["RAMDISK"] == "novel64" else "0"),
            ("KCFG_MODULES", " ".join(modules)),
            ("KCFG_PROFILER", cfg["PROFILER"]),
        ])
    inc = header.replace("#", ";") + "".join(
        "KCFG_%s equ %s\n" % (k, v) for k, v in [
            ("TAPE4800", "1" if cfg["TAPE_BAUD"] == "4800" else "0"),
            ("PERSONA_CPM", "1" if cfg["PERSONA"] == "cpm" else "0"),
            ("PERSONA_SOS", "1" if cfg["PERSONA"] == "sos" else "0"),
            ("FRONT_YAHBI", "1" if cfg["FRONT"] == "yahbi" else "0"),
            ("RAMDISK_NOVEL64",
             "1" if cfg["RAMDISK"] == "novel64" else "0"),
        ])
    manifest = {
        "config": os.path.basename(config_path),
        "name": cfg["NAME"],
        "machine": cfg["MACHINE"],
        "shell": cfg["SHELL"],
        "front": cfg["FRONT"],
        "front_src": FRONT_SRC[cfg["FRONT"]],
        "tape_baud": int(cfg["TAPE_BAUD"]),
        "nucleus_src": NUCLEUS_SRC,
        "persona": cfg["PERSONA"],
        "ramdisk": cfg["RAMDISK"],
        "modules": modules,
        "profiler": cfg["PROFILER"],
        "stage": "build",
    }
    return sh, inc, json.dumps(manifest, indent=2,
                                ensure_ascii=False) + "\n"


def main(argv):
    config = "config/default.kcfg"
    outdir = "build"
    check = show = False
    i = 1
    while i < len(argv):
        a = argv[i]
        if a in ("--config", "--outdir") and i + 1 < len(argv):
            if a == "--config":
                config = argv[i + 1]
            else:
                outdir = argv[i + 1]
            i += 2
        elif a == "--check":
            check = True
            i += 1
        elif a == "--show":
            show = True
            i += 1
        else:
            sys.stderr.write(__doc__)
            return 2
    try:
        cfg = load_config(config)
        modules = validate(cfg)
    except (OSError, ValueError) as e:
        return fail(str(e))
    sh, inc, manifest = generate(cfg, modules, config)
    if show:
        sys.stdout.write(manifest)
    if check:
        return 0
    os.makedirs(outdir, exist_ok=True)
    for name, text in (("kcfg.sh", sh), ("kcfg.inc", inc),
                       ("kcfg.json", manifest)):
        write_if_changed(os.path.join(outdir, name), text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
