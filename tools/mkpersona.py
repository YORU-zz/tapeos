#!/usr/bin/env python3
# mkpersona.py -- KernelConfig persona build (inventory B18).
#
# Builds ONE compressed, shell-less persona disk from the
# selection kcgen.py already validated (build/kcfg.json):
#
#   KCFG=config/cpm-persona.kcfg ./build.sh
#       -> images/persona-cpm.d88
#   KCFG=config/sos-persona.kcfg ./build.sh
#       -> images/persona-sos.d88
#
# Composition (interface-spec 11.0): the standard nucleus
# (.TOSBODY, same source/equates as the default build) plus
# the foreign-OS wrapper itself packaged as the front image
# .SHELL (PERSONA_FRONT header in src/cpmwrap.z80 /
# tools/mksoswrap --persona-front), the wrapper's proof
# guest as the default guest, and exactly the MODULES the
# preset selects.  No .INIT, no TMSH front, no INITRC, no
# demand overlays (.SEROVL/.SCHOVL/...): a compressed build
# for foreign-OS execution, return is by reboot (guest
# return lands in the nucleus minimal monitor).
#
# The disk is an FS0 flat volume (spec 3.7): the wrappers
# find their guest and files by the TOSD root scan and do
# not depend on the shell-service table a TMSH front
# provides (an FS1 ver.1 persona disk boots the wrapper
# but the guest is not found -- measured on xmil).
#
# MODULES wiring: the selection governs this disk's packing.
# Selected registry modules are assembled and packed at
# their canonical name/load address; unselected registry
# modules are absent.  The build verifies both directions
# against the finished disk listing and fails on any drift.
# "stdio" has no installer file (it is a link-in library,
# src/stdiolib.inc), so selecting it here is refused
# explicitly instead of silently packing nothing.
# Standard (non-persona) disks keep their curated packing;
# MODULES does not prune them (the default preset must stay
# byte-identical).
#
# Run from the tapeos/ directory, like build.sh.  PASMO env
# selects the assembler, as in build.sh.

import json
import os
import subprocess
import sys

PASMO = os.environ.get("PASMO", "pasmo")
OUT = os.path.join("build", "persona")

# module -> (assemble argv tail, disk path, load address)
# None assemble tail = no packable file (explicit refusal).
MODULES = {
    "gtledit": (["--equ", "IOCS_BASE=0e400h", "--equ",
                 "GTLED_SEAT=@GTLED_SEAT@", "--equ",
                 "GTLED_CURX=0e900h", "src/gtledit.z80"],
                ".GTLEDIT", "0xe180"),
    "epool": (["src/epool.z80"], ".EPOOL", "0xd000"),
    "fsmven": (["-I", "src", "src/fsmven.z80"],
               ".FSMVEN", "0xefa0"),
    "hooksv": (["src/hooksv.z80"], "HOOKSV", "0x4000"),
    "jcon": (["src/jcon.z80"], "JCON", "0x4000"),
    "ime": (["src/ime.z80"], "IME", "0x4000"),
    "rmm": (["src/rmm.z80"], "RMM", "0x4000"),
    "blink": (["src/blink.z80"], "BLINK", "0x4000"),
    "keymon": (["src/keymon.z80"], "KEYMON", "0x4000"),
    "mmldrv": (["src/mmldrv.z80"], "MMLDRV", "0x4000"),
    "hddrv": (["src/hddrv.z80"], "HDDRV", "0x4000"),
    "gramsv": (["src/gramsv.z80"], "GRAMSV", "0x9000"),
    "gwdrv": (["src/gwdrv.z80"], "GWDRV", "0x9000"),
    "stdio": (None, None, None),
}


def run(argv, env=None):
    print("+", " ".join(argv))
    subprocess.run(argv, check=True, env=env)


def asm(argv, out):
    run([PASMO] + argv + [out])


