#!/usr/bin/env python3
# gen-makefile-targets.py -- generate the individual-target
# section of the host Makefile from build.sh.
#
# build.sh stays the single build recipe.  This tool only
# mirrors its pasmo invocations into make rules so a single
# binary can be rebuilt by name (make build/awk.bin):
#
#   * same-name plain pasmo (src/X.z80 -> build/X.bin, no
#     flags) is covered by one pattern rule;
#   * renamed outputs, -I include paths, fixed --equ values
#     and asm_m4 (m4 source linker) outputs get explicit
#     rules with exactly the flags build.sh uses;
#   * outputs that cannot be reproduced by one pasmo run
#     (KernelConfig-dependent --equ, generated sources,
#     stub+body composites, patched images) get guard rules
#     that refuse and point at the full build, so the
#     pattern rule can never silently assemble them wrong.
#
# Every bin rule also depends on all of src/*.inc: touching
# any include rebuilds the requested binary (conservative;
# the alternative, per-file include lists, would drift).
# Rules with -I build additionally need the generated
# includes under build/, i.e. one full `make` first; pasmo
# fails loudly when they are missing.
#
# Usage:
#   python3 tools/gen-makefile-targets.py           rewrite Makefile section
#   python3 tools/gen-makefile-targets.py --check   fail if section is stale
#
# Run it after changing a pasmo line in build.sh or adding
# a src/*.inc file.  `make check` and CI run --check.  An
# unrecognised pasmo line in build.sh is an error here, not
# a silent omission: classify it in this tool first.
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BEGIN = "# --- BEGIN generated individual targets " \
        "(tools/gen-makefile-targets.py) ---"
END = "# --- END generated individual targets ---"

# Bins whose canonical form is not one pasmo run and which
# build.sh does not produce through a plain pasmo line this
# tool can mirror.  src/<name>.z80 exists for each of these,
# so without a guard the pattern rule would assemble a
# wrong build/<name>.bin.
MANUAL_GUARDS = {
    "tshell.bin": "stub+body composite",
    "pathrun.bin": "stub+body composite",
    "use.bin": "stub+body composite",
    "init.bin": "stub+body composite",
    "pathrunboot.bin": "generated source (size placeholder)",
    "useboot.bin": "generated source (size placeholder)",
    "initboot.bin": "--equ INIT_BODY_SIZE depends on body size",
    "scmcore.bin": "resident+cold-module composite",
}

# Lines mentioning $PASMO that are not single-bin pasmo
# runs: tool invocations that receive the assembler path,
# the asm_m4 function body, and the tape1c subshell build
# (its output lives under build/tape1c/, not build/).
KNOWN_SKIP = (
    "tools/mkreloc", "tools/mkpersona.py", "tools/mkrdbg",
    "tools/ccbuild.py", "tools/mklibtab", "tools/mkclibtab",
    "tools/mkfemsclib", "build/$1", "build/tape1c",
)


def joined_lines(path):
    out, buf, start = [], "", 0
    with open(path, encoding="utf-8", errors="replace") as f:
        for i, line in enumerate(f, 1):
            if not buf:
                start = i
            if line.rstrip().endswith("\\"):
                buf += line.rstrip()[:-1] + " "
            else:
                buf += line.rstrip("\n")
                out.append((start, buf))
                buf = ""
    return out