def main():
    with open(os.path.join("build", "kcfg.json"),
              encoding="utf-8") as f:
        cfg = json.load(f)
    persona = cfg["persona"]
    if persona not in ("cpm", "sos"):
        sys.stderr.write("mkpersona: persona=%s, nothing to do\n"
                         % persona)
        return 1
    selected = cfg["modules"]
    for m in selected:
        if MODULES[m][0] is None:
            sys.stderr.write(
                "mkpersona: MODULES=%s has no installer file "
                "(link-in library); refusing to pack nothing "
                "silently\n" % m)
            return 1
    os.makedirs(OUT, exist_ok=True)
    os.makedirs("images", exist_ok=True)
    novel64 = "1" if cfg["ramdisk"] == "novel64" else "0"
    tape_equ = ["--equ", "TAPE4800=1"] \
        if cfg["tape_baud"] == 4800 else []

    # Nucleus + boot stub, same forms as build.sh.
    asm(["--equ", "KCFG_RAMDISK_NOVEL64=" + novel64] + tape_equ
        + [cfg["nucleus_src"]],
        os.path.join(OUT, "tapeos-shell.bin"))
    size = os.path.getsize(os.path.join(OUT, "tapeos-shell.bin"))
    print("persona nucleus %d/9216" % size)
    if size > 9216:
        sys.stderr.write("mkpersona: nucleus exceeds frame\n")
        return 1
    asm(["src/ipl_x1.z80"], os.path.join(OUT, "ipl.bin"))
    # bootstub_x1.z80 incbins build/bootstub-core.bin by that
    # fixed path (same bytes the default build makes).
    asm(["src/bootstub_core.z80"], "build/bootstub-core.bin")
    run([PASMO, "-I", "build", "src/bootstub_x1.z80",
         os.path.join(OUT, "bootstub.bin")])
    run(["python3", "tools/mkreloc",
         os.path.basename(cfg["nucleus_src"]), "machine_x1.inc",
         os.path.join(OUT, "tapeos-shell.bin"),
         os.path.join(OUT, "tapeos-x1.tosr"),
         "--equ", "KCFG_RAMDISK_NOVEL64=" + novel64] + tape_equ,
        env=dict(os.environ, PASMO=PASMO))

    # Wrapper as front image + default proof guest.
    if persona == "cpm":
        asm(["src/cpmbdos.z80"], "build/cpmbdos.bin")
        asm(["--equ", "PERSONA_FRONT=1", "src/cpmwrap.z80"],
            os.path.join(OUT, "front.bin"))
        asm(["src/cpmgst.z80"], os.path.join(OUT, "guest.bin"))
        guest = ("CPMGST", "0x0100")
    else:
        run(["python3", "tools/mksoswrap", "src/soscrn.z80",
             "src/sosfil.z80",
             os.path.join(OUT, "soswrap-persona.z80"),
             "--persona-front"])
        asm([os.path.join(OUT, "soswrap-persona.z80")],
            os.path.join(OUT, "front.bin"))
        asm(["src/sosgst.z80"], os.path.join(OUT, "guest.bin"))
        guest = ("SOSGST", "0x8000")
    front = open(os.path.join(OUT, "front.bin"), "rb").read()
    assert front[0] == 0xC3 and front[3] == 0xC3 \
        and front[6:8] == b"SS", front[:8]
    print("persona front: %d bytes, header PASS" % len(front))

    # Selected MODULES, assembled at canonical forms.
    seat = subprocess.run(
        ["python3", "tools/address_ledger", "get", "gtledit-x1"],
        check=True, capture_output=True, text=True).stdout.strip()
    packed = {}
    for m in selected:
        argv, dest, load = MODULES[m]
        argv = [a.replace("@GTLED_SEAT@", seat) for a in argv]
        out = os.path.join(OUT, m + ".bin")
        asm(argv, out)
        packed[m] = (out, dest, load)

    # Pack the disk: bootstub system area + FS0 flat volume
    # (tools/putfiles --fs0, the mced.d88 form in build.sh).
    image = os.path.join("images", "persona-%s.d88" % persona)
    run(["python3", "tools/mkd88",
         os.path.join(OUT, "bootstub.bin"), image,
         "0x2000", "0x2000", "full", "tp=1c"])
    files = [
        (os.path.join(OUT, "tapeos-x1.tosr"), ".TOSBODY",
         "0x2000"),
        (os.path.join(OUT, "front.bin"), ".SHELL", "0x4000"),
        (os.path.join(OUT, "guest.bin"), guest[0], guest[1]),
    ] + [packed[m] for m in selected]
    argv = ["python3", "tools/putfiles", image, "--fs0"]
    for host, dest, load in files:
        argv += [host, dest, load]
    run(argv)

    # Verify MODULES both directions on the finished disk.
    listing = subprocess.run(
        ["python3", "tools/tostools", "dir", image],
        check=True, capture_output=True, text=True).stdout
    names = set()
    for line in listing.splitlines():
        parts = line.split()
        if parts:
            names.add(parts[0].upper())
    for m, (margv, dest, load) in MODULES.items():
        if dest is None:
            continue
        base = dest.upper()
        if m in selected and base not in names:
            sys.stderr.write("mkpersona: selected module %s "
                             "(%s) missing on %s\n"
                             % (m, dest, image))
            return 1
        if m not in selected and base in names:
            sys.stderr.write("mkpersona: unselected module %s "
                             "(%s) present on %s\n"
                             % (m, dest, image))
            return 1
    print("mkpersona: %s persona=%s modules=[%s] "
          "selected-present/unselected-absent PASS"
          % (image, persona, " ".join(selected)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