def classify():
    pattern, explicit, guards = [], [], dict(MANUAL_GUARDS)
    flag = (r'(?:-I\s+\S+\s+'
            r'|--equ\s+(?:[^\s(]*\$\([^)]*\)|\S+)\s+'
            r'|\$\S+\s+)')
    pasmo_re = re.compile(
        r'^"\$PASMO"\s+(' + flag + r'*)'
        r'("(?:\$KCFG_[A-Z_]+)"|(?:src|build)/\S+)\s+'
        r'(build/\S+)(?:\s+(build/\S+))?\s*$')
    for n, line in joined_lines(os.path.join(ROOT, "build.sh")):
        s = line.strip()
        m = re.match(r"^asm_m4\s+(\S+)\s*$", s)
        if m:
            name = m.group(1)
            explicit.append((
                "build/%s.bin" % name, "src/%s.z80" % name,
                ["python3 tools/m4expand.py src/%s.z80 "
                 "> build/%s.m4.z80" % (name, name),
                 "$(PASMO) build/%s.m4.z80 $@ build/%s.lst"
                 % (name, name)]))
            continue
        if "$PASMO" not in s or s.startswith("#"):
            continue
        if any(k in s for k in KNOWN_SKIP):
            continue
        m = pasmo_re.match(s)
        if not m:
            raise SystemExit(
                "gen-makefile-targets: build.sh:%d: unrecognised "
                "pasmo line, classify it in this tool:\n  %s"
                % (n, s))
        flags, src, out, lst = m.groups()
        flags = " ".join((flags or "").split())
        if "$" in out:
            # Loop output (build/ovl-$m.bin): no single
            # target name exists; the full build makes it.
            continue
        base = os.path.basename(out)
        if src.startswith('"') or "$KCFG" in flags \
                or "$TAPE_EQU" in flags or "$PROF_EQU" in flags:
            guards[base] = "KernelConfig-dependent assembly"
            continue
        if src.startswith("build/"):
            guards[base] = "generated source under build/"
            continue
        if "$" in flags and "address_ledger" not in flags:
            raise SystemExit(
                "gen-makefile-targets: build.sh:%d: variable "
                "flags need classification:\n  %s" % (n, s))
        same = os.path.basename(src)[:-4] + ".bin" == base
        if same and not flags:
            pattern.append(base)
            continue
        recipe_flags = flags.replace("$(", "$$(")
        cmd = "$(PASMO)"
        if recipe_flags:
            cmd += " " + recipe_flags
        cmd += " %s $@" % src
        if lst:
            cmd += " " + lst
        explicit.append((out, src, [cmd]))
    # A guard must never shadow a real individual rule, and
    # no target may be defined twice.
    seen = {}
    for out, _src, _cmds in explicit:
        if out in seen:
            raise SystemExit("duplicate explicit rule: " + out)
        seen[out] = "explicit"
    for base in pattern:
        if "build/" + base in seen:
            raise SystemExit("pattern/explicit clash: " + base)
        seen["build/" + base] = "pattern"
    for base in guards:
        if "build/" + base in seen:
            raise SystemExit("guard shadows a real rule: " + base)
    return pattern, explicit, guards


def section():
    pattern, explicit, guards = classify()
    incs = sorted(os.path.relpath(p, ROOT)
                  for p in glob.glob(os.path.join(ROOT, "src/*.inc")))
    lines = [BEGIN,
             "# Do not edit by hand: rerun "
             "tools/gen-makefile-targets.py after",
             "# changing a pasmo line in build.sh or adding "
             "a src/*.inc file.",
             "# %d same-name plain binaries via the pattern "
             "rule, %d explicit" % (len(pattern), len(explicit)),
             "# rules (renamed / -I / fixed --equ / asm_m4), "
             "%d guard rules" % len(guards),
             "# refusing outputs one pasmo run cannot "
             "reproduce (full build).",
             "# Every rule depends on all src/*.inc, so an "
             "include edit rebuilds",
             "# the requested binary.  -I build rules also "
             "need the generated",
             "# includes from one full `make` first.",
             ""]
    # INCS, wrapped four per line.
    for i in range(0, len(incs), 4):
        chunk = " ".join(incs[i:i + 4])
        if i == 0:
            lines.append("INCS = " + chunk + " \\")
        elif i + 4 < len(incs):
            lines.append("\t" + chunk + " \\")
        else:
            lines.append("\t" + chunk)
    lines += ["",
              "build/%.bin: src/%.z80 $(INCS)",
              "\tmkdir -p build",
              "\t$(PASMO) $< $@ build/$*.lst",
              ""]
    for out, src, cmds in explicit:
        lines.append("%s: %s $(INCS)" % (out, src))
        lines.append("\tmkdir -p build")
        for cmd in cmds:
            lines.append("\t" + cmd)
    lines.append("")
    for base in sorted(guards):
        lines.append("build/%s: FORCE" % base)
        lines.append(
            "\t@echo \"make: $@ (%s) cannot be built alone; "
            "run 'make' for the full build\" >&2; exit 1"
            % guards[base])
    lines.append(END)
    return "\n".join(lines) + "\n", len(pattern), \
        len(explicit), len(guards)


def main():
    check = "--check" in sys.argv[1:]
    mk = os.path.join(ROOT, "Makefile")
    with open(mk, encoding="utf-8") as f:
        text = f.read()
    sec, np_, ne, ng = section()
    if BEGIN in text and END in text:
        head, rest = text.split(BEGIN, 1)
        _old, tail = rest.split(END, 1)
        new = head + sec.rstrip("\n") + tail
    else:
        new = text.rstrip("\n") + "\n\n" + sec
    if check:
        if new != text:
            print("gen-makefile-targets: Makefile individual-"
                  "target section is stale; run "
                  "python3 tools/gen-makefile-targets.py",
                  file=sys.stderr)
            return 1
        print("gen-makefile-targets: Makefile section current "
              "(%d pattern, %d explicit, %d guard)"
              % (np_, ne, ng))
        return 0
    if new != text:
        with open(mk, "w", encoding="utf-8") as f:
            f.write(new)
    print("gen-makefile-targets: %d pattern, %d explicit, "
          "%d guard rules" % (np_, ne, ng))
    return 0


if __name__ == "__main__":
    sys.exit(main())
