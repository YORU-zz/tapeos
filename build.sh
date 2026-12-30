#!/bin/sh
# TapeOS (Sharp X1) build -- provisional publication tree
#
# Assembles the X1 targets with pasmo and builds the disk/tape
# images. Requires: pasmo (Z80 cross assembler), python3 and a
# host C compiler (gcc, for the CC first-generation cross-build
# in tools/ccbuild.py; override with GCC=/path/to/cc).
# Override the assembler location with e.g.  PASMO=/path/to/pasmo ./build.sh
#
# Outputs (in build/):
#   tapeos.bin        M1 minimal boot program
#   tapeos-shell.bin  TapeOS monitor shell (the OS body)
#   ipl.bin           custom IPL ROM (src/ipl_x1.z80, MIT): FDD
#                     2D/2HD auto-switch boot + CMT fallback;
#                     install as IPLROM.X1 (docs/boot-and-ipl.md)
#   bootstub.bin      two-stage boot stub (roadmap 50): loaded by
#                     the IPL from the FD system area, it loads the
#                     shell body (the .TOSBODY file, a TOSR image)
#                     from the TOSD data area and relocates it
#   tapeos-x1.tosr    the shell body as a TOSR relocatable image
#                     (made by tools/mkreloc)
#   tapeos-4800.bin   legacy single-image monitor variant
#                     for 4800 bps tape access (not the
#                     KernelConfig tape4800 nucleus, which
#                     is tapeos-shell.bin built with
#                     KCFG=config/tape4800.kcfg)
#   edas.bin          EDAS editor/assembler, unified edition
#                     (RELOC + Z/EDIS overlay; TOSD, load 0x4000)
#   newasm.bin        NEWASM on-machine assembler (TOSD program)
#   sced.bin          SCED screen editor (TOSD program)
#   ksced.bin         KSCED kanji-capable SCED build (roadmap 227,
#                     sced.z80 with KJ_ED=1; TOSD program)
#   kjovl.bin         KJOVL kanji display / kana input /
#                     SKK conversion overlay for KSCED
#                     (load 0x8000; shares the MDVFONT pool,
#                     dictionary in the KJDICT pool)
#   mced.bin          MCED MicroEmacs-style editor (TOSD program)
#   mdv.bin           MDV Markdown viewer (TOSD program)
#   mdvovl.bin        MDVOVL kanji display overlay for MDV (roadmap 203)
#   calc.bin          CALC spreadsheet (TOSD program)
#   calccfg.bin       CALCCFG CALC configuration program (roadmap 204)
#   excalc.bin        EXCALC standard overlay module for CALC (roadmap 224/225)
#   exsfx.bin         EXCSFX side-effect button forms module (roadmap 210)
#   exclay.bin        EXCLAY layout setting module (roadmap 211)
#   prt.bin           PRT printer driver (TOSD program)
#   tbc.bin           TBC TinyBASIC compiler (TOSD program)
#   yahbc.bin         YAHBC TinyBASIC compiler, script form
#   tbi.bin           TBI TinyBASIC interpreter (JIT, TOSD program)
#   tbiovl.bin        TBIOVL interactive overlay for TBI (load 0xC800)
#   tbiovl2.bin       TBIOVL2 front-end overlay for TBI (load 0x7000)
#   scc.bin           SCC Small-C compiler (TOSD program)
#   sci.bin           SCI Small-C interpreter (JIT, TOSD program)
#   disasm.bin        DISASM Z80 disassembler (TOSD program)
#   rdbg.tosr         RDBG standalone debugger (TOSR program,
#                     built by tools/mkrdbg)
#   edis.bin          EDIS disassembler module for EDAS (load 0x9000)
#   del.bin           DEL FS1 delete utility (TOSD program, load 0x4000)
#   rebuild.bin       REBUILD FS1 index rebuild (TOSD program, 0x4000)
#   fdir.bin          FDIR foreign-disk list (CP/M / FAT, TOSD program, 0x4000)
#   fcopy.bin         FCOPY TOSD <-> foreign copy (TOSD program, 0x4000)
#   fnew.bin          FNEW foreign format init (TOSD program, 0x4000)
#   fs1t.bin          FS1T tape block-device command
#                     (TOSD program, load 0x4000; spec 4.7)
#   mt.bin            MT tape transport command (mt
#                     equivalent, TOSD program, load
#                     0x4000; spec 4.8)
#   tsload.bin        Tiny Scheme stage-1 tape loader (IPL loadable)
#   scmcore.bin       SCMCORE embedded Tiny Scheme core (TOSD file,
#                     loaded by TinyBASIC/SmallC programs at start)
#   awk.bin           TinyAWK small AWK interpreter (TOSD program,
#                     load 0x4000, roadmap 128; file I/O via CFIO)
#   cfio.bin          CFIO common file-service module (TOSD file,
#                     load 0x9000; roadmap 118: SmallC fopen/fclose/
#                     fgetc/fputc over TOSD/FS1, CP/M, FAT, Hu-BASIC)
#   tsdemo.bin        TSDEMO demo program for the Tiny Scheme tape
#   kanji.bin         KANJI kanji display program (TOSD, load 0x4000;
#                     the shell's K command, demoted in roadmap 26)
#   help.bin          HELP full help text program (TOSD, load 0x4000)
#   ep56test.bin      EP56TEST IOCS body checks (TOSD, load 0x4000)
#   argtest.bin       ARGTEST command-line argument checks (TOSD, load
#                     0x4000; roadmap 82, on the FD tools disk)
#   rstub.bin         RSTUB remote-debug target stub (TOSD, 0x4000)
#   rhdemo.bin        RHDEMO self-modifying debug demo (load 0x8000)
#   rhio.bin          RHIO host serial frame layer (load 0xD000)
#   rhfmt.bin         RHFMT hex-dump renderer (cursor seat in shell)
#   rmm.bin           RMM resident-module dispatcher installer
#                     (TOSD program, load 0x4000; roadmap 104)
#   blink.bin         BLINK GETLIN cursor module installer
#                     (TOSD program, load 0x4000; roadmap 104)
#   keymon.bin        KEYMON sample resident module installer
#                     (TOSD program, load 0x4000; roadmap 104)
#   gramon.bin        GRAMON show the graphics plane
#                     (TOSD program, load 0x4000; roadmap 86)
#   gramoff.bin       GRAMOFF hide the graphics plane
#                     (TOSD program, load 0x4000; roadmap 86)
#   capsum.bin        CAPSUM capability summary driver
#                     (TOSD program, load 0x4000; roadmap 94)
#   capdet.bin        CAPDET capability detail driver
#                     (TOSD program, load 0x4000; roadmap 94)
#   width.bin         WIDTH text column switch 40/80
#   resctl.bin        RESCTL resource control (TMSH i/n/z
#                     as an external command, X1 classic)
#   init.bin          INIT external init front image
#                     (.INIT; stub at 0x4000 + body at
#                     the 08000h seat; runs INITRC
#                     resident loading, then launches
#                     the selected shell)
#   mon.bin           MON standalone machine-language
#                     monitor (TMSH E/M externalised;
#                     D/E/M/U/G/Q, U = shared decode
#                     core; packed on fd.d88 - shell.d88
#                     and the UNI# set have no room)
#   rgcs.bin          RGCS PCG / gaiji editor (GAIJI8)
#                     (TOSD program, load 0x4000;
#                     roadmap 232)
#   mmldrv.bin        MMLDRV MML music driver installer
#                     (TOSD program, load 0x4000; resident
#                     body in the MM pool, spec 2.18)
#   mmltst.bin        MMLTST MML driver proof
#   match3.bin        MATCH3 Match 3 tiles Unlimited
#                     (TOSD program, load 0x4000;
#                     first PCG/MML consumer)
#   ggtst.bin         GGTST GGDRV game graphics
#                     library proof (src/ggdrv.inc:
#                     PCG text double buffer +
#                     differential flip + ep.8
#                     display list; TOSD, 0x4000)
#   sedrv.bin         SEDRV sound-effect driver
#                     installer (TOSD program, load
#                     0x4000; resident body in the
#                     MM pool, spec 2.19)
#   setst.bin         SETST sound-effect driver proof
#   vshoot.bin        VSHOOT vertical-scrolling
#                     shooter (novel ep.21; second
#                     exhibit game after MATCH3;
#                     GGDRV + SEDRV consumer,
#                     TOSD program, load 0x4000)
#   systst.bin        SYSTST RST 08H system-call layer
#                     proof (TOSD program, load 0x4000;
#                     roadmap 247)
#   tar.bin           TAR ustar archiver with LZRC profile 0
#                     compression (TOSD program, load 0x4000;
#                     roadmap 85; codec in src/lzrc.inc)
#   copy.bin          COPY file copy between drives and
#                     whole-FD sector copy (TOSD program,
#                     load 0x4000)
#   ren.bin           REN rename in place: TOSD legacy/FS1/
#                     RAMDISK, CP/M, FAT12, Hu-BASIC
#                     (TOSD program, load 0x4000)
#   tlink.bin       TLINK on-machine linker for TOSOBJ 1
#                     modules and TOSAR 1 archives (TOSD
#                     program, load 0x4000; roadmap 189)
#   sar.bin         SAR (Small AR) TOSAR 1 object
#                     archiver (TOSD program, load 0x4000)
#   cc/CC             CC full K&R C compiler, resident image
#                     (TOSD program, load 0x4000; built by
#                     tools/ccbuild.py, see docs/programs/cc.md)
#   cc/CC1.OVL..CCD.OVL  CC overlay files (13, seat 0xC000,
#                     cap 6144 bytes each; fallback form,
#                     disks carry the OVLA single file
#                     cc/CC.ovla since 2026-12-24)
#   cc/CPP            CPP standalone C preprocessor
#                     (TOSD program, load 0x4000; the
#                     preprocessor split out of CC
#                     2026-12-17, docs/programs/cpp.md)
#   cc/CCRT.OBJ       CC runtime object (linked explicitly)
#   cc/CLIB.A         CC library archive (STDIO/PRINTF/
#                     STRING members)
#   cc/CLIB2.A        CC library archive 2 (STDLIB/
#                     MALLOC/CTYPE/STR2/REXEC/REXASM
#                     members; REXEC is the returning
#                     exec library, 2026-12-22,
#                     docs/programs/cfiler.md)
#   cc/CLIB3.A        CC library archive 3 (UTIL/SCANF)
#   cc/CLIB4.A        CC library archive 4 (LOWIO/TIME;
#                     the 2026-12-18 full-set second
#                     halves; link order CLIB4, CLIB3,
#                     CLIB2, then CLIB; CLIB3/CLIB4 on
#                     cc3.d88)
#   cc/MATHLIB.A      float core archive (FCORE/FCORE2;
#                     float arithmetic and printf %f
#                     formatting; printf programs link it)
#   cc/MATHLIB2.A     math.h functions archive (MATH/
#                     MATH2/MATH3; on cc2.d88)
#   cc/SCHEME.A       Scheme-call archive (split from
#                     CLIB.A when printf %f arrived;
#                     on cc2.d88)
#   cc/LINK.LST       TLINK @LIST for the sample
#   cc/M4             M4 macro processor (TOSD program,
#                     load 0x4000; NEWASM front end,
#                     on cc2.d88 with MACRO.M4 since
#                     2026-12-18, docs/programs/m4.md)
#   cc/RGEDIT         RGEDIT RGCS editor set for the
#                     VSHOOT tool data VSDATA (novel
#                     ep.25; MAP/SCEN/CHIP/SE/MUSIC
#                     modes, C via ccbuild, TOSD
#                     program load 0x4000, on fd.d88
#                     with the sample VSDATA,
#                     docs/programs/rgedit.md)
#   vsdata.bin        sample VSDATA (tools/mkvsdata;
#                     packed on fd.d88 as VSDATA)
#   tapeos.d88        bootable disk image of the M1 program
#   shell.d88         bootable disk image of the shell
#   mced.d88          bootable shell disk with the MCED program file
#   mdv.d88           bootable shell disk with MDV, SCED, KSCED
#                     and sample docs (plus EPOOL / MDVOVL /
#                     KJOVL / MISAKI8 for kanji display,
#                     KJDICT for SKK conversion, and MDV.CFG
#                     selecting KSCED as chain editor)
#   calc.d88          bootable shell disk with CALC, CALCCFG, EPOOL
#                     (EMM module swap, roadmap 240), the EXCALC
#                     EXCSFX and EXCLAY modules, and samples
#   prt.d88           bootable shell disk with PRT and samples
#   tinybasic.d88     bootable shell disk with TBC/YAHBC/TBI and samples
#   smallc.d88        bootable shell disk with SCC/SCI and samples
#   cc.d88            bootable shell disk with CPP + CC +
#                     overlays, CCRT.OBJ/CLIB.A/MATHLIB.A/
#                     headers and TLINK (SAMPLE.C moved
#                     to smallc.d88, 2026-12-18;
#                     the
#                     CC set alone is over 90KB, so it does
#                     not fit uni3.d88)
#   cc2.d88           CC companion disk: CLIB2.A,
#                     MATHLIB2.A, SCHEME.A, MATHSAMP.C/
#                     MATHSMP2.C, SCMSAMP.C/SCMCORE, C
#                     tools, TLINK/SAR/TMAKE/COPY/DIR
#                     (float support pushed the set past
#                     one disk)
#   cc3.d88           CC third disk: CLIB3.A/CLIB4.A,
#                     the full-set headers, CLIBTST.C/
#                     CLIBTST2.C, TLINK/SAR/TMAKE/
#                     COPY/DIR (2026-12-18)
#   tperl.d88         bootable shell disk with TPERL (Tiny
#                     Perl) + overlays, CFIO, EPOOL and the
#                     HELLO.PL / GREET.PM samples (the
#                     interpreter set alone is over 100KB,
#                     so it gets its own disk like CC)
#   tpython.d88       bootable shell disk with TPYTHON
#                     (Tiny Python) and the HELLO.PY
#                     sample (cc3.d88 is full)
#   tprolog.d88       bootable shell disk with TPROLOG
#   tgo.d88           bootable shell disk with TGO
#                     (Tiny Go) and HELLO.GO
#   terl.d88          bootable shell disk with TERL
#                     (Tiny Erlang) and HELLO.ERL
#   toz.d88           bootable shell disk with TOZ
#                     (Tiny Oz) and HELLO.OZ
#   tlucid.d88        bootable shell disk with TLUCID
#                     (Tiny Lucid) and HELLO.LUC
#   trust.d88         bootable shell disk with TRUST
#                     (Tiny Rust) and HELLO.RS
#   casl.d88          bootable shell disk with TCASL
#                     (CASL II / COMET II) and the
#                     HELLO.CASL sample
#   tforth.d88        bootable shell disk with TFORTH
#                     (Tiny Forth) and the HELLO.FTH
#                     sample
#   thsp.d88          bootable shell disk with THSP
#                     (Tiny HSP) and the HELLO.HSP
#                     sample
#   tjulia.d88        bootable shell disk with TJULIA
#                     (Tiny Julia) and the HELLO.JL
#                     sample
#   cdev.d88          bootable shell disk with the C
#                     development aids LINT / FMT / PROF /
#                     SDBG and their samples
#                     (2026-12-19, docs/programs/
#                     lint.md, prof.md, sdbg.md), plus
#                     CFILER (the C FILER, 2026-12-22,
#                     docs/programs/cfiler.md) with
#                     PATHRUN for its returning child
#                     execution, and MON / CFIOTST
#                     moved off cc2.d88 the same day
#   tpjs.d88          bootable shell disk with TPJS
#                     (Tiny PocketJS) and the HELLO.JS
#                     sample
#   tlua.d88          bootable shell disk with TLUA
#                     (Tiny Lua) and the HELLO.LUA
#                     sample
#   tclas.d88         bootable shell disk with TCOBOL /
#                     TFORT / TPASCAL (Tiny classical
#                     languages) and HELLO samples
#   tiad.d88          bootable shell disk with TIAD
#                     (Tiny Intelligent Action Pad,
#                     text mode) and the TIADAPP
#                     sample app
#   man.d88/man2.d88/man3.d88/man4.d88
#                     man page set (2026-12-19, four disks
#                     since 2026-12-21): bootable
#                     shell disks with MAN + MANINDEX +
#                     docs/programs pages (SJIS <TOPIC8>.1,
#                     generated by tools/mkmanpages),
#                     split balanced across the four
#   tash.d88          bootable shell disk with TASH
#                     (Tiny ash, POSIX sh subset) +
#                     overlays and the HELLO.SH sample
#   yahbi.d88         one-load YAHBI (Hu-BASIC interpreter) package:
#                     boots straight to the BASIC prompt, with
#                     SCMCORE and the FIB / GUESS samples
#   disasm.d88        bootable shell disk with the DISASM program file
#   rdbg.d88          bootable shell disk with the RDBG program file
#   edas.d88          bootable shell disk with EDAS and the EDIS module
#   fd.d88            FS1 tools disk: shell + DEL + REBUILD
#   ep56.d88          bootable shell disk with the two-layer remote
#                     debugger kit (RSTUB, RHIO, RHFMT, RHDEMO,
#                     RHDBG.TB, TBI, SCMCORE, KANJI, HELP, EP56TEST)
#   uni.d88/uni2.d88/uni3.d88  Tiny UNI# DISK (roadmap 254, three-disk set
#                     since 2026-12-14): disk 1 has TSCMSH/TSCM/
#                     SCED, the filter/pager family, the file/
#                     media tools, MDV (+MISAKI8), EDAS,
#                     NEWASM, DISASM and sample docs; disk 2 has
#                     SCC/SCI, TBC/TBI, YAHBI, CALC, MCED,
#                     KSCED/KJDICT, TAR, RDBG, the S-OS and CP/M
#                     wrappers and PRT.  Both boot standalone;
#                     see docs/uni-disk.md for the contents list
#                     and the disk-swap procedure
#   tos.d88           TOS standard-set boot disk (the
#                     root disk's TOS edition: flat
#                     FS0/FS1 volume, no INIT, explicit
#                     resident loading; docs/tos-disk.md)
#   tapeos.cmt        tape image of the shell (IPL CMT boot)
#   tos.cmt           TOS standard-set tape (IPL CMT boot
#                     nucleus + .SHELL + the standard
#                     set as T-loadable programs)
#   tsboot.cmt        Tiny Scheme 2-stage boot tape (loader +
#                     script block + TapeOS + TSDEMO)
set -e
cd "$(dirname "$0")"

# Source comments are ASCII English only (UTF-8 kanji in a
# comment is a defect; SJIS data and Japanese docs are fine).
python3 tools/check-source-comments

PASMO="${PASMO:-pasmo}"

mkdir -p build

# m4 source linker (docs/m4-source-linker.md): programs
# that expand only the library routines they use are
# run through tools/m4expand.py first (a host m4 is not
# required; the same sources expand under GNU m4 and
# the on-machine M4).  asm_m4 <name> assembles
# src/<name>.z80 to build/<name>.bin/.lst.
asm_m4() {
    python3 tools/m4expand.py "src/$1.z80" > "build/$1.m4.z80"
    "$PASMO" "build/$1.m4.z80" "build/$1.bin" "build/$1.lst"
}

# KernelConfig (build-stage configuration selection, spec
# 11.0): KCFG names a preset in config/; kcgen validates it
# and generates build/kcfg.sh (+ kcfg.inc/kcfg.json).  The
# default preset reproduces the classic build byte for byte.
# Persona presets build one compressed shell-less disk via
# tools/mkpersona.py (inventory B18) and exit; they never
# silently produce the default image set.
KCFG="${KCFG:-config/default.kcfg}"
python3 tools/kcgen.py --config "$KCFG" --outdir build
. ./build/kcfg.sh
# TAPE_BAUD=4800 assembles the same nucleus source with
# TAPE4800 defined (the 4800 tape routines are
# size-balanced, so nucleus size and contract seats are
# unchanged; src/tape_x1.inc).  The define is passed
# only for 4800: pasmo's DEFINED test is true even for
# --equ TAPE4800=0.
TAPE_EQU=""
if [ "$KCFG_TAPE4800" = "1" ]; then
    TAPE_EQU="--equ TAPE4800=1"
fi
# PROFILER=kprof: kernel profiler nucleus variant
# (docs/kprof.md).  The define goes only to the nucleus
# assembly and its TOSR packaging; every other image is
# the standard build.  The profiler nucleus must fit
# the 9216-byte frame exactly like the standard one.
PROF_EQU=""
if [ "$KCFG_PROFILER" = "kprof" ]; then
    PROF_EQU="--equ KPROF=1"
fi
if [ "$KCFG_PERSONA" != "none" ]; then
    # Persona body (inventory B18): one compressed,
    # shell-less disk -- nucleus + the foreign-OS wrapper
    # itself as the .SHELL front + default guest + exactly
    # the MODULES the preset selects (tools/mkpersona.py,
    # verified both directions on the finished disk).
    # The standard disk set is not rebuilt; the default
    # preset never takes this branch.
    echo "== KernelConfig: $KCFG_NAME persona=$KCFG_PERSONA modules=[$KCFG_MODULES] =="
    PASMO="$PASMO" python3 tools/mkpersona.py
    exit 0
fi
echo "== KernelConfig: $KCFG_NAME (front=$KCFG_FRONT tape=${KCFG_TAPE_BAUD}bps ramdisk=$KCFG_RAMDISK) =="

echo "== assemble =="
"$PASMO" src/boot.z80 build/tapeos.bin build/tapeos.lst
"$PASMO" --equ KCFG_RAMDISK_NOVEL64=$KCFG_RAMDISK_NOVEL64 \
    $TAPE_EQU $PROF_EQU \
    "$KCFG_NUCLEUS_SRC" build/tapeos-shell.bin build/tapeos-shell.lst
python3 -c "import os,sys; s=os.path.getsize('build/tapeos-shell.bin'); print(f'tapeos-shell.bin {s}/9216'); sys.exit(0 if s<=9216 else 'FAIL: nucleus exceeds the 9216-byte frame') "
# Shell front (roadmap 163-S2): the CLI front as a separate
# plain binary (the TOSD file SHELL at 0x4000); the nucleus
# above loads it at boot.  Packed on every bootable shell
# disk below (disks without it boot to the minimal monitor).
"$PASMO" --equ KCFG_RAMDISK_NOVEL64=$KCFG_RAMDISK_NOVEL64 \
    "$KCFG_FRONT_SRC" build/shell-front.bin build/shell-front.lst
# EMM pool driver (roadmap 121): independent TOSD file EPOOL,
# loaded by the nucleus to the 0xD000 driver area at boot;
# packed on the shell disk below (canonical build.sh packs it
# on shell.d88 only; other bootable disks boot with no pool).
# Exception since roadmap 203: mdv.d88 also packs EPOOL,
# because MDV's kanji overlay takes its font allocation
# through the pool.
"$PASMO" src/epool.z80 build/epool.bin build/epool.lst
# EPOOL seat cap 3968 (0D000h-0DF7Fh): the seat top 128
# bytes are caller-stack room saved/restored by the FSMOD
# trampoline; code or scratch past 0DF80h is overwritten
# by stack bytes (root.d88 DBG boot failure, 2026-12-21).
python3 -c "import os,sys; s=os.path.getsize('build/epool.bin'); print(f'epool.bin {s}/3968'); sys.exit(0 if s<=3968 else 'FAIL: epool.bin exceeds the 3968-byte seat cap')"
# Address ledger: contract seats must match the ledger
# (tools/address-ledger.json); drift fails the build.
python3 tools/address_ledger check build/tapeos-shell.lst build/epool.lst
# Two-stage boot (roadmap 50): the stub the IPL loads, and the
# shell body packaged as a TOSR relocatable image (.TOSBODY).
"$PASMO" src/ipl_x1.z80 build/ipl.bin build/ipl.lst
"$PASMO" src/bootstub_core.z80 build/bootstub-core.bin
"$PASMO" -I build src/bootstub_x1.z80 build/bootstub.bin build/bootstub.lst
PASMO="$PASMO" python3 tools/mkreloc "$(basename "$KCFG_NUCLEUS_SRC")" machine_x1.inc \
    build/tapeos-shell.bin build/tapeos-x1.tosr \
    --equ KCFG_RAMDISK_NOVEL64=$KCFG_RAMDISK_NOVEL64 $TAPE_EQU $PROF_EQU
# GTLEDIT line-editing engine (roadmap 175): position-fixed
# overlay loaded into its work-page seat at boot from the
# dot-named file .GTLEDIT on every bootable shell disk
# below.  One image serves every load path (2026-12-22):
# the cur_x pointer (seat +8) is preset in the image to
# the shared cell 0E900h (GTLED_CURX), so the dotless
# explicit-load form GTLEDIT (TOS standard set, R GTLEDIT
# / T GTLEDIT) and a manual R .GTLEDIT after boot (disk
# swap, boot disk without the engine) work as-is, with no
# boot-time patch.  The boot loaders still patch the same
# value idempotently.  The history flag stays 'E' in the
# image; the front marks it when .HISTMOD is resident.
# GTLEDIT seat address comes from the address ledger
# (tools/address-ledger.json), not a literal here.
"$PASMO" --equ IOCS_BASE=0e400h \
    --equ GTLED_SEAT=$(python3 tools/address_ledger get gtledit-x1) \
    --equ GTLED_CURX=0e900h \
    src/gtledit.z80 build/gtledit-x1.bin
python3 - <<'PYEOF'
img = open("build/gtledit-x1.bin", "rb").read()
assert img[:4] == b"GTLE", img[:4]
assert img[8:10] == b"\x00\xe9", img[8:10]  # cur_x preset
print(f"gtledit-x1.bin: {len(img)} bytes PASS")
PYEOF
# HISTMOD command-line history module (2026-12-17): pool-seat
# module at 09000h the GTLEDIT engine dispatches up/down/Enter
# to; the lines live in the EMM named extent .HISTORY. Packed
# beside .EPOOL below (without the pool it degrades to no
# history, so disks without .EPOOL do not carry it).
"$PASMO" src/histmod.z80 build/histmod.bin build/histmod.lst
# Legacy single-image 4800 monitor (pre-separation shell
# with TAPE4800 defined in-source), built under every
# preset for the contract IOCS check.  The KernelConfig
# tape4800 preset instead defines TAPE4800 on the
# current nucleus above; this image is not that nucleus.
"$PASMO" --equ KCFG_RAMDISK_NOVEL64=$KCFG_RAMDISK_NOVEL64 \
    src/tapeos_4800.z80 build/tapeos-4800.bin build/tapeos-4800.lst
"$PASMO" src/edas.z80 build/edas.bin build/edas.lst
"$PASMO" src/del.z80 build/del.bin build/del.lst
"$PASMO" src/rebuild.z80 build/rebuild.bin build/rebuild.lst
"$PASMO" src/fdir.z80 build/fdir.bin build/fdir.lst
# DIR (user request 2026-12-14): TOSD directory listing,
# the native counterpart of FDIR; binary below 0x6800.
"$PASMO" src/dir.z80 build/dir.bin build/dir.lst
# FSUTIL (FS1 ver.1 consumer follow-up): mkdir/rmdir/link.
"$PASMO" src/fsutil.z80 build/fsutil.bin build/fsutil.lst
# TOS standard-name presets (2026-12-21): the FSUTIL
# body with the subcommand baked in, packed as the
# standalone PWD / CWD (also CD) / MKDIR / DELDIR
# commands of the TOS standard set (docs/tos-disk.md).
"$PASMO" --equ FSUTIL_PRESET=1 src/fsutil.z80 build/pwd.bin
"$PASMO" --equ FSUTIL_PRESET=2 src/fsutil.z80 build/cwd.bin
"$PASMO" --equ FSUTIL_PRESET=3 src/fsutil.z80 build/mkdir.bin
"$PASMO" --equ FSUTIL_PRESET=4 src/fsutil.z80 build/deldir.bin
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/dir.bin")
assert n <= 0x2800, f"dir.bin too big: {n}"
print(f"dir.bin: {n} bytes (cap 10240) PASS")
PYEOF
# DATE/TIME/CAL (user request 2026-12-14): scriptable
# date/time/calendar commands sharing src/datetime.inc;
# the clock source is the IOCS RTGET seat (X1 sub-CPU
# RTC), so they are X1 programs like DIR's native side.
"$PASMO" src/date.z80 build/date.bin build/date.lst
"$PASMO" src/time.z80 build/time.bin build/time.lst
"$PASMO" src/cal.z80 build/cal.bin build/cal.lst
# TOUCH / ECHO / TRUE / FALSE (user request
# 2026-12-16): UNIX staples as external commands.
# TOUCH creates an absent file / re-stamps the FS1
# ver.1 mtime (TMAKE's rebuild input); ECHO/TRUE/
# FALSE are the external forms of the TISH
# built-ins, for TMAKE recipes (external programs
# only).  Packed on uni3.d88 (with TMAKE) and
# fd.d88; ECHO/TRUE also on cc.d88 (TOUCH/FALSE do
# not fit there).  CFIOTST moved uni3 -> fd
# to make room on uni3.
"$PASMO" src/touch.z80 build/touch.bin build/touch.lst
asm_m4 echo
asm_m4 true
asm_m4 false
python3 - <<'PYEOF'
import os
for n in ("touch", "echo", "true", "false"):
    sz = os.path.getsize(f"build/{n}.bin")
    assert sz <= 0x2800, f"{n}.bin too big: {sz}"
    print(f"{n}.bin: {sz} bytes (cap 10240) PASS")
PYEOF
# DIFF / PATCH (user request 2026-12-14): unified diff
# create/apply sharing src/diffpatch.inc; binaries
# below the DIRBUF seat at 0x6800 (cap 0x2800). The
# UNI# pair has no room, so they ship on shell.d88 /
# fd.d88 only.
"$PASMO" src/diff.z80 build/diff.bin build/diff.lst
"$PASMO" src/patch.z80 build/patch.bin build/patch.lst
# RCS (user request 2026-12-14): single-file
# revision control (ci/co/log, archive FILE,V);
# binary below the DIRBUF seat at 0x6800. The UNI#
# pair has no room, so it ships on shell.d88 /
# fd.d88 only, like DIFF/PATCH.
"$PASMO" src/rcs.z80 build/rcs.bin build/rcs.lst
python3 - <<'PYEOF'
import os
for n in ("diff", "patch", "rcs"):
    sz = os.path.getsize(f"build/{n}.bin")
    assert sz <= 0x2800, f"{n}.bin too big: {sz}"
    print(f"{n}.bin: {sz} bytes (cap 10240) PASS")
# B43: DIFF image must end below its DP table at 0x6200
sz = os.path.getsize("build/diff.bin")
assert sz <= 0x2200, f"diff.bin overlaps DPBUF 0x6200: {sz}"
print(f"diff.bin: {sz} bytes (DPBUF cap 8704) PASS")
PYEOF
"$PASMO" src/fcopy.z80 build/fcopy.bin build/fcopy.lst
"$PASMO" src/fnew.z80 build/fnew.bin build/fnew.lst
"$PASMO" src/mktosd.z80 build/mktosd.bin build/mktosd.lst
"$PASMO" src/mktosd_pc88.z80 build/mktosd-pc88.bin
"$PASMO" src/mktape.z80 build/mktape.bin build/mktape.lst
# FS1T (tape block device, spec 4.7): external command +
# library form (src/fs1t.inc); binary below the DIRBUF
# seat at 0x6800 (load 0x4000, cap 0x2800).  Packed on
# fd.d88 (shell.d88 / UNI# set are full).
"$PASMO" src/fs1t.z80 build/fs1t.bin build/fs1t.lst
"$PASMO" src/fs1t_mz.z80 build/fs1t-mz.bin
# MT (tape transport, spec 4.8): external command beside
# FS1T; binary below the 0x6000 discard buffer (load
# 0x4000, cap 0x2000).  Packed on fd.d88 with FS1T and
# tools.d88 /BIN (shell.d88 / UNI# set are full).
"$PASMO" src/mt.z80 build/mt.bin build/mt.lst
"$PASMO" src/mt_mz.z80 build/mt-mz.bin
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/mt.bin")
assert n <= 0x2000, f"mt.bin too big: {n}"
print(f"mt.bin: {n} bytes (cap 8192) PASS")
PYEOF
# PIPE (named-pipe management, spec 3.7.7): DEVCTRL
# delegate for /DEV/PIPE/<sig><seq>, packed beside MT.
"$PASMO" src/pipe.z80 build/pipe.bin build/pipe.lst
# DTERM (dumb terminal over serial, user request
# 2026-12-19; /DEV/SE + /DEV/PTY base 2026-12-25;
# Ctrl-] escape prompt with local-command / SXFER
# returning exec 2026-12-25): C program built by
# tools/ccbuild.py (src/dterm.c), packed on
# ddmap.d88 beside DEVCTRL/SXFER/.SEROVL.
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/pipe.bin")
assert n <= 0x2000, f"pipe.bin too big: {n}"
print(f"pipe.bin: {n} bytes (cap 8192) PASS")
PYEOF
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/fs1t.bin")
assert n <= 0x2800, f"fs1t.bin too big: {n}"
print(f"fs1t.bin: {n} bytes (cap 10240) PASS")
PYEOF
"$PASMO" src/mktape_mz80b.z80 build/mktape-mz80b.bin
"$PASMO" src/mktape_mz80k.z80 build/mktape-mz80k.bin
"$PASMO" src/soscrn.z80 build/soscrn.bin build/soscrn.lst
"$PASMO" src/sosfil.z80 build/sosfil.bin build/sosfil.lst
"$PASMO" src/sostst.z80 build/sostst.bin build/sostst.lst
python3 tools/mksoswrap src/soscrn.z80 src/sosfil.z80 build/soswrap.z80
"$PASMO" build/soswrap.z80 build/soswrap.bin build/soswrap.lst
"$PASMO" src/sosgst.z80 build/sosgst.bin build/sosgst.lst
"$PASMO" src/cpmbdos.z80 build/cpmbdos.bin build/cpmbdos.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/cpmbdos.bin")
assert n <= 0x2400, f"cpmbdos.bin too big: {n}"
print(f"cpmbdos.bin: {n} bytes (cap 9216) PASS")
PYEOF
"$PASMO" src/cpmwrap.z80 build/cpmwrap.bin build/cpmwrap.lst
"$PASMO" src/cpmgst.z80 build/cpmgst.bin build/cpmgst.lst
"$PASMO" src/awk.z80 build/awk.bin build/awk.lst
"$PASMO" src/sed.z80 build/sed.bin build/sed.lst
"$PASMO" src/grep.z80 build/grep.bin build/grep.lst
"$PASMO" src/wc.z80 build/wc.bin build/wc.lst
# HEAD/TAIL/SORT (2026-12-19 user request): one shared
# body src/filter.inc, FMODE selected per command.
"$PASMO" src/head.z80 build/head.bin build/head.lst
"$PASMO" src/tail.z80 build/tail.bin build/tail.lst
"$PASMO" src/sort.z80 build/sort.bin build/sort.lst
# MAN (2026-12-19 user request): manual pages from
# docs/programs, generated by tools/mkmanpages.
"$PASMO" src/man.z80 build/man.bin build/man.lst
# CAT/MORE/LESS text display (shared src/pager.inc)
"$PASMO" src/cat.z80 build/cat.bin build/cat.lst
"$PASMO" src/more.z80 build/more.bin build/more.lst
"$PASMO" src/less.z80 build/less.bin build/less.lst
# TVI (tiny vi-like editor, user request 2026-12-14):
# single buffer, no EMM; binary below DIRBUF 0x6800.
"$PASMO" src/tvi.z80 build/tvi.bin build/tvi.lst
python3 - <<'PYEOF2'
import os
n = os.path.getsize("build/tvi.bin")
assert n <= 0x2800, f"tvi.bin too big: {n}"
print(f"tvi.bin: {n} bytes (cap 10240) PASS")
PYEOF2
# TISH (small shell, ex-TSHELL; user request 2026-12-14,
# enhanced 2026-12-16): plain command line only, no EMM.
# Two parts: relocator stub at 0x4000 + body assembled at
# the resident seat 0xC600, padded to the seat capacity
# (0xC600-0xDF7F), concatenated.  Included as TISH with
# a TSHELL compatibility alias (same file).
"$PASMO" src/tshellboot.z80 build/tshellboot.bin
# Redirection hook block (src/tishhook.z80, assembled at
# 0x0700): TISH embeds the 496-byte code+state head as a
# template and copies it to the low free zone at
# setup_redir; buffers/scratch in the block are not
# copied.  See src/tishhook.inc.
"$PASMO" src/tishhook.z80 build/tishhook.bin build/tishhook.lst
head -c 496 build/tishhook.bin > build/tishhook-head.bin
"$PASMO" src/tshell.z80 build/tshell-body.bin build/tshell.lst
python3 - <<'PYEOF3'
body = open("build/tshell-body.bin", "rb").read()
assert len(body) <= 0x1980, f"tish body too big: {len(body)}"
stub = open("build/tshellboot.bin", "rb").read()
assert len(stub) == 34, f"tshell stub: {len(stub)}"
open("build/tshell.bin", "wb").write(stub + body.ljust(0x1980, b"\0"))
print(f"tshell.bin: {34 + 0x1980} bytes (body {len(body)}/6528) PASS")
PYEOF3
# TMAKE (Tiny Make, user request 2026-12-15; extended
# 2026-12-22): dependency-driven rebuilds for
# on-machine self-builds. Two phases in one file: the
# decide phase loads at 0x4000 (variables, pattern /
# suffix / built-in rules, include, conditionals) and
# embeds the recipe executor assembled at the resident
# seat 0xC600 (src/tmakeexec.z80, incbin), which it
# copies to the seat with the collected recipes so
# recipe programs load at 0x4000 and return there.
# The PM resident module (src/pmovl.z80, assembled
# at 0xF700) is embedded too; the decide phase plants
# it and the executor launches recipes through
# SYS_PM_EXEC (2026-12-24), so CC recipes return
# despite the overlay seat collision.
"$PASMO" src/tmakeexec.z80 build/tmakeexec.bin build/tmakeexec.lst
"$PASMO" -I src src/pmovl.z80 build/pmovl.bin build/pmovl.lst
"$PASMO" src/tmake.z80 build/tmake.bin build/tmake.lst
python3 - <<'PYEOF3B'
import os
exec_size = os.path.getsize("build/tmakeexec.bin")
assert exec_size + 1024 <= 0x980, f"tmake executor too big: {exec_size}"
swap_size = os.path.getsize("build/pmovl.bin")
assert swap_size <= 2048, f"pmovl module too big: {swap_size}"
size = os.path.getsize("build/tmake.bin")
assert size <= 0x3c00, f"tmake too big: {size}"
print(f"tmake.bin: {size} bytes (executor {exec_size} + recipes 1024 <= 2432 seat, PM module {swap_size}) PASS")
PYEOF3B
# PATHRUN (spec 3.7.4): PATH/LIBPATH search loader.
# Relocator stub at 0x4000 + body assembled at the
# 0x9000 seat, concatenated (the TSHELL pattern).
"$PASMO" src/pathrun.z80 build/pathrun-body.bin build/pathrun.lst
python3 - <<'PYEOF4'
import subprocess, os
body = open("build/pathrun-body.bin", "rb").read()
assert len(body) <= 0x1000, f"pathrun body too big: {len(body)}"
open("build/pathrunboot-gen.z80", "w").write(
    "PATHRUN_SIZE equ %d\n" % len(body) +
    open("src/pathrunboot.z80").read())
subprocess.run([os.environ.get("PASMO", "pasmo"),
                "build/pathrunboot-gen.z80",
                "build/pathrunboot.bin"], check=True)
stub = open("build/pathrunboot.bin", "rb").read()
assert len(stub) == 34, f"pathrun stub: {len(stub)}"
open("build/pathrun.bin", "wb").write(stub + body)
print(f"pathrun.bin: {34 + len(body)} bytes (body {len(body)}/4096) PASS")
PYEOF4
# USE (driver install / stop / detach, 2026-12-23):
# relocator stub at 0x4000 + body assembled at the
# 0x7D00 staging seat; USE loads drivers itself
# (PATHRUN -x seat overlaps the pool directory),
# so drivers stay plain installers.  GTLEDIT is
# the seat-image form.
# Packed on tos.d88 (with RMM/BLINK),
# ddmap.d88 (USELOOP sibling) and tools.d88.
"$PASMO" src/use.z80 build/use-body.bin build/use.lst
python3 - <<'PYEOF4U'
import subprocess, os
body = open("build/use-body.bin", "rb").read()
assert len(body) <= 0x1300, f"use body too big: {len(body)}"
open("build/useboot-gen.z80", "w").write(
    "USE_SIZE equ %d\n" % len(body) +
    open("src/useboot.z80").read())
subprocess.run([os.environ.get("PASMO", "pasmo"),
                "build/useboot-gen.z80",
                "build/useboot.bin"], check=True)
stub = open("build/useboot.bin", "rb").read()
assert len(stub) == 34, f"use stub: {len(stub)}"
open("build/use.bin", "wb").write(stub + body)
print(f"use.bin: {34 + len(body)} bytes (body {len(body)}/4864) PASS")
PYEOF4U
# DDMAP / DDHELLO / DDTST (dd-mmap resident form,
# spec 3.7.8): whole-memory MM0: ledger (256 blocks,
# reservation entries tile the 64KB, meta v3 at
# 0x1A00), EM0: 512KB / EM1: /
# GR0: bitmap devices, execution-time TOSR
# relocation, CFIO stream overlay proof (DDTST).
# DDHELLO is the stub-less TOSR sample generated by
# mkreloc (origin 0xBC00); it prints its own load
# page.  Packed on the dedicated ddmap.d88 exhibit
# disk (fd.d88 / UNI# have no room).
"$PASMO" src/ddmap.z80 build/ddmap.bin build/ddmap.lst
"$PASMO" src/ddtst.z80 build/ddtst.bin build/ddtst.lst
"$PASMO" src/ddhello.z80 build/ddhello.bin build/ddhello.lst
# HEAPDEMO: TOSR heap consumer sample (spec 5.3/5.4,
# shelf B10): mkreloc --heap 4 stub-less TOSR image
# (origin 0x0700) whose trailer asks for 4 heap
# blocks (heap-required bit6); PATHRUN -x / DDMAP
# exec provide the zeroed heap and entry registers.
"$PASMO" src/heapdemo.z80 build/heapdemo.bin build/heapdemo.lst
# OVLMGR / OVLHELLO (OVLS overlay structure, spec
# 3.7.8): file header + overlay header table +
# same-size module slots; OVLMGR swaps a module into
# an MM0: high-zone pin seat (DDMAP overlay) and
# calls it.  OVLHELLO is the second TOSR sample.
"$PASMO" src/ovlmgr.z80 build/ovlmgr.bin build/ovlmgr.lst
# PAGEBIN / PAGEDEMO (paging binary, tech-22): PGB1
# container, 2KB pages, 8KB window, cooperative gate
# at 0x4003.  Demo image is 40 pages (80KB+) to prove
# execution beyond 64KB through the window.
"$PASMO" src/pagebin.z80 build/pagebin.bin build/pagebin.lst
python3 tools/mkpage demo build/pagedemo.pgb
python3 tools/mkpage verify build/pagedemo.pgb
"$PASMO" src/ovlhello.z80 build/ovlhello.bin build/ovlhello.lst
# OVLDEMO body (OVLA overlay-attached single file,
# spec 3.7.8): flat 0x4000 proof body; mkovl attach
# below wraps it with the DDHELLO/OVLHELLO modules
# into one file for ddmap.d88.
"$PASMO" src/ovldemo.z80 build/ovldemo.bin build/ovldemo.lst
# RRELDEMO: RREL (RST 18H relative jump/call) sample,
# assembled at org 0 via src/rrel.inc (spec 5.9); runs
# unmodified at any load address.
"$PASMO" src/rreldemo.z80 build/rreldemo.bin build/rreldemo.lst
# PROCMGR / PROCSAMP (process image file form, spec
# 3.7.8): a process is one MM0: kind-7 file (PROC
# header + body + heap + stack); cooperative yield
# at 4003H checkpoints it, resume restores it.
"$PASMO" src/procmgr.z80 build/procmgr.bin build/procmgr.lst
"$PASMO" src/procsamp.z80 build/procsamp.bin build/procsamp.lst
# PROCLOOP: never-yielding busy-loop sample; with
# PROCMGR SLICE=n the CTC tick preempts it (B8).
"$PASMO" src/procloop.z80 build/procloop.bin build/procloop.lst
PASMO="$PASMO" python3 tools/mkreloc ddhello.z80 ddhello.inc \
    build/ddhello.bin build/ddhello.tosr
PASMO="$PASMO" python3 tools/mkreloc heapdemo.z80 heapdemo.inc \
    build/heapdemo.bin build/heapdemo.tosr --heap 4 --pure
PASMO="$PASMO" python3 tools/mkreloc ovlhello.z80 ovlhello.inc \
    build/ovlhello.bin build/ovlhello.tosr
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/ddmap.bin")
assert n <= 0x3800, f"ddmap.bin too big: {n}"
print(f"ddmap.bin: {n} bytes (cap 14336) PASS")
PYEOF
# TAR (roadmap 85): ustar + LZRC; the binary must stay
# below the DIRBUF/IDXBUF seats at 0x7800/0x7900.
"$PASMO" src/tar.z80 build/tar.bin build/tar.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/tar.bin")
assert n <= 0x3800, f"tar.bin too big: {n}"
print(f"tar.bin: {n} bytes (cap 14336) PASS")
PYEOF
# COPY (file copy between drives + whole-FD sector copy):
# the binary must stay below the DIRBUF/IDXBUF seats at
# 0x6800/0x6900 (load 0x4000, cap 0x2800).
"$PASMO" src/copy.z80 build/copy.bin build/copy.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/copy.bin")
assert n <= 0x2800, f"copy.bin too big: {n}"
print(f"copy.bin: {n} bytes (cap 10240) PASS")
PYEOF
# REN (rename in place, all formats): the binary must
# stay below the 0x7000 buffer block (load 0x4000,
# cap 0x3000).
"$PASMO" src/ren.z80 build/ren.bin build/ren.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/ren.bin")
assert n <= 0x3000, f"ren.bin too big: {n}"
print(f"ren.bin: {n} bytes (cap 12288) PASS")
PYEOF
# TLINK (roadmap 189, on-machine TOSOBJ 1 linker;
# TOSAR 1 archive pull added with SAR, TOSR -r and
# RELB records 2026-12-18): the binary must stay
# below its DIRBUF seat at 0x6800 (load 0x4000, cap
# 0x2800); buffers/window/tables share 0x6800..0xCFFF
# and large images stage in EMM (see src/tlink.z80).
"$PASMO" src/tlink.z80 build/tlink.bin build/tlink.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/tlink.bin")
assert n <= 0x2800, f"tlink.bin too big: {n}"
print(f"tlink.bin: {n} bytes (cap 10240) PASS")
PYEOF
# SAR (Small AR, TOSAR 1 object archiver): the binary
# must stay below its DIRBUF seat at 0x6000 (load
# 0x4000, cap 0x2000); reader/writer sector buffers
# sit at 0x6200/0x6300 (see src/sar.z80).
"$PASMO" src/sar.z80 build/sar.bin build/sar.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/sar.bin")
assert n <= 0x2000, f"sar.bin too big: {n}"
print(f"sar.bin: {n} bytes (cap 8192) PASS")
PYEOF
# NEWFILE (roadmap 134, zero-size file creation): the
# binary must stay below the DIRBUF/IDXBUF seats at
# 0x6800/0x6900 (load 0x4000, cap 0x2800).
"$PASMO" src/newfile.z80 build/newfile.bin build/newfile.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/newfile.bin")
assert n <= 0x2800, f"newfile.bin too big: {n}"
print(f"newfile.bin: {n} bytes (cap 10240) PASS")
PYEOF
"$PASMO" src/rmm.z80 build/rmm.bin build/rmm.lst
"$PASMO" src/blink.z80 build/blink.bin build/blink.lst
"$PASMO" src/keymon.z80 build/keymon.bin build/keymon.lst
# IME (roadmap 139, romaji -> halfwidth katakana):
# resident body in the named MM pool, HOOKSV
# registrant (KEYIN/CONOUT priority 100 + GETLIN
# ownership when free; legacy self-patch fallback
# without HOOKSV), dictionary copy in EMM. Packed
# on shell.d88 / uni.d88 (fallback path) and
# uni3.d88 (with HOOKSV/JCON).
"$PASMO" src/ime.z80 build/ime.bin build/ime.lst
"$PASMO" src/imetest.z80 build/imetest.bin build/imetest.lst
"$PASMO" src/gramon.z80 build/gramon.bin build/gramon.lst
"$PASMO" src/gramoff.z80 build/gramoff.bin build/gramoff.lst
# WIDTH (roadmap 232): text column mode switch 40/80 via
# SYS_DISP_MODE; no argument reports the current width.
"$PASMO" src/width.z80 build/width.bin build/width.lst
# RESCTL: TMSH i/n/z (RAMDISK backing / MM pool images /
# EMM pool name layer) as an external command, so TSHELL
# and TSCMSH reach the same resource management. The
# TMSH built-ins stay. Packed on shell.d88 and uni3.d88
# (with GRAMSV/GWDRV/HOOKSV); uni.d88 is exactly full.
# SYSTST/IMETEST moved uni3 -> uni2 to make room;
# FILER differential redraw grew FILER.SCM by 2 blocks and
# overflowed uni2, so IMETEST/SYSTST (proof) moved to
# fd.d88 (2026-12-17).
"$PASMO" --equ KCFG_RAMDISK_NOVEL64=$KCFG_RAMDISK_NOVEL64 \
    src/resctl.z80 build/resctl.bin build/resctl.lst
# MON: standalone monitor. TMSH keeps only D + G/J
# (minimal rescue); E/M moved here, U disassembles
# through the shared decode core. Packed on fd.d88
# only for now (shell.d88 free 3 records, UNI# set 0).
"$PASMO" src/mon.z80 build/mon.bin build/mon.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/mon.bin")
assert n <= 0x2800, f"mon.bin too big: {n} (tool zone)"
print(f"mon.bin: {n} bytes (cap 10240) PASS")
PYEOF
# INIT (init separation): front header + relocator stub
# (src/initboot.z80) + body assembled at the 08000h seat
# (src/init.z80), concatenated at exact size. The nucleus
# loads .INIT as the front when present, else .SHELL.
"$PASMO" src/init.z80 build/init-body.bin build/init.lst
python3 - <<'PYEOF_INIT'
import os, subprocess
body = open("build/init-body.bin", "rb").read()
assert len(body) <= 0x800, f"init body too big: {len(body)}"
subprocess.run([os.environ.get("PASMO", "pasmo"),
                "--equ", f"INIT_BODY_SIZE={len(body)}",
                "src/initboot.z80", "build/initboot.bin"],
               check=True)
stub = open("build/initboot.bin", "rb").read()
open("build/init.bin", "wb").write(stub + body)
print(f"init.bin: {len(stub) + len(body)} bytes "
      f"(stub {len(stub)} + body {len(body)}/2048) PASS")
PYEOF_INIT
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/resctl.bin")
# TMSH TOS specification (2026-12-21): RESCTL carries
# the shared pool auto-grow / compaction code
# (src/poolgrow.inc, PG_FULL) so n s / i m grow the
# pool and n f returns spare blocks to MM0: exactly as
# the TMSH front does; cap 3328 -> 4608 (18 records,
# including the HISTMOD eviction exception in the
# pool-grow guard).
assert n <= 4608, f"resctl.bin too big: {n} (18 records)"
print(f"resctl.bin: {n} bytes (cap 4608) PASS")
PYEOF
# RGCS (user request 2026-12-15): PCG / gaiji editor.
# Edits the GAIJI8 file on the machine (ku 85..94);
# raw-dump import/export links tools/mkgaiji.
# Packed on uni3.d88 and mdv.d88 (the gaiji consumer
# disk); shell.d88 is exactly full.
"$PASMO" src/rgcs.z80 build/rgcs.bin build/rgcs.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/rgcs.bin")
assert n <= 0x2800, f"rgcs.bin too big: {n}"
print(f"rgcs.bin: {n} bytes (cap 10240) PASS")
PYEOF
# CAPSUM / CAPDET (roadmap 94): capability summary/detail
# drivers, independent of each other (src/capdef.inc).
"$PASMO" src/capsum.z80 build/capsum.bin build/capsum.lst
"$PASMO" src/capdet.z80 build/capdet.bin build/capdet.lst
# SYSTST (roadmap 247): RST 08H system-call layer proof;
# number-form IOCS + file-layer round trip, no SHLSVC.
"$PASMO" src/systst.z80 build/systst.bin build/systst.lst
# FSMVEN / FS2MOD / FS2UTL / FS2TST (FSMOD frame, spec
# 3.7.3; FS1 ver.1, spec 3.7.2): the veneer overlay
# (DBGOVL seat 0xEFA0, 1632 bytes; registry/probe/
# dispatch/compat), the ver.1 module and its formatter
# (driver area 0xD000, 3968-byte usable; seat shared
# with EPOOL), and the acceptance proof. FSMTST/FSMPRF
# plus a test-registry veneer prove a second format
# rides the frame (build/fsmod-test.d88 below).
"$PASMO" -I src src/fsmven.z80 build/fsmven.bin build/fsmven.lst
"$PASMO" --equ FSM_REG_TEST=1 -I src src/fsmven.z80 build/fsmven-test.bin
"$PASMO" -I src src/fs2mod.z80 build/fs2mod.bin build/fs2mod.lst
"$PASMO" -I src src/fs2wrt.z80 build/fs2wrt.bin build/fs2wrt.lst
"$PASMO" -I src src/fs2utl.z80 build/fs2utl.bin build/fs2utl.lst
# FS1MOD / FS1UTL (FS1 one-level hierarchy, spec 3.7.9,
# format ID 6): main + utility overlay on the FSMOD frame.
"$PASMO" -I src src/fs1mod.z80 build/fs1mod.bin build/fs1mod.lst
"$PASMO" -I src src/fs1utl.z80 build/fs1utl.bin build/fs1utl.lst
"$PASMO" -I src src/fs1wrt.z80 build/fs1wrt.bin build/fs1wrt.lst
"$PASMO" -I src src/fs2tst.z80 build/fs2tst.bin build/fs2tst.lst
# CPMOD / CPMTST (foreign CP/M format, spec 3.7.3 ID 2
# / 3.8 X1-2D DPB): the module rides the FSMOD frame
# with one registry row; CPMTST is its destructive-FD
# acceptance proof (scratch image only).
"$PASMO" -I src src/cpmod.z80 build/cpmod.bin build/cpmod.lst
"$PASMO" -I src src/cpmtst.z80 build/cpmtst.bin build/cpmtst.lst
# FATMOD / FATUTL / FATTST (foreign DOS-FAT16 format,
# spec 3.7.3 ID 3 / 3.8 TOSFAT16): main + utility
# modules on the FSMOD frame (registered before CPMOD:
# the BPB claim is deterministic); FATTST is the
# destructive-FD acceptance proof (scratch image only).
"$PASMO" -I src src/fatmod.z80 build/fatmod.bin build/fatmod.lst
"$PASMO" -I src src/fatutl.z80 build/fatutl.bin build/fatutl.lst
"$PASMO" -I src src/fattst.z80 build/fattst.bin build/fattst.lst
# SOSMOD / SOSUTL / SOSMTST (foreign S-OS format, spec
# 3.7.3 ID 4 / 3.8 Hu-BASIC family): main + utility
# modules on the FSMOD frame (registered before CPMOD:
# the "Sys" signature claim is deterministic); SOSMTST
# is the destructive-FD acceptance proof (scratch only).
"$PASMO" -I src src/sosmod.z80 build/sosmod.bin build/sosmod.lst
"$PASMO" -I src src/sosutl.z80 build/sosutl.bin build/sosutl.lst
"$PASMO" -I src src/sosmtst.z80 build/sosmtst.bin build/sosmtst.lst
# MNXMOD + overlays / MNXTST (foreign minix-fs, spec
# 3.7.3 ID 5 / 3.8): main + entry-class overlays
# (MNXUTL enum, MNXWRT alloc, MNXCMT commit, MNXDEL
# delete/rmdir, MNXMKL mkdir/link, MNXFMT format,
# MNXRB rename/rebuild) on the FSMOD frame (registered
# before CPMOD: the superblock magic claim is
# deterministic); MNXTST is the destructive-FD
# acceptance proof (it formats/writes a minix volume
# on the scratch image, then reads a host-created one
# after a disk swap).
"$PASMO" -I src src/mnxmod.z80 build/mnxmod.bin build/mnxmod.lst
"$PASMO" -I src src/mnxutl.z80 build/mnxutl.bin build/mnxutl.lst
"$PASMO" -I src src/mnxwrt.z80 build/mnxwrt.bin build/mnxwrt.lst
"$PASMO" -I src src/mnxcmt.z80 build/mnxcmt.bin build/mnxcmt.lst
"$PASMO" -I src src/mnxdel.z80 build/mnxdel.bin build/mnxdel.lst
"$PASMO" -I src src/mnxmkl.z80 build/mnxmkl.bin build/mnxmkl.lst
"$PASMO" -I src src/mnxfmt.z80 build/mnxfmt.bin build/mnxfmt.lst
"$PASMO" -I src src/mnxrb.z80 build/mnxrb.bin build/mnxrb.lst
"$PASMO" -I src src/mnxtst.z80 build/mnxtst.bin build/mnxtst.lst
"$PASMO" -I src src/fsmtst.z80 build/fsmtst.bin build/fsmtst.lst
"$PASMO" -I src src/fsmprf.z80 build/fsmprf.bin build/fsmprf.lst
python3 - <<'PYEOF'
import os, re, sys
for name, cap in (("fsmven", 1792), ("fsmven-test", 1792),
                  ("fs2mod", 3968), ("fs2utl", 3968), ("fs2wrt", 3968),
                  ("fs1mod", 3968), ("fs1utl", 3968), ("fs1wrt", 3968),
                  ("cpmod", 3968), ("fatmod", 3968),
                  ("fatutl", 3968), ("sosmod", 3968),
                  ("sosutl", 3968), ("mnxmod", 3968),
                  ("mnxutl", 3968), ("mnxwrt", 3968),
                  ("mnxcmt", 3968), ("mnxdel", 3968),
                  ("mnxmkl", 3968), ("mnxfmt", 3968),
                  ("mnxrb", 3968), ("fsmtst", 3968)):
    n = os.path.getsize(f"build/{name}.bin")
    if n > cap:
        sys.exit(f"{name}.bin {n} bytes exceeds its seat ({cap})")
    print(f"{name}.bin: {n} bytes (seat {cap})")
# FSMOD header/registry cross-check (spec 3.7.3): every
# registry row in fsmven.z80 must match its module
# header (magic/ABI/format ID/caps), formatter rows
# must immediately follow their main row, and the
# veneer header must be FSMV/ABI 1.
mods = {"FS2MOD": "fs2mod", "FS2UTL": "fs2utl", "FS2WRT": "fs2wrt",
        "FS1MOD": "fs1mod", "FS1UTL": "fs1utl", "FS1WRT": "fs1wrt",
        "CPMMOD": "cpmod",
        "FATMOD": "fatmod", "FATUTL": "fatutl",
        "SOSMOD": "sosmod", "SOSUTL": "sosutl",
        "MNXMOD": "mnxmod", "MNXUTL": "mnxutl",
        "MNXWRT": "mnxwrt", "MNXCMT": "mnxcmt",
        "MNXDEL": "mnxdel", "MNXMKL": "mnxmkl",
        "MNXFMT": "mnxfmt", "MNXRB": "mnxrb",
        "FSMMOD": "fsmtst"}
src = open("src/fsmven.z80").read()
# Main rows are 6 bytes (id, caps, mode, 3-char name
# prefix; "MOD" follows); overlay rows are 5 bytes
# (id, entry-class caps, 3-char name suffix; the
# prefix comes from the main row) and must
# immediately follow their main row or another
# overlay of the same format.  19 production rows
# plus the FSM_REG_TEST row.
rows = []
main_prefix = ""
for m in re.finditer(r"db\s+(\d+|07fh),\s+(0[0-9a-f]+h)"
                     r"(,\s+\d+)?[^\n]*\n"
                     r"(?:\s*;[^\n]*\n)*"
                     r"\s+db\s+\"([A-Z0-9]+) *\"", src):
    fid = 0x7f if m.group(1) == "07fh" else int(m.group(1))
    is_main = m.group(3) is not None
    name = m.group(4)
    if is_main:
        main_prefix = name
        name = name + "MOD"
    else:
        name = main_prefix + name
    rows.append((fid, int(m.group(2)[:-1], 16), name,
                 is_main))
if len(rows) != 20:
    sys.exit(f"fsmven registry: {len(rows)} rows parsed, want 20")
prev = None
for fid, caps, name, is_main in rows:
    data = open(f"build/{mods[name]}.bin", "rb").read()
    hdr = (data[0:4], data[4], data[5], data[6], data[7])
    if hdr[0] != b"FSMD" or hdr[1] != 1 or hdr[2] != fid or hdr[3] != caps:
        sys.exit(f"{name}: header {hdr} != registry id={fid} caps={caps:#x}")
    if not is_main and (prev is None or prev[0] != fid):
        sys.exit(f"{name}: overlay row does not follow its main row")
    if not 8 + 3 * hdr[4] <= len(data):
        sys.exit(f"{name}: entry table overruns the module")
    prev = (fid, caps)
# fsm_ovl_setup scans the minix overlay caps column
# (registry + 61, 5-byte stride) as the stash-slot
# order table: pin the row order it depends on.
mnx_caps = [caps for fid, caps, name, is_main in rows
            if fid == 5 and not is_main]
if mnx_caps != [0x02, 0x40, 0x50, 0x44, 0x41, 0x80, 0x82]:
    sys.exit(f"minix overlay row order {mnx_caps} breaks "
             "the fsm_ovl_setup slot scan")
ven = open("build/fsmven.bin", "rb").read()
if ven[0:4] != b"FSMV" or ven[4] != 1:
    sys.exit("fsmven.bin: bad veneer header")
print("FSMOD header/registry cross-check PASS")
PYEOF
# GWDRV / GWTST (roadmap 192, GRAM window driver):
# pool-seat module at 0x9000 (4 KB window in image)
# plus its proof program.
"$PASMO" src/gwdrv.z80 build/gwdrv.bin build/gwdrv.lst
"$PASMO" src/gwtst.z80 build/gwtst.bin build/gwtst.lst
# GRAMSV / GRMTST (roadmap 193, GRAM resource layer):
# pool-seat module at 0x9000 plus its proof program.
# Packed on uni3.d88 only: shell.d88 is exactly full
# (1280 records; PAGE.TXT sample moved off shell.d88
# in the 80-column consumer follow-up, still on uni.d88),
# as with GWDRV's first
# landing the UNI# set is the carrier until a
# redistribution (roadmap 19 judgement).
"$PASMO" src/gramsv.z80 build/gramsv.bin build/gramsv.lst
"$PASMO" src/grmtst.z80 build/grmtst.bin build/grmtst.lst
# HOOKSV / HOOKTST (hook manager v2, spec 2.15):
# module-side JP-resource manager (8 descriptors,
# 16 shared stage slots; KEYIN/CONOUT/cursor
# chains, GETLIN single ownership, POLLVEC
# declared RMM-owned) plus its dummy-registrant
# proof. Packed on uni3.d88 with RMM/GRAMSV.
"$PASMO" src/hooksv.z80 build/hooksv.bin build/hooksv.lst
"$PASMO" src/hooktst.z80 build/hooktst.bin build/hooktst.lst
python3 - <<'PY'
import re, sys
lst = open("build/hooksv.lst").read()
def sym(name):
    m = re.search(rf"^{name}\s+EQU\s+([0-9A-F]+)H", lst, re.M)
    return int(m.group(1), 16)
body = sym("inst_body_end") - sym("inst_body")
if body > 1536:
    sys.exit(f"hooksv resident body {body} bytes exceeds 6 pool blocks (1536)")
print(f"hooksv resident body: {body} bytes (6 pool blocks)")
PY
# HDDRV / HDDTST (SASI HDD driver layer, spec
# 2.17): module-side block driver for the I/O page
# 0x0E SASI host adapter (xmil device, image via
# XMIL_HDD_IMAGE), RMM shape, nucleus untouched,
# plus its pattern/range/FS1/marker proof. Packed
# on uni3.d88 with HOOKSV.
"$PASMO" src/hddrv.z80 build/hddrv.bin build/hddrv.lst
"$PASMO" src/hddtst.z80 build/hddtst.bin build/hddtst.lst
# HDFTST (2026-12-23, HD0: file layer): FS2 services on
# drive 3 proof, packed on fd.d88 beside HDDTST.
"$PASMO" -I src src/hdftst.z80 build/hdftst.bin build/hdftst.lst
python3 - <<'PY'
import re, sys
lst = open("build/hddrv.lst").read()
def sym(name):
    m = re.search(rf"^{name}\s+EQU\s+([0-9A-F]+)H", lst, re.M)
    return int(m.group(1), 16)
body = sym("inst_body_end") - sym("inst_body")
if body > 768:
    sys.exit(f"hddrv resident body {body} bytes exceeds 3 pool blocks (768)")
print(f"hddrv resident body: {body} bytes (3 pool blocks)")
PY
# MMLDRV / MMLTST (MML music driver, spec 2.18):
# module-side MML interpreter/scheduler for the
# three PSG channels over the PSG core-service
# layer (250); CTC channel 0 IM 2 tick when the
# CTC answers, consumer polling tick otherwise.
# RMM shape, nucleus untouched, plus its proof.
# Packed on uni3.d88 with HOOKSV.
"$PASMO" src/mmldrv.z80 build/mmldrv.bin build/mmldrv.lst
"$PASMO" src/mmltst.z80 build/mmltst.bin build/mmltst.lst
# MATCH3 (Match 3 tiles Unlimited): first PCG-layer
# and MMLDRV consumer.  Packed on uni3.d88 with MMLDRV.
"$PASMO" src/match3.z80 build/match3.bin build/match3.lst
# GGTST: proof for GGDRV (src/ggdrv.inc), the game
# graphics library (additional form, nucleus
# untouched).  Packed on fd.d88 with the other
# proofs: uni3.d88 has 1 free record, GGTST needs 8.
"$PASMO" src/ggtst.z80 build/ggtst.bin build/ggtst.lst
# GFXDRV/GFXSET/GFXTST (inventory B20): font /
# graphic / text-display drivers.  The module is a
# 9000h pool module (3159 bytes, GWDRV shape; the
# bodies fit neither nucleus nor the EFA0 seat),
# GFXSET installs it and applies GFX.CFG, GFXTST is
# the proof, GFXCTL is the DEVCTRL delegate face
# (DEVCTRL's body covers the 9000h seat, so it
# cannot load or call the driver itself).
# Packed on ddmap.d88 beside DEVCTRL.
"$PASMO" -I src src/gfxdrv.z80 build/gfxdrv.bin build/gfxdrv.lst
"$PASMO" src/gfxset.z80 build/gfxset.bin build/gfxset.lst
"$PASMO" src/gfxtst.z80 build/gfxtst.bin build/gfxtst.lst
python3 - <<'PYEOF'
import os, sys
n = os.path.getsize("build/gfxdrv.bin")
if n > 0x4000:
    sys.exit(f"gfxdrv.bin {n} bytes exceeds the 9000h pool seat")
print(f"gfxdrv.bin: {n} bytes (pool seat)")
PYEOF
# SEDRV / SETST (sound-effect driver, spec 2.19):
# module-side effect voice separate from MMLDRV,
# stealing one PSG channel (default 2) with
# last-wins overwrite, over the PSG core-service
# layer (250); consumer polling tick. RMM shape,
# nucleus untouched, plus its proof. Packed on
# fd.d88 with the other proofs: uni3.d88 has 1
# free record, SEDRV+SETST need 13. .EPOOL joined
# fd.d88 with them: the name service lives in
# .EPOOL (spec 2.8), so without it no resident
# installer (SEDRV, RMM family) can install when
# booting from fd.d88 alone.
"$PASMO" src/sedrv.z80 build/sedrv.bin build/sedrv.lst
"$PASMO" src/setst.z80 build/setst.bin build/setst.lst
python3 - <<'PYEOF'
import re, sys
lst = open("build/sedrv.lst").read()
def sym(name):
    m = re.search(rf"^{name}\s+EQU\s+([0-9A-F]+)H", lst, re.M)
    return int(m.group(1), 16)
body = sym("inst_body_end") - sym("inst_body")
if body > 5 * 256:
    sys.exit(f"sedrv resident body {body} bytes exceeds 5 pool blocks (1280)")
print(f"sedrv resident body: {body} bytes (5 pool blocks)")
PYEOF
# VSHOOT (vertical shooter, novel ep.21): the
# second exhibit game, on GGDRV (src/ggdrv.inc)
# + SEDRV (src/selib.inc).  Packed on fd.d88 with
# SEDRV/GGTST: the UNI# set has no room (uni/uni2
# full, uni3 1 free record; VSHOOT needs 22), and
# fd.d88 is where its sound driver already lives,
# so one disk boots, installs SEDRV and plays.
# The GGDRV double buffer sits at 0x7000, so the
# binary must end below it.
"$PASMO" src/vshoot.z80 build/vshoot.bin build/vshoot.lst
python3 - <<'PYEOF'
import re, sys
lst = open("build/vshoot.lst").read()
m = re.search(r"^vs_end\s+EQU\s+([0-9A-F]+)H", lst, re.M)
end = int(m.group(1), 16)
if end > 0x7000:
    sys.exit(f"vshoot ends at {end:#x}, past the 0x7000 GGDRV buffer")
print(f"vshoot end: {end:#x} (below 0x7000 buffer)")
PYEOF
python3 - <<'PY'
import re, sys
lst = open("build/mmldrv.lst").read()
def sym(name):
    m = re.search(rf"^{name}\s+EQU\s+([0-9A-F]+)H", lst, re.M)
    return int(m.group(1), 16)
body = sym("inst_body_end") - sym("inst_body")
if body + 3 * 256 > 13 * 256:
    sys.exit(f"mmldrv resident body {body} bytes + buffers exceeds 13 pool blocks (3328)")
print(f"mmldrv resident body: {body} bytes + 768 buffer (13 pool blocks)")
PY
# JCON / JCONTST (Japanese console driver): HOOKSV
# registrant (CONOUT stage + GETLIN ownership +
# KEYIN marker stage), shadow segment, MISAKI8
# two-cell glyphs, SKK over the shared KJDICT.
# Packed on uni3.d88 with HOOKSV.
"$PASMO" src/jcon.z80 build/jcon.bin build/jcon.lst
asm_m4 jcontst
python3 - <<'PY'
import re, sys
lst = open("build/jcon.lst").read()
def sym(name):
    m = re.search(rf"^{name}\s+EQU\s+([0-9A-F]+)H", lst, re.M)
    return int(m.group(1), 16)
body = sym("inst_body_end") - sym("inst_body")
if body > 20 * 256:
    sys.exit(f"jcon resident body {body} bytes exceeds 20 pool blocks (5120)")
print(f"jcon resident body: {body} bytes (20 pool blocks)")
PY
# RDGTST (roadmap 194, GRAM composite RAMDISK proof):
# run after I G 100; packed on uni3.d88 with GRAMSV/GWDRV.
"$PASMO" src/rdgtst.z80 build/rdgtst.bin build/rdgtst.lst
# STDIOTST (roadmap 103, stdio hook library demo):
# packed on uni3.d88 only since the hook-consumer
# migration (IME/STDIOTST growth overflowed the
# exactly-full shell.d88; the fallback path is
# exercised by running it before HOOKSV install).
# src/stdiolib.inc registers with HOOKSV (priority
# 200, fallback self-patch without it); the demo
# proves console/capture/feed/restore plus, on the
# manager path, non-LIFO removal not orphaning a
# later stage.
"$PASMO" src/stdiotst.z80 build/stdiotst.bin build/stdiotst.lst
# RAYDEMO (ep.41 bf16 raytrace library, src/bf16.inc):
# demo + self-check at 0x4000; its bf16 tables occupy
# 0x4E80..0x8FFF at run time, so the image must fit
# below 0x4E80 (3712 bytes).  Packed on uni3.d88 only
# (shell.d88 is exactly full).
"$PASMO" src/raydemo.z80 build/raydemo.bin build/raydemo.lst
python3 - <<'PY'
import os, sys
n = os.path.getsize("build/raydemo.bin")
if n > 0xe80:
    sys.exit(f"raydemo.bin {n} bytes exceeds the 0x4E80 table area (3712)")
print(f"raydemo.bin: {n} bytes (below the 0x4E80 table area)")
PY
# WICS (ep.14 integer interpreter, compatible subset):
# interpreter at 0x4000, source buffer 0x7000-0x8FFF,
# CFIO loader scratch at 0x6E00, so the image must fit
# below 0x6E00 (11776 bytes).  Packed on uni3.d88 only
# (shell.d88 is exactly full), with CFIO and SAMPLE.WIC.
"$PASMO" src/wics.z80 build/wics.bin build/wics.lst
python3 - <<'PY'
import os, sys
n = os.path.getsize("build/wics.bin")
if n > 0x2e00:
    sys.exit(f"wics.bin {n} bytes exceeds the 0x6E00 scratch area (11776)")
print(f"wics.bin: {n} bytes (below the 0x6E00 scratch area)")
PY
# WICSC (ep.14 WICS compiler): the runtime template
# (src/wicsrt.z80, assembled for 0x4000) is incbin'ed
# into the compiler, which prepends it to every
# generated program.  Compiler image also capped
# below the 0x6E00 scratch area.  uni3.d88 only.
"$PASMO" src/wicsrt.z80 build/wicsrt.bin build/wicsrt.lst
"$PASMO" src/wicsc.z80 build/wicsc.bin build/wicsc.lst
python3 - <<'PY'
import os, sys
n = os.path.getsize("build/wicsc.bin")
if n > 0x2e00:
    sys.exit(f"wicsc.bin {n} bytes exceeds the 0x6E00 scratch area (11776)")
r = os.path.getsize("build/wicsrt.bin")
print(f"wicsc.bin: {n} bytes (runtime template {r} bytes, below the 0x6E00 scratch area)")
PY
# DBGOVL (roadmap 109): the debug stub's loaded part.  The
# resident core stays in the nucleus; the overlay is loaded
# to its seat 0xEFA0 when X starts the stub.  It must fit
# the seat (0xEFA0..0xFFFF = 1632 bytes).
"$PASMO" -I src src/dbgovl.z80 build/dbgovl.bin build/dbgovl.lst
python3 - <<'PY'
import os, sys
n = os.path.getsize("build/dbgovl.bin")
if n > 0x660:
    sys.exit(f"dbgovl.bin {n} bytes exceeds the 0xEFA0 seat (1632)")
print(f"dbgovl.bin: {n} bytes (seat 1632)")
PY
# SYSOVL (2026-12-19): display-layer system overlay
# (PCG_DEF writer + DISP_MODE switch bodies) for the
# 0xEFA0 seat, mutually evicting with DBGOVL/FSMVEN.
# The nucleus keeps only the trampoline; the seat cap
# is the same 1632 bytes.
"$PASMO" -I src src/sysovl.z80 build/sysovl.bin build/sysovl.lst
python3 - <<'PYEOF'
import os, sys
n = os.path.getsize("build/sysovl.bin")
if n > 0x660:
    sys.exit(f"sysovl.bin {n} bytes exceeds the 0xEFA0 seat (1632)")
print(f"sysovl.bin: {n} bytes (seat 1632)")
PYEOF
# SEROVL (2026-12-22 kernel-core diet): serial IOCS
# (SIN/SOUT/SPOLL) + BEEP bodies for the 0xEFA0 seat,
# mutually evicting with DBGOVL/FSMVEN/SYSOVL. The
# nucleus keeps only the IOCS stubs; overlay absent
# from both drives is the defined failure (carry).
# Packed beside .SYSOVL (shell/fd/pagebin/UNI# set;
# root.d88 has 0 free records and does not carry it)
# plus the serial consumer disks ep56/tos/yahbi.
"$PASMO" -I src src/serovl.z80 build/serovl.bin build/serovl.lst
python3 - <<'PYEOF2'
import os, sys
n = os.path.getsize("build/serovl.bin")
if n > 0x660:
    sys.exit(f"serovl.bin {n} bytes exceeds the 0xEFA0 seat (1632)")
print(f"serovl.bin: {n} bytes (seat 1632)")
PYEOF2
# SCHOVL (2026-12-23 kernel function separation): the
# cooperative scheduler body for the 0xEFA0 seat,
# mutually evicting with DBGOVL/FSMVEN/SYSOVL/SEROVL.
# The nucleus keeps only the SVC_SCHED stub; overlay
# absent from both drives is the defined failure
# (carry). Packed beside .SEROVL except on the
# serial-only ep56/yahbi disks (no scheduler consumer;
# root.d88 has 0 free records and does not carry it).
"$PASMO" -I src src/schovl.z80 build/schovl.bin build/schovl.lst
python3 - <<'PYEOF3'
import os, sys
n = os.path.getsize("build/schovl.bin")
if n > 0x660:
    sys.exit(f"schovl.bin {n} bytes exceeds the 0xEFA0 seat (1632)")
print(f"schovl.bin: {n} bytes (seat 1632)")
PYEOF3
"$PASMO" src/newasm.z80 build/newasm.bin build/newasm.lst
python3 - <<'PY'
import os, sys
n = os.path.getsize("build/newasm.bin")
if n >= 11264:
    sys.exit(f"newasm.bin {n} bytes exceeds the 0x4000-0x6c00 frame (11264, EXT/PUB/TOSOBJ)")
print(f"newasm.bin: {n} bytes (frame 11264)")
PY
"$PASMO" -I src src/sced.z80 build/sced.bin build/sced.lst
"$PASMO" --equ KJ_ED=1 -I src src/sced.z80 build/ksced.bin build/ksced.lst
"$PASMO" src/kjovl.z80 build/kjovl.bin build/kjovl.lst
"$PASMO" -I src src/mced.z80 build/mced.bin build/mced.lst
"$PASMO" -I src src/mdv.z80 build/mdv.bin build/mdv.lst
"$PASMO" src/mdvovl.z80 build/mdvovl.bin build/mdvovl.lst
"$PASMO" src/calc.z80 build/calc.bin build/calc.lst
"$PASMO" src/calccfg.z80 build/calccfg.bin build/calccfg.lst
"$PASMO" src/excalc.z80 build/excalc.bin build/excalc.lst
"$PASMO" src/exsfx.z80 build/exsfx.bin build/exsfx.lst
"$PASMO" src/exclay.z80 build/exclay.bin build/exclay.lst
"$PASMO" -I src src/prt.z80 build/prt.bin build/prt.lst
python3 tools/mklibtab src/tblib.z80 "$PASMO" build
python3 tools/genstub tools/stub-template.bin build/stub.inc
"$PASMO" -I src -I build src/tbc.z80 build/tbc.bin build/tbc.lst
"$PASMO" --equ YAHBC_BUILD=1 -I src -I build src/tbc.z80 build/yahbc.bin build/yahbc.lst
"$PASMO" -I src -I build src/tbi.z80 build/tbi.bin build/tbi.lst
python3 - <<'PYEOF'
# tbcore scratch (DIRBUF=SECBUF) sits at 06b00h; the
# TBC/YAHBC/TBI images load at 04000h and must end
# below it (B26: growth past 06a00h silently corrupted
# the interactive overlay prompt)
for name in ("tbc", "yahbc", "tbi"):
    n = len(open(f"build/{name}.bin", "rb").read())
    assert n <= 0x2b00, f"{name}.bin too big: {n} > 11008"
    print(f"{name}.bin: {n} bytes (cap 11008) PASS")
PYEOF
python3 tools/mkovlbase --tbi build/tbi.lst build/ovlbase.inc
"$PASMO" -I src -I build src/tbiovl.z80 build/tbiovl.bin build/tbiovl.lst
python3 tools/mkovlbase --ovl2 build/tbiovl.lst build/ovl2base.inc
"$PASMO" -I src -I build src/tbiovl2.z80 build/tbiovl2.bin build/tbiovl2.lst
# Scheme front-end driver, TBI host (roadmap 159):
# TBIOVL3 (driver overlay, the shared scdrvcore.inc
# body) embeds the swap orchestrator / trampoline
# images; TBIOVL4 (auxiliary image, 0xD800 seat)
# assembles against the TBIOVL3 symbols.  This must
# run while ovlbase.inc still holds the TBI base
# addresses (the SCI build below overwrites it).
python3 tools/mkovlbase --hostvars build/tbiovl.lst build/hostvars.inc
"$PASMO" -I src -I build src/tbidrvstub.z80 build/tbidrvstub.bin build/tbidrvstub.lst
"$PASMO" -I src -I build src/tbidrvtramp.z80 build/tbidrvtramp.bin build/tbidrvtramp.lst
python3 - <<'PYEOF'
for name, cap in (("tbidrvstub", 512), ("tbidrvtramp", 45)):
    data = open(f"build/{name}.bin", "rb").read()
    assert len(data) <= cap, f"{name} too big: {len(data)}"
    with open(f"build/{name}.inc", "w") as f:
        f.write(f"; {name}.inc -- GENERATED by build.sh\n")
        f.write(f"; src/{name}.z80 (roadmap 159).\n")
        for i in range(0, len(data), 8):
            f.write("        db      " + ", ".join(
                "0%02xh" % b for b in data[i:i + 8]) + "\n")
    print(f"{name}.inc regenerated ({len(data)} bytes)")
PYEOF
"$PASMO" -I src -I build src/tbiovl3.z80 build/tbiovl3.bin build/tbiovl3.lst
python3 tools/mkovlbase --scdrv build/tbiovl3.lst build/scdrvbase.inc
"$PASMO" -I src -I build src/tbiovl4.z80 build/tbiovl4.bin build/tbiovl4.lst
python3 - <<'PYEOF'
import os, re
for name, cap in (("tbiovl3", 1792), ("tbiovl4", 768)):
    n = os.path.getsize(f"build/{name}.bin")
    assert n <= cap, f"{name}.bin too big: {n}"
    print(f"{name}.bin: {n} bytes (cap {cap}) PASS")
syms = {}
for line in open("build/tbiovl3.lst"):
    m = re.match(r"(\S+)\s+EQU 0([0-9A-Fa-f]+)H", line.strip())
    if m:
        syms[m.group(1)] = int(m.group(2), 16)
assert syms.get("vec_op") == 0xCE60, syms.get("vec_op")
print("TBI driver var window canary: PASS")
PYEOF
# CFIO (roadmap 118): code must end below its buffer
# block at 0xC300 (pool seat to 0xD000, buffers raised
# one page 2026-12-23 for the HD0: file layer,
# dd-mmap resident form), so the image cap is
# 0x3200 bytes.  The dd-mmap stream code is the
# .CFDDOVL overlay (org 0xC700, in FATBUF), assembled
# against CFIO internal symbols generated here.
"$PASMO" src/cfio.z80 build/cfio.bin build/cfio.lst
python3 - <<'PYEOF'
import os, re
n = os.path.getsize("build/cfio.bin")
assert n <= 0x3400, f"cfio.bin too big: {n}"
print(f"cfio.bin: {n} bytes (cap 13312) PASS")
want = ["SRCNAM","cf_buf","cf_cpmrec","cf_fkind","cf_len",
        "cf_mode","cf_name10","cf_open_err","cf_pos",
        "cf_rem","cf_wlen","cfc_err2","cfc_ok","cff_pad0",
        "cfo_ok","fs_mode","t_rec","upcase","memcmp4",
        "cf_err","cf_t1_stage","cf_t1_total","cf_t1_arm",
        "cf_t1_busy","cf_t1_qbuf","cf_hd_busy","cf_hd_qbuf",
        "cf_lo_busy","cf_lo_qbuf","cf_aux_busy","cf_seek_blk","fs_drv",
        "cf_se_rbusy","cf_se_wbusy","cf_isopen",
        "rd_pre","rd_post"]
syms = {}
for line in open("build/cfio.lst"):
    m = re.match(r"(\S+)\s+EQU 0([0-9A-Fa-f]+)H", line.strip())
    if m:
        syms[m.group(1)] = int(m.group(2), 16)
missing = [w for w in want if w not in syms]
assert not missing, f"cfio symbols missing: {missing}"
with open("build/cfio-dd-equ.inc", "w") as f:
    f.write("; generated by build.sh from cfio symbols; do not edit\n")
    for w in want:
        f.write(f"{w}\tequ\t0{syms[w]:04X}h\n")
print("cfio-dd-equ.inc: generated PASS")
with open("build/cfio-t1-equ.inc", "w") as f:
    f.write("; generated by build.sh from cfio symbols; do not edit\n")
    for w in want:
        f.write(f"{w}\tequ\t0{syms[w]:04X}h\n")
print("cfio-t1-equ.inc: generated PASS")
with open("build/cfio-hd-equ.inc", "w") as f:
    f.write("; generated by build.sh from cfio symbols; do not edit\n")
    for w in want:
        f.write(f"{w}\tequ\t0{syms[w]:04X}h\n")
print("cfio-hd-equ.inc: generated PASS")
with open("build/cfio-lo-equ.inc", "w") as f:
    f.write("; generated by build.sh from cfio symbols; do not edit\n")
    for w in want:
        f.write(f"{w}\tequ\t0{syms[w]:04X}h\n")
print("cfio-lo-equ.inc: generated PASS")
with open("build/cfio-aux-equ.inc", "w") as f:
    f.write("; generated by build.sh from cfio symbols; do not edit\n")
    for w in want:
        f.write(f"{w}\tequ\t0{syms[w]:04X}h\n")
print("cfio-aux-equ.inc: generated PASS")
with open("build/cfio-pipe-equ.inc", "w") as f:
    f.write("; generated by build.sh from cfio symbols; do not edit\n")
    for w in want:
        f.write(f"{w}\tequ\t0{syms[w]:04X}h\n")
print("cfio-pipe-equ.inc: generated PASS")
with open("build/cfio-se-equ.inc", "w") as f:
    f.write("; generated by build.sh from cfio symbols; do not edit\n")
    for w in want:
        f.write(f"{w}\tequ\t0{syms[w]:04X}h\n")
print("cfio-se-equ.inc: generated PASS")
with open("build/cfio-pty-equ.inc", "w") as f:
    f.write("; generated by build.sh from cfio symbols; do not edit\n")
    for w in want:
        f.write(f"{w}\tequ\t0{syms[w]:04X}h\n")
print("cfio-pty-equ.inc: generated PASS")
PYEOF
"$PASMO" src/cfio-dd.z80 build/cfddovl.bin build/cfddovl.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/cfddovl.bin")
assert n <= 2048, f"cfddovl.bin too big: {n}"
print(f"cfddovl.bin: {n} bytes (cap 2048) PASS")
PYEOF
# FS1T tape stream overlay (spec 3.7.7/4.7): same
# FATBUF seat and symbol contract as .CFDDOVL.
"$PASMO" src/cfio-t1.z80 build/cft1ovl.bin build/cft1ovl.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/cft1ovl.bin")
assert n <= 2048, f"cft1ovl.bin too big: {n}"
print(f"cft1ovl.bin: {n} bytes (cap 2048) PASS")
PYEOF
# HD0 SASI HDD raw stream overlay (spec 2.17/3.7.7):
# same FATBUF seat and symbol contract as .CFT1OVL.
"$PASMO" src/cfio-hd.z80 build/cfhdovl.bin build/cfhdovl.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/cfhdovl.bin")
assert n <= 2048, f"cfhdovl.bin too big: {n}"
print(f"cfhdovl.bin: {n} bytes (cap 2048) PASS")
PYEOF
# LO0 loop-device raw stream overlay (spec 3.7.7):
# same FATBUF seat and symbol contract as .CFHDOVL.
# Packed on ddmap.d88 (with USELOOP/DD), fd.d88 and
# tools.d88 /SHARE (shell.d88 / UNI# set are full).
"$PASMO" src/cfio-lo.z80 build/cfloovl.bin build/cfloovl.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/cfloovl.bin")
assert n <= 2048, f"cfloovl.bin too big: {n}"
print(f"cfloovl.bin: {n} bytes (cap 2048) PASS")
PYEOF
# AUX tape-audio PCM stream overlay (spec 3.7.7,
# CFIO version 10): same FATBUF seat and symbol
# contract as .CFLOOVL.  Packed on fd.d88 (with
# MT), uni2.d88 (with MT and WAVTAPE) and
# tools.d88 /SHARE.
"$PASMO" src/cfio-aux.z80 build/cfauovl.bin build/cfauovl.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/cfauovl.bin")
assert n <= 2048, f"cfauovl.bin too big: {n}"
print(f"cfauovl.bin: {n} bytes (cap 2048) PASS")
PYEOF
# PIPE named-pipe stream overlay (spec 3.7.7,
# CFIO version 13): same FATBUF seat and symbol
# contract as .CFAUOVL.  Packed beside .CFAUOVL.
"$PASMO" src/cfio-pipe.z80 build/cfpiovl.bin build/cfpiovl.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/cfpiovl.bin")
assert n <= 2048, f"cfpiovl.bin too big: {n}"
print(f"cfpiovl.bin: {n} bytes (cap 2048) PASS")
PYEOF
# SE serial stream overlay (spec 3.7.7, CFIO
# version 14): same FATBUF seat and symbol
# contract as .CFPIOVL.  Packed beside .CFPIOVL.
"$PASMO" src/cfio-se.z80 build/cfseovl.bin build/cfseovl.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/cfseovl.bin")
assert n <= 2048, f"cfseovl.bin too big: {n}"
print(f"cfseovl.bin: {n} bytes (cap 2048) PASS")
PYEOF
# PTY pseudo-terminal stream overlay (spec
# 3.7.7, CFIO version 15): same FATBUF seat and
# symbol contract as .CFSEOVL.  Packed beside it.
"$PASMO" src/cfio-pty.z80 build/cfptovl.bin build/cfptovl.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/cfptovl.bin")
assert n <= 2048, f"cfptovl.bin too big: {n}"
print(f"cfptovl.bin: {n} bytes (cap 2048) PASS")
PYEOF
# WAVTAPE: tape audio <-> WAV consumer of /DEV/AUX
# (spec 3.7.7/4.8).  Packed on uni2.d88 (with MT
# and .CFAUOVL) and tools.d88 /BIN.
"$PASMO" src/wavtape.z80 build/wavtape.bin build/wavtape.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/wavtape.bin")
assert n <= 0x2000, f"wavtape.bin too big: {n}"
print(f"wavtape.bin: {n} bytes (cap 8192) PASS")
PYEOF
# USELOOP (loop-device bind) + DD (block copy):
# user request 2026-12-19, spec 3.7.7.  Packed on
# ddmap.d88 beside the dd-mmap consumers and HDDRV
# (fd.d88 / tools.d88 have no room for both; the
# .CFLOOVL overlay alone also rides fd/tools).
"$PASMO" src/useloop.z80 build/useloop.bin build/useloop.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/useloop.bin")
assert n <= 0x2800, f"useloop.bin too big: {n}"
print(f"useloop.bin: {n} bytes (cap 10240) PASS")
PYEOF
"$PASMO" src/dd.z80 build/dd.bin build/dd.lst
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/dd.bin")
assert n <= 0x3000, f"dd.bin too big: {n}"
print(f"dd.bin: {n} bytes (cap 12288) PASS")
PYEOF
# LOTST: LO0 loop-device stream proof (CFIO v9).
# Packed on ddmap.d88 with USELOOP/DD.
"$PASMO" src/lotst.z80 build/lotst.bin build/lotst.lst
# CFIOTST: CFIO parallel-open proof (version 3 gate).
# Packed on fd.d88 (moved off uni3 for TOUCH et al.).
"$PASMO" src/cfiotst.z80 build/cfiotst.bin build/cfiotst.lst
python3 tools/mkclibtab src/clib.z80 "$PASMO" build
# SCC clib as a linkable TOSAR archive (2026-12-22):
# OBJ-mode modules reference clib routines as EXT and
# link against SCCLIB.A instead of embedding them.
python3 tools/mksccclib build/clibtab.inc build/sccclib.a
# FEM for SCC programs (2026-12-24): external
# FEM.OBJ member of SCCLIB.A (the embedded clib
# templates have no room; src/femsc.z80).
python3 tools/mkfemsclib "$PASMO" src/femsc.z80 build/sccclib.a
"$PASMO" -I src -I build src/scc.z80 build/scc.bin build/scc.lst
"$PASMO" -I src -I build src/sci.z80 build/sci.bin build/sci.lst
python3 - <<'PYEOF'
# sccore symbol tables (gtab) sit at 07880h; the SCC/SCI
# images load at 04000h and must end below it
for name in ("scc", "sci"):
    n = len(open(f"build/{name}.bin", "rb").read())
    assert n <= 0x3880, f"{name}.bin too big: {n} > 14464"
    print(f"{name}.bin: {n} bytes (cap 14464) PASS")
PYEOF
python3 tools/mkovlbase build/sci.lst build/ovlbase.inc
# struct/preprocessor overlay (2026-12-21): one source,
# two images against the SCC / SCI bases, loaded by
# ovl2_ensure in sccore.inc (seat lowered 2026-12-22
# for static/extern growth and 2026-12-23 for typedef
# growth; the CC calling-convention work 2026-12-24
# grew SCC's seat to cap 0x1680, bitmap moved to
# 0xc940, and dropped SCI's seat to 0b280h, cap
# 0x1580 to the interactive overlay seat at 0xc800).
# The TOSOBJ writer overlay (.SCCOBJ) reuses the SCC
# seat after the emit pass, cap 0x0a00.
python3 tools/mkovlbase --sccovl build/scc.lst build/sccovlbase.inc
python3 tools/mkovlbase --sciovl6 build/sci.lst build/sciovl6base.inc
python3 tools/mkovlbase --sccobj build/scc.lst build/sccobjbase.inc
"$PASMO" -I src -I build src/sccovl.z80 build/sccovl.bin build/sccovl.lst
"$PASMO" -I src -I build src/sciovl6.z80 build/sciovl6.bin build/sciovl6.lst
"$PASMO" -I src -I build src/sccobj.z80 build/sccobj.bin build/sccobj.lst
python3 - <<'PYEOF2'
import os
for name, cap in (("sccovl", 0x1680), ("sciovl6", 0x1580),
                  ("sccobj", 0x0a00)):
    n = os.path.getsize(f"build/{name}.bin")
    assert n <= cap, f"{name}.bin too big: {n} (cap {cap})"
    print(f"{name}.bin: {n} bytes (cap {cap}) PASS")
for name in ("scc", "sci"):
    n = os.path.getsize(f"build/{name}.bin")
    assert 0x4000 + n <= 0x7880, f"{name}.bin overlaps gtab: {n}"
    print(f"{name}.bin: {n} bytes (to {0x4000+n:#x}, gtab 0x7880) PASS")
PYEOF2
# the swap stub (roadmap 142): assembled at capstk
# against the same base addresses, then turned into
# a byte include the overlays embed
"$PASMO" -I src -I build src/swstub.z80 build/swstub.bin build/swstub.lst
python3 - <<'PYEOF'
data = open("build/swstub.bin", "rb").read()
assert len(data) <= 256, f"swstub too big: {len(data)}"
with open("build/swstub.inc", "w") as f:
    f.write("; swstub.inc -- GENERATED by build.sh from\n")
    f.write("; src/swstub.z80 (the overlay swap stub).\n")
    for i in range(0, len(data), 8):
        f.write("        db      " + ", ".join(
            "0%02xh" % b for b in data[i:i + 8]) + "\n")
print(f"swstub.inc regenerated ({len(data)} bytes)")
PYEOF
"$PASMO" -I src -I build src/sciovl.z80 build/sciovl.bin build/sciovl.lst
# the second and third overlays (roadmap 142)
python3 tools/mkovlbase --sciovl build/sciovl.lst build/sciovl.inc
"$PASMO" -I src -I build src/sciovl2.z80 build/sciovl2.bin build/sciovl2.lst
"$PASMO" -I src -I build src/sciovl3.z80 build/sciovl3.bin build/sciovl3.lst
python3 - <<'PYEOF2'
import os
for name in ("sciovl", "sciovl2", "sciovl3"):
    n = os.path.getsize(f"build/{name}.bin")
    assert n <= 1792, f"{name}.bin too big: {n} (cap 1792)"
    print(f"{name}.bin: {n} bytes (cap 1792) PASS")
PYEOF2
# Scheme front-end driver (roadmap 158): SCIOVL4 (resident
# overlay) embeds the swap orchestrator / trampoline
# images; SCIOVL5 (auxiliary image, capstk seat) assembles
# against the SCIOVL4 symbols (scdrvbase.inc).
"$PASMO" -I src -I build src/scdrvstub.z80 build/scdrvstub.bin build/scdrvstub.lst
"$PASMO" -I src -I build src/scdrvtramp.z80 build/scdrvtramp.bin build/scdrvtramp.lst
python3 - <<'PYEOF2'
for name, cap in (("scdrvstub", 512), ("scdrvtramp", 45)):
    data = open(f"build/{name}.bin", "rb").read()
    assert len(data) <= cap, f"{name} too big: {len(data)}"
    with open(f"build/{name}.inc", "w") as f:
        f.write(f"; {name}.inc -- GENERATED by build.sh from\n")
        f.write(f"; src/{name}.z80 (roadmap 158).\n")
        for i in range(0, len(data), 8):
            f.write("        db      " + ", ".join(
                "0%02xh" % b for b in data[i:i + 8]) + "\n")
    print(f"{name}.inc regenerated ({len(data)} bytes)")
PYEOF2
"$PASMO" -I src -I build src/sciovl4.z80 build/sciovl4.bin build/sciovl4.lst
python3 tools/mkovlbase --scdrv build/sciovl4.lst build/scdrvbase.inc
"$PASMO" -I src -I build src/sciovl5.z80 build/sciovl5.bin build/sciovl5.lst
python3 - <<'PYEOF2'
import os, re
for name, cap in (("sciovl4", 1792), ("sciovl5", 768)):
    n = os.path.getsize(f"build/{name}.bin")
    assert n <= cap, f"{name}.bin too big: {n}"
    print(f"{name}.bin: {n} bytes (cap {cap}) PASS")
syms = {}
for line in open("build/sciovl4.lst"):
    m = re.match(r"(\S+)\s+EQU 0([0-9A-Fa-f]+)H", line.strip())
    if m:
        syms[m.group(1)] = int(m.group(2), 16)
assert syms.get("vec_op") == 0xCE60, syms.get("vec_op")
print("driver var window canary: PASS")
PYEOF2
"$PASMO" src/disasm.z80 build/disasm.bin build/disasm.lst
"$PASMO" src/edis.z80 build/edis.bin build/edis.lst
PASMO="$PASMO" python3 tools/mkrdbg
# Roadmap 26: demoted shell programs + the two-layer debugger.
"$PASMO" -I src src/kanji.z80 build/kanji.bin build/kanji.lst
"$PASMO" -I src src/help.z80 build/help.bin build/help.lst
# Diagnostics (inventory B42, 2026-12-25): standalone IPL-load
# probes (org 02000h), assembled here so they always build;
# they are not put on any disk.  To run one, wrap it as a boot
# image and boot it directly, e.g.:
#   python3 tools/mkd88 build/fddiag.bin build/fddiag.d88 0x2000 0x2000
# Results land in the RAM block each source documents
# (signature at 0xE100); the probe then halts in a loop.
"$PASMO" -I src src/fddiag.z80 build/fddiag.bin build/fddiag.lst
"$PASMO" -I src src/emmdiag.z80 build/emmdiag.bin build/emmdiag.lst
"$PASMO" -I src src/tpdiag.z80 build/tpdiag.bin build/tpdiag.lst
"$PASMO" -I src src/tpdiag2.z80 build/tpdiag2.bin build/tpdiag2.lst
"$PASMO" -I src src/ep56test.z80 build/ep56test.bin build/ep56test.lst
"$PASMO" -I src src/argtest.z80 build/argtest.bin build/argtest.lst
"$PASMO" -I src src/rstub.z80 build/rstub.bin build/rstub.lst
"$PASMO" -I src src/rhdemo.z80 build/rhdemo.bin build/rhdemo.lst
# RHIO's frame buffer is the 128 bytes after the shell service
# table (RHIOBUF = SVCTBL + 42, machine_x1.inc; the seat was the
# shell's resident Scheme seat, removed in roadmap 163-S1) and
# RHFMT lives in its cursor seat.  Both addresses are declared
# in the address ledger (tools/address-ledger.json); the tool
# verifies the shell listing still matches the ledger and
# emits bufaddr.inc / fmtorg.inc from the ledger values.  A
# seat that moved fails the build here instead of silently
# re-seating RHIO/RHFMT.
python3 tools/address_ledger emit-rhio build/tapeos-shell.lst build
"$PASMO" -I src -I build src/rhio.z80 build/rhio.bin build/rhio.lst
"$PASMO" -I src -I build src/rhfmt.z80 build/rhfmt.bin build/rhfmt.lst
# Tiny Scheme: the final-load chunk is embedded into the loader
"$PASMO" -I src src/ldfin.z80 build/ldfin.bin
python3 - <<'PYEOF'
data = open("build/ldfin.bin", "rb").read()
with open("build/fin.inc", "w") as f:
    f.write("; generated by build.sh from src/ldfin.z80\n")
    for i in range(0, len(data), 8):
        f.write("        db      " + ", ".join(
            "0%02xh" % b for b in data[i:i + 8]) + "\n")
with open("build/finlen.inc", "w") as f:
    f.write("FIN_LEN equ %d\n" % len(data))
PYEOF
"$PASMO" -I src -I build src/tsload.z80 build/tsload.bin build/tsload.lst
"$PASMO" src/tsdemo.z80 build/tsdemo.bin
# SCMCORE: the embedded Tiny Scheme core (roadmap 61).  The
# core source (src/tscore.inc) is shared with TSLOAD; the
# generator emits the reduced embedded variant.
python3 tools/mkscmcore src/tscore.inc build/scmcore-gen.inc
"$PASMO" -I src -I build src/scmcore.z80 build/scmcore-res.bin build/scmcore.lst
# Cold overlay module (.SCMCOLD, 2026-12-25 tscore
# overlay stage 2): assembled against the resident
# symbols for the 0xEFA0 seat, shipped both as its own
# file (fetch-callback reload) and appended to the
# .SCMCORE file padded to 1600 bytes (gate_init stages
# it into the seat; loaders are unchanged).
python3 tools/mkscmovl
"$PASMO" -I src -I build build/scmcold.z80 build/scmcold.bin build/scmcold.lst
python3 - <<'PYEOF'
import os
res = open("build/scmcore-res.bin", "rb").read()
mod = open("build/scmcold.bin", "rb").read()
assert len(res) <= 0x2920, "scmcore resident overlaps cons arena: %d" % len(res)
assert res[0:2] == b"SC" and res[2] == 9, "bad gate header"
assert mod[0:2] == b"SO" and mod[2] == 1, "bad cold module header"
mod = bytearray(mod)
mod[3:5] = len(mod).to_bytes(2, "little")
mod[5] = (-sum(mod)) & 0xff
assert sum(mod) & 0xff == 0
with open("build/scmcold.bin", "wb") as f:
    f.write(mod)
assert len(mod) <= 1600, "scmcold exceeds appended slot: %d" % len(mod)
with open("build/scmcore.bin", "wb") as f:
    f.write(res)
    f.write(mod)
    f.write(bytes(1600 - len(mod)))
print("scmcore.bin: resident %d + cold module %d (slot 1600) = %d bytes PASS"
      % (len(res), len(mod), len(res) + 1600))
PYEOF
# SCMCORE2: numeric-tower dispatcher (SCMCORE v2, gate
# v8 dispatch; B22 paged full tower 2026-12-26).  The
# resident half (descriptor v2, stubs, BSS) assembles
# against the generated stub table; the tower body
# modules .SCMNTA/B/C (tools/mkscmnt, same numtower
# split as TSCM's nt-a/b/c) assemble against the
# resident symbols for the 0xEFA0 seat.
python3 tools/mkscmnt stubs
"$PASMO" -I src -I build src/scmcore2.z80 build/scmcore2.bin build/scmcore2.lst
python3 tools/mkscmnt modules
for m in a b c; do
    "$PASMO" -I src -I build build/scmnt-$m.z80 build/scmnt-$m.bin build/scmnt-$m.lst
done
python3 - <<'PYEOF'
import os
n = os.path.getsize("build/scmcore2.bin")
assert n <= 0x800, "scmcore2 exceeds its 0xc800 seat: %d" % n
print("scmcore2.bin: %d bytes (load 0xc800) PASS" % n)
for i, m in enumerate("abc"):
    data = open("build/scmnt-%s.bin" % m, "rb").read()
    assert data[0:2] == b"TN" and data[2] == i + 1, \
        "bad scmnt-%s header" % m
    assert len(data) <= 0x10000 - 0xefa0, \
        "scmnt-%s exceeds its 0xefa0 seat: %d" % (m, len(data))
    print("scmnt-%s.bin: %d bytes (load 0xefa0) PASS"
          % (m, len(data)))
PYEOF
# TSCM: the standalone Tiny Scheme (roadmap 89).  Same core
# source through the generated full variant (tools/mktscm);
# packaging in src/tscm.z80 (load 0x4000).
python3 tools/mktscm src/tscore.inc build/tscm-gen.inc
python3 tools/mktscmovl stubs
"$PASMO" -I src -I build src/tscm.z80 build/tscm.bin build/tscm.lst
# Overlay modules (.TSCMOVL): cold code evicted to
# segment-backed modules in the 0xEFA0 seat; assembled
# against the resident symbol table, then packed.
python3 tools/mktscmovl modules
for m in nt-a nt-b nt-c foreign seg exec-a exec-b init stream file misc sched mod rdrprt autoload errland; do
    "$PASMO" -I src -I build build/ovl-$m.z80 build/ovl-$m.bin build/ovl-$m.lst
done
python3 tools/mktscmovl pack
# TSCMSH: the extended shell (roadmap 88).  Same source
# with SHVARIANT=1; .SHBODY (src/shbody.scm) is the
# mandatory auto-load shell body.
"$PASMO" --equ SHVARIANT=1 -I src -I build src/tscm.z80 build/tscmsh.bin build/tscmsh.lst
# .SHBODY packed minified (B29 growth; source stays readable).
python3 tools/minscm.py src/shbody.scm build/shbody.scm
python3 - <<'PYEOF'
import os
for name in ("tscm", "tscmsh"):
    n = os.path.getsize("build/%s.bin" % name)
    assert 0x4000 + n <= 0x7e70, "%s overlaps cons arena: %d" % (name, n)
    print("%s.bin: %d bytes (load 0x4000, cons arena 0x7e70) PASS" % (name, n))
PYEOF
# YAHBI: the Hu-BASIC compatible interpreter (roadmap 57).
# One source, two forms: the TOSD program (STANDALONE=0) and
# the interpreter for the one-load package (STANDALONE=1,
# BYE re-enters instead of returning to the shell).
printf 'STANDALONE equ 0\n        include "src/yahbi.z80"\n' > build/yahbi-tosd.z80
"$PASMO" -I src build/yahbi-tosd.z80 build/yahbi.bin build/yahbi.lst
printf 'STANDALONE equ 1\n        include "src/yahbi.z80"\n' > build/yahbi-sa.z80
"$PASMO" -I src build/yahbi-sa.z80 build/yahbi_sa.bin
python3 - <<'PYEOF'
import os, sys
n = os.path.getsize("build/yahbi.bin")
if n > 0x5000:
    sys.exit(f"yahbi.bin {n} bytes crosses the 0x9000 SCMCORE seat")
print(f"yahbi.bin: {n} bytes (below the 0x9000 SCMCORE seat)")
PYEOF
# The package's front variant (roadmap 185): the separated
# form -- the standard nucleus (TOSBODY) plus this front
# variant as .SHELL, whose boot entry queues the YAHBI
# autorun (src/front_yahbi.z80), so one disk load reaches
# the BASIC prompt. The old single-image variant body
# outgrew the 9,216-byte FS1 shell frame.
"$PASMO" src/front_yahbi.z80 build/yahbi-front.bin
# CC: full K&R C compiler (K&R 1st edition + enum/void,
# bitfields; floating point is IEEE 754 single) plus CPP,
# the standalone preprocessor split out of CC 2026-12-17.
# First generation is a host cross-build (gcc builds a
# host CPP from src/cpp00.c..cpp05.c + src/cpphost.c and
# a host CC from the ccNN.c compiler TUs + src/hostplat.c;
# the host CPP preprocesses every TU and the host CC
# compiles it, pasmo assembles src/ccrt.z80 and the
# overlay manager, tools/tlink.py links); from the second
# generation the on-machine CPP+CC pair regenerates
# itself.  Resident cap 32768 bytes (0x4000..0xBFFF),
# overlay seat 0xC000 cap 6144 bytes; tools/ccbuild.py
# checks both and fails the build on overflow.  See
# docs/programs/cc.md and docs/programs/cpp.md.
PASMO="$PASMO" python3 tools/ccbuild.py

# OVLS overlay containers (spec 3.7.8, staged
# FSMOD/TSCM/CC migration): same-size module slots
# behind a file header + overlay header table.
# DDOVL is the swap/call proof pair; the FSMOD
# containers (FS2OVL/FATOVL/SOSOVL/MNXOVL/CPOVL,
# flat 0xD000, entry table at +8) cover every
# registered format for OVLMGR swap into the
# .DRIVER overlay seat (spec 3.7.3); only FATOVL
# is packed on a disk (ddmap.d88), the rest are
# generated and verified like TSCOVL/CCOVLS.
# TSCOVL/CCOVLS pack the TSCM/CC module sets in the
# common form for manual OVLMGR swap into the
# .OVLSEAT/.CCSEAT ledger seats; the resident
# loaders hold the seat discipline and keep the
# module files as bootstrap backing
# (both-direction compatibility: old files unchanged).
python3 tools/mkovl pack build/ddovl.ovl \
    DDHELLO=build/ddhello.tosr OVLHELLO=build/ovlhello.tosr
# OVLA proof: body + the same two modules in one
# file (PATHRUN -x loads the body only, OVLMGR
# swap/call takes the modules from the same file).
python3 tools/mkovl attach build/ovldemo.ovla \
    build/ovldemo.bin \
    DDHELLO=build/ddhello.tosr OVLHELLO=build/ovlhello.tosr
python3 tools/mkovl verify build/ovldemo.ovla
python3 tools/mkovl pack build/fs2ovl.ovl --load 0xd000 --entry 8 \
    FS2MOD=build/fs2mod.bin FS2UTL=build/fs2utl.bin FS2WRT=build/fs2wrt.bin
python3 tools/mkovl pack build/fatovl.ovl --load 0xd000 --entry 8 \
    FATMOD=build/fatmod.bin FATUTL=build/fatutl.bin
python3 tools/mkovl pack build/sosovl.ovl --load 0xd000 --entry 8 \
    SOSMOD=build/sosmod.bin SOSUTL=build/sosutl.bin
python3 tools/mkovl pack build/mnxovl.ovl --load 0xd000 --entry 8 \
    MNXMOD=build/mnxmod.bin MNXUTL=build/mnxutl.bin \
    MNXWRT=build/mnxwrt.bin MNXCMT=build/mnxcmt.bin \
    MNXDEL=build/mnxdel.bin MNXMKL=build/mnxmkl.bin \
    MNXFMT=build/mnxfmt.bin MNXRB=build/mnxrb.bin
python3 tools/mkovl pack build/cpovl.ovl --load 0xd000 --entry 8 \
    CPMOD=build/cpmod.bin
python3 tools/mkovl pack build/tscovl.ovl --load 0xefa0 \
    NTA=build/ovl-nt-a.bin NTB=build/ovl-nt-b.bin \
    NTC=build/ovl-nt-c.bin FOREIGN=build/ovl-foreign.bin \
    SEG=build/ovl-seg.bin EXECA=build/ovl-exec-a.bin \
    EXECB=build/ovl-exec-b.bin INIT=build/ovl-init.bin \
    STREAM=build/ovl-stream.bin FILE=build/ovl-file.bin \
    MISC=build/ovl-misc.bin SCHED=build/ovl-sched.bin \
    MOD=build/ovl-mod.bin RDRPRT=build/ovl-rdrprt.bin
python3 tools/mkovl pack build/ccovls.ovl --load 0xc000 \
    CC1=build/cc/CC1.OVL CC2=build/cc/CC2.OVL \
    CC3=build/cc/CC3.OVL CC4=build/cc/CC4.OVL \
    CC5=build/cc/CC5.OVL CC6=build/cc/CC6.OVL \
    CC7=build/cc/CC7.OVL CC8=build/cc/CC8.OVL \
    CC9=build/cc/CC9.OVL CCA=build/cc/CCA.OVL \
    CCB=build/cc/CCB.OVL CCC=build/cc/CCC.OVL \
    CCD=build/cc/CCD.OVL
for c in ddovl fs2ovl fatovl sosovl mnxovl cpovl tscovl ccovls; do
    python3 tools/mkovl verify build/$c.ovl
done
# OVLA migration (2026-12-24): the CC-family
# overlay programs ship as single OVLA files
# (variable slots, v2) on their disks; the
# separate .XXn.OVL files stay in build/cc as
# the bootstrap/fallback form the resident
# manager still accepts on old disks.  Module
# order is the overlay id order (1..9, A..).
python3 tools/mkovl attach build/cc/CC.ovla build/cc/CC \
    --variable --load 0xc000 \
    build/cc/CC1.OVL build/cc/CC2.OVL build/cc/CC3.OVL \
    build/cc/CC4.OVL build/cc/CC5.OVL build/cc/CC6.OVL \
    build/cc/CC7.OVL build/cc/CC8.OVL build/cc/CC9.OVL \
    build/cc/CCA.OVL build/cc/CCB.OVL build/cc/CCC.OVL \
    build/cc/CCD.OVL
python3 tools/mkovl attach build/cc/TPERL.ovla build/cc/TPERL \
    --variable --load 0xc000 \
    build/cc/.TP1.OVL build/cc/.TP2.OVL build/cc/.TP3.OVL \
    build/cc/.TP4.OVL build/cc/.TP5.OVL build/cc/.TP6.OVL \
    build/cc/.TP7.OVL build/cc/.TP8.OVL build/cc/.TP9.OVL \
    build/cc/.TPA.OVL build/cc/.TPB.OVL build/cc/.TPC.OVL \
    build/cc/.TPD.OVL build/cc/.TPE.OVL build/cc/.TPF.OVL \
    build/cc/.TPG.OVL build/cc/.TPH.OVL build/cc/.TPI.OVL \
    build/cc/.TPJ.OVL build/cc/.TPK.OVL build/cc/.TPL.OVL
python3 tools/mkovl attach build/cc/TPROLOG.ovla build/cc/TPROLOG \
    --variable --load 0xc000 \
    build/cc/.TQ1.OVL build/cc/.TQ2.OVL build/cc/.TQ3.OVL \
    build/cc/.TQ4.OVL build/cc/.TQ5.OVL build/cc/.TQ6.OVL \
    build/cc/.TQ7.OVL build/cc/.TQ8.OVL
python3 tools/mkovl attach build/cc/TJULIA.ovla build/cc/TJULIA \
    --variable --load 0xc000 \
    build/cc/.TJ1.OVL build/cc/.TJ2.OVL build/cc/.TJ3.OVL \
    build/cc/.TJ4.OVL build/cc/.TJ5.OVL build/cc/.TJ6.OVL \
    build/cc/.TJ7.OVL build/cc/.TJ8.OVL build/cc/.TJ9.OVL \
    build/cc/.TJA.OVL build/cc/.TJB.OVL build/cc/.TJC.OVL \
    build/cc/.TJD.OVL build/cc/.TJE.OVL build/cc/.TJF.OVL \
    build/cc/.TJG.OVL build/cc/.TJH.OVL build/cc/.TJI.OVL \
    build/cc/.TJJ.OVL build/cc/.TJK.OVL build/cc/.TJL.OVL \
    build/cc/.TJM.OVL build/cc/.TJN.OVL build/cc/.TJO.OVL \
    build/cc/.TJP.OVL build/cc/.TJQ.OVL build/cc/.TJR.OVL \
    build/cc/.TJS.OVL build/cc/.TJT.OVL build/cc/.TJU.OVL \
    build/cc/.TJV.OVL
python3 tools/mkovl attach build/cc/TASH.ovla build/cc/TASH \
    --variable --load 0xc000 \
    build/cc/.TA1.OVL build/cc/.TA2.OVL build/cc/.TA3.OVL \
    build/cc/.TA4.OVL build/cc/.TA5.OVL build/cc/.TA6.OVL \
    build/cc/.TA7.OVL build/cc/.TA8.OVL build/cc/.TA9.OVL \
    build/cc/.TAA.OVL build/cc/.TAB.OVL build/cc/.TAC.OVL \
    build/cc/.TAD.OVL
python3 tools/mkovl attach build/cc/TLUA.ovla build/cc/TLUA \
    --variable --load 0xc000 \
    build/cc/.TL1.OVL build/cc/.TL2.OVL build/cc/.TL3.OVL \
    build/cc/.TL4.OVL build/cc/.TL5.OVL build/cc/.TL6.OVL \
    build/cc/.TL7.OVL build/cc/.TL8.OVL
for c in CC TPERL TPROLOG TJULIA TASH TLUA; do
    python3 tools/mkovl verify build/cc/$c.ovla
done

echo "== disk / tape images =="
python3 tools/mkd88 build/tapeos.bin build/tapeos.d88
# FS1 ver.1 hierarchy (2026-12-19, user direction):
# root, uni/uni2/uni3, shell, fd, man/man2/man3 and
# cc/cc2/cc3 are ver.1 hierarchical volumes (spec
# 3.7.6 standard layout); single-purpose disks stay
# flat ver.0.  The bootstub scans the ver.1 root
# for .TOSBODY and stays resident at 0100h as the
# bootstrap reader (root, then /SHARE, then
# old /LIB, for dot-name
# modules and seat overlays before FSMOD is up).
# uni/uni2 gained the .FSMVEN/.FS2MOD/.FS2UTL trio
# (36 records) they never carried; with directory
# blocks the set overflowed, so: EDAS/.EDIS moved
# uni -> uni3 (with the other dev tools), COBASE
# moved uni2 -> uni3, the duplicate TSCMSH/.SHBODY/
# .TSCMOVL came off uni3 (all remain on uni), and
# the CFIOTST proof moved fd -> cc2 (which carries
# .CFIO).  PATHRUN (root exception, the TMSH r /
# TISH external-exec fallback) joined uni/uni2/man/
# man2/man3/cc/cc2/cc3, which never carried it;
# STDIO.H moved cc -> cc2 and CCTST.C/SAMPLEPAD
# moved cc3 -> cc2 to make room.  SOURCE_DATE_EPOCH
# pins every mtime.
python3 tools/mkd88 build/bootstub.bin build/shell.d88 0x2000 0x2000 full tp=1c
# CAL moved off shell.d88 (the TSCM module system grew
# .TSCMOVL by 7 records, overflowing the 1280-record cap
# by one record at DIFF); it remains on fd.d88, the UNI#
# set and tools.d88.
# PATCH moved off shell.d88 (TSCMSH stdio wiring grew
# TSCM/TSCMSH/.SHBODY past the 1280-record cap); it
# remains on fd.d88 and the UNI# set.
# KEYMON moved off shell.d88 (the pool-seat load guard
# grew the front by one record); the sample module now
# ships on fd.d88 with RMM/BLINK.
# FS2TST/CPMTST/FATTST/SOSMTST moved off shell.d88
# (device-descriptor growth overflowed the 1280-record
# cap); the destructive test programs remain on fd.d88,
# fsmod-test.d88 and uni3.d88.
# KANJI.TXT sample moved off shell.d88 (command-line
# history: .HISTMOD + front growth overflowed the cap by
# one record); the sample remains on the UNI# set and
# tools.d88.
# BLINK moved off shell.d88 (TMSH PIN/UNPIN built-in
# grew the front by 4 records, overflowing the cap at
# DIFF); it remains on fd.d88 and the UNI# set.
# TAR moved off shell.d88 (2026-12-19 HEAD/TAIL/SORT
# join the filter family here, 38 records; TAR
# remains on fd.d88).
# SOSLD.SCM sample moved off shell.d88 (CFIO version 7
# tape device growth overflowed the cap at DIFF); the
# sample source remains in src/.
# CPMLD.SCM sample and TIME moved off shell.d88
# (.SYSOVL addition overflowed the cap at DIFF by
# one record; TIME remains on fd/uni3/tools);
# combined with the CFIO version 9
# loop-device growth it then overflowed uni2.d88 by
# 1 record, so it came off disk 2 too (sample source
# remains in src/).
# AWK/SED/GREP samples (SUM.AWK / RE.AWK / DATA.CSV /
# FRUIT.TXT / FIX.SED / VEG.TXT) moved off shell.d88
# (RAMDISK limit lift + RD1: front +2 records, RESCTL
# +2 records overflowed the cap); the samples remain on
# the UNI# set and tools.d88.
# TLINK came off shell.d88 (2026-12-21, TMSH TOS
# specification: the front grew 9 records for Q/C/B/M,
# g NAME, F TOSR display and pool auto-grow, RMM/IME
# grew 3 each for the nmlib ENSURE grow-retry and
# RESCTL 4 for the shared poolgrow code; TLINK
# remains on fd.d88, the UNI# set and tools.d88).
# SCALC.SCM sample came off shell.d88 (2026-12-23
# kernel function separation: .SCHOVL joins the seat
# overlays and overflowed the cap; the sample remains
# on uni2.d88).
# DATE came off shell.d88 (2026-12-25, inventory B14:
# TSCM hierarchical file/stream primitives grew
# .TSCMOVL past the 1280-record cap by 2 blocks;
# DATE remains on fd.d88, the UNI# set and tools.d88).
# DIFF came off shell.d88 (2026-12-19, inventory B3:
# .SYSOVL grew 541 -> 1620 bytes with the GRAM_EVICT
# body and overflowed the disk; DIFF remains on
# fd.d88, tools.d88 and the UNI# set).
# The empty /SAMPLE directory came off shell.d88
# (2026-12-26 guinea-pig pipe/MORE/LESS growth on top
# of B16-B20 overflowed the 1280-record cap by one
# block at .TSCMOVL; shell.d88 carries no samples,
# samples remain on tools.d88 /SAMPLE and the UNI#
# set).  GRAMON/GRAMOFF also came off shell.d88 in
# the same overflow (the pair remains on font.d88
# and uni3.d88).
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/shell.d88 --label=SHELL --force
for d in BIN SHARE ETC; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/shell.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/shell.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/init.bin /.INIT 0x4000
build/epool.bin /.EPOOL 0xd000
build/histmod.bin /.HISTMOD 0x9000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/dbgovl.bin /.DBGOVL 0xefa0
build/sysovl.bin /.SYSOVL 0xefa0
build/pmovl.bin /.PMOVL 0xf700
build/serovl.bin /.SEROVL 0xefa0
build/schovl.bin /.SCHOVL 0xefa0
build/shbody.scm /.SHBODY 0
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs1mod.bin /.FS1MOD 0xd000
build/fs1wrt.bin /.FS1WRT 0xd000
build/cpmod.bin /.CPMMOD 0xd000
build/fatmod.bin /.FATMOD 0xd000
build/fatutl.bin /.FATUTL 0xd000
build/sosmod.bin /.SOSMOD 0xd000
build/sosutl.bin /.SOSUTL 0xd000
build/mnxmod.bin /.MNXMOD 0xd000
build/mnxutl.bin /.MNXUTL 0xd000
build/mnxwrt.bin /.MNXWRT 0xd000
build/mnxcmt.bin /.MNXCMT 0xd000
build/mnxdel.bin /.MNXDEL 0xd000
build/mnxmkl.bin /.MNXMKL 0xd000
build/mnxfmt.bin /.MNXFMT 0xd000
build/mnxrb.bin /.MNXRB 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
src/filer.scm /FILER.SCM 0
src/obase.scm /OBASE.SCM 0
src/obmemo.scm /OBMEMO.SCM 0
src/obblob.scm /OBBLOB.SCM 0
src/obimp.scm /OBIMP.SCM 0
src/obbrow.scm /OBBROW.SCM 0
src/obsql.scm /OBSQL.SCM 0
build/pathrun.bin /PATHRUN 0x4000
build/tscm.bin /BIN/TSCM 0x4000
build/tscmsh.bin /BIN/TSCMSH 0x4000
build/awk.bin /BIN/AWK 0x4000
build/sed.bin /BIN/SED 0x4000
build/grep.bin /BIN/GREP 0x4000
build/tail.bin /BIN/TAIL 0x4000
build/sort.bin /BIN/SORT 0x4000
build/rmm.bin /BIN/RMM 0x4000
build/ime.bin /BIN/IME 0x4000
build/sosfil.bin /BIN/SOSFIL 0x4000
build/soswrap.bin /BIN/SOSWRAP 0x4000
build/cpmwrap.bin /BIN/CPMWRAP 0x4000
build/cat.bin /BIN/CAT 0x4000
build/more.bin /BIN/MORE 0x4000
build/less.bin /BIN/LESS 0x4000
build/tvi.bin /BIN/TVI 0x4000
build/tshell.bin /BIN/TISH 0x4000
build/fsutil.bin /BIN/FSUTIL 0x4000
build/scmcore.bin /SHARE/.SCMCORE 0x9000
build/scmcore2.bin /SHARE/.SCMCORE2 0xc800
build/scmnt-a.bin /SHARE/.SCMNTA 0xefa0
build/scmnt-b.bin /SHARE/.SCMNTB 0xefa0
build/scmnt-c.bin /SHARE/.SCMNTC 0xefa0
build/scmcold.bin /SHARE/.SCMCOLD 0xefa0
build/cfio.bin /SHARE/.CFIO 0x9000
build/tscmovl.bin /SHARE/.TSCMOVL 0
src/INITRC /ETC/INITRC 0
EOF
# B22 numeric tower (2026-12-26): .SCMNTA/B/C join
# /SHARE (30 records) and .TSCMOVL grows by the Single
# FP5 modules, so GWDRV (21 records, remains on uni3
# and the tape set) and WIDTH (2, remains on uni3 and
# root) came off shell.d88.
# SORT external merge (2026-12-26) grew sort.bin by
# 15 records: RESCTL came off shell.d88 (remains on
# root/uni3), MKTOSD off uni.d88 (fd/shell/tos),
# DATE/TIME/CAL off root.d88 (fd/uni3), TOUCH off
# tools.d88 (fd/root/uni3).
# WC + HEAD came off shell.d88 (B29 .SHBODY growth;
# WC remains on root/tools, HEAD on uni/root/tools).
# IMETEST came off fd.d88 (CFIO version 7
# tape overlay .CFT1OVL + CFIOTST growth overflowed fd).
# RGEDIT + sample VSDATA (ep.25 editor set) ship on
# fd.d88 beside VSHOOT/SEDRV, so one disk edits the
# data and plays it.  MMLDRV joined fd.d88 on
# 2026-12-19 (device report: BGM never sounded
# because the driver was only on uni3.d88 while
# VSHOOT/SEDRV/VSDATA/MMLTST are here; SE and BGM
# now complete on one disk).  fd.d88 was full
# (0 free), so MON (28 records) moved to cc2.d88
# (155 free), the M4 precedent; MMLDRV needs 14.
# 2026-12-19: .CFAUOVL (2 records) and CFIO
# version 10 growth overflowed fd.d88 again;
# ECHO/TRUE/FALSE (already on cc2.d88 and
# tools.d88) came off and CAPSUM/CAPDET (4)
# moved to cc2.d88 as a pair.  WAVTAPE itself
# rides uni2.d88 and tools.d88 /BIN, the disks
# that carry .CFIO (fd.d88 has no .CFIO, so the
# AUX consumer could not load it there; the
# .CFAUOVL overlay alone rides fd.d88 like
# .CFLOOVL, for a resident-CFIO disk swap).
# RDGTST came off fd.d88 (2026-12-23, HD0: file layer:
# HDFTST joins HDDTST here and overflowed the cap;
# RDGTST remains on root.d88).
# BLINK came off fd.d88 (2026-12-23, HD0: file layer:
# .FS2WRT joins the module set and overflowed the cap;
# BLINK remains on root.d88 with RMM).
# REN + RCS came off fd.d88 (2026-12-21, TMSH TOS
# specification: front +9 records and the nmlib
# ENSURE grow-retry +3 records on each resident
# installer / test program here overflowed the cap;
# REN and RCS remain on the UNI# set and tools.d88).
# Redistribution 2026-12-18:
# fd.d88 had 15 free records; RGEDIT (69) + VSDATA
# (7) + VSHOOT growth (11) need 87, so M4 (80) and
# its sample MACRO.M4 (5) moved to cc2.d88, beside
# the other C tools (cc2 had 93 free, has .CFIO and
# TLINK; NEWASM itself stays on uni.d88, so copy
# M4/MACRO.M4 to the work disk or RAMDISK for the
# m4 -> NEWASM flow, docs/programs/m4.md).
python3 tools/mkvsdata build/vsdata.bin
# SOSTST/SOSGST moved fd -> tools.d88 (B15 FDIR
# paging/drive growth overflowed the full fd.d88).
python3 tools/mkd88 build/bootstub.bin build/fd.d88 0x2000 0x2000 full tp=1c
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/fd.d88 --label=FD --force
for d in BIN SHARE ETC; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/fd.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/fd.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/epool.bin /.EPOOL 0xd000
build/init.bin /.INIT 0x4000
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/cpmod.bin /.CPMMOD 0xd000
build/fatmod.bin /.FATMOD 0xd000
build/fatutl.bin /.FATUTL 0xd000
build/sosmod.bin /.SOSMOD 0xd000
build/sosutl.bin /.SOSUTL 0xd000
build/mnxmod.bin /.MNXMOD 0xd000
build/mnxutl.bin /.MNXUTL 0xd000
build/mnxwrt.bin /.MNXWRT 0xd000
build/mnxcmt.bin /.MNXCMT 0xd000
build/mnxdel.bin /.MNXDEL 0xd000
build/mnxmkl.bin /.MNXMKL 0xd000
build/mnxfmt.bin /.MNXFMT 0xd000
build/mnxrb.bin /.MNXRB 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/fs1mod.bin /.FS1MOD 0xd000
build/fs1wrt.bin /.FS1WRT 0xd000
build/fs1utl.bin /.FS1UTL 0xd000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/dbgovl.bin /.DBGOVL 0xefa0
build/sysovl.bin /.SYSOVL 0xefa0
build/serovl.bin /.SEROVL 0xefa0
build/schovl.bin /.SCHOVL 0xefa0
build/pathrun.bin /PATHRUN 0x4000
build/vsdata.bin /VSDATA 0
build/cpmtst.bin /BIN/CPMTST 0x4000
build/fattst.bin /BIN/FATTST 0x4000
build/sosmtst.bin /BIN/SOSMTST 0x4000
build/mnxtst.bin /BIN/MNXTST 0x4000
build/fs2tst.bin /BIN/FS2TST 0x4000
build/rebuild.bin /BIN/REBUILD 0x4000
build/fdir.bin /BIN/FDIR 0x4000
build/fcopy.bin /BIN/FCOPY 0x4000
build/fnew.bin /BIN/FNEW 0x4000
build/mktosd.bin /BIN/MKTOSD 0x4000
build/mktape.bin /BIN/MKTAPE 0x4000
build/fs1t.bin /BIN/FS1T 0x4000
build/mt.bin /BIN/MT 0x4000
build/tar.bin /BIN/TAR 0x4000
build/newfile.bin /BIN/NEWFILE 0x4000
build/tvi.bin /BIN/TVI 0x4000
build/tshell.bin /BIN/TISH 0x4000
build/tshell.bin /BIN/TSHELL 0x4000
build/tlink.bin /BIN/TLINK 0x4000
build/sar.bin /BIN/SAR 0x4000
build/fsutil.bin /BIN/FSUTIL 0x4000
build/date.bin /BIN/DATE 0x4000
build/time.bin /BIN/TIME 0x4000
build/diff.bin /BIN/DIFF 0x4000
build/patch.bin /BIN/PATCH 0x4000
build/rmm.bin /BIN/RMM 0x4000
build/keymon.bin /BIN/KEYMON 0x4000
build/touch.bin /BIN/TOUCH 0x4000
build/jcontst.bin /BIN/JCONTST 0x4000
build/ggtst.bin /BIN/GGTST 0x4000
build/sedrv.bin /BIN/SEDRV 0x4000
build/mmldrv.bin /BIN/MMLDRV 0x4000
build/setst.bin /BIN/SETST 0x4000
build/hooktst.bin /BIN/HOOKTST 0x4000
build/hddtst.bin /BIN/HDDTST 0x4000
build/hdftst.bin /BIN/HDFTST 0x4000
build/mmltst.bin /BIN/MMLTST 0x4000
build/vshoot.bin /BIN/VSHOOT 0x4000
build/cc/RGEDIT /BIN/RGEDIT 0x4000
build/cft1ovl.bin /SHARE/.CFT1OVL 0xc800
build/cfloovl.bin /SHARE/.CFLOOVL 0xc800
build/cfauovl.bin /SHARE/.CFAUOVL 0xc800
build/cfpiovl.bin /SHARE/.CFPIOVL 0xc800
build/cfseovl.bin /SHARE/.CFSEOVL 0xc800
src/INITRC /ETC/INITRC 0
EOF
# GWTST came off fd.d88 on 2026-12-26 (B22+B23
# growth overflowed the full disk by one block;
# the proof remains buildable from src/).
# .CFPTOVL is not on fd.d88: the disk is full
# (PTY opens there fail with the defined error 1;
# ddmap.d88 carries it beside CFIOTST).
# GRMTST / STDIOTST came off fd.d88 on 2026-12-24
# (TLINK span expansion grew TLINK by 6 records on a
# full disk; both proofs remain buildable from src/).
# SYSTST came off fd.d88 on 2026-12-23 (FSMVEN
# restore-preserve growth on a full disk; the
# proof remains buildable from src/).
# ARGTEST came off fd.d88 on 2026-12-23 (.FS2UTL
# grew by the embedded SASI body on a full disk;
# the test remains buildable from src/).
# DEVCTRL (2026-12-25, unified device control,
# docs/programs/devctrl.md) and MT joined ddmap.d88
# so all three delegates (MT / USE / USELOOP) sit
# beside PATHRUN + .EPOOL, which its returning-exec
# delegation needs; tools.d88 /BIN (the first
# choice) has 6 free records, far under DEVCTRL,
# and evicting a resident there was not worth it.
# dd-mmap exhibit disk (spec 3.7.8): bootable shell
# + EPOOL (EM0: backing) + PATHRUN (TOSR system
# loader) + DDMAP + DDHELLO sample + CFIO with its
# dd stream overlay + DDTST proof.  TISH came off:
# the set overflowed the 320-record volume.  .SEROVL
# joined 2026-12-25 so /DEV/SE (CFIO v14) works on
# this disk (tools.d88 has no .SEROVL and, after
# .CFSEOVL, no free record for one).  Shelf B9
# (2026-12-25) adds the CC-image exec proof set:
# CCHELLO (CC-generated TOSR image) plus TLINK +
# CCRT.OBJ + CCHELL.OBJ + CLIB.A + CCHELLO.C so
# the same image links on-machine with TLINK -r
# and runs under DDMAP exec from this disk alone.
python3 tools/mkd88 build/bootstub.bin build/ddmap.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/ddmap.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/init.bin .INIT 0x4000 \
    src/INITRC INITRC 0 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/serovl.bin .SEROVL 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/pathrun.bin PATHRUN 0x4000 \
    build/ddmap.bin DDMAP 0x4000 \
    build/ddhello.tosr DDHELLO 0xbc00 \
    build/heapdemo.tosr HEAPDEMO 0x0700 \
    build/ovlmgr.bin OVLMGR 0x4000 \
    build/ddovl.ovl DDOVL 0 \
    build/ovldemo.ovla OVLDEMO 0x4000 \
    build/fatovl.ovl FATOVL 0 \
    build/rreldemo.bin RRELDEMO 0x4000 \
    build/procmgr.bin PROCMGR 0x4000 \
    build/procsamp.bin PROCSAMP 0x4000 \
    build/procloop.bin PROCLOOP 0x4000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cfddovl.bin .CFDDOVL 0xc800 \
    build/cfhdovl.bin .CFHDOVL 0xc800 \
    build/cfloovl.bin .CFLOOVL 0xc800 \
    build/cfpiovl.bin .CFPIOVL 0xc800 \
    build/cfseovl.bin .CFSEOVL 0xc800 \
    build/cfptovl.bin .CFPTOVL 0xc800 \
    build/useloop.bin USELOOP 0x4000 \
    build/use.bin USE 0x4000 \
    build/mt.bin MT 0x4000 \
    build/pipe.bin PIPE 0x4000 \
    build/cc/DTERM DTERM 0x4000 \
    build/cc/SXFER SXFER 0x4000 \
    build/cc/DEVCTRL DEVCTRL 0x4000 \
    build/gfxset.bin GFXSET 0x4000 \
    build/cc/GFXCTL GFXCTL 0x4000 \
    build/gfxdrv.bin .GFXDRV 0x9000 \
    src/GFX.CFG GFX.CFG 0x6000 \
    build/gfxtst.bin GFXTST 0x4000 \
    build/dd.bin DD 0x4000 \
    build/lotst.bin LOTST 0x4000 \
    build/cfiotst.bin CFIOTST 0x4000 \
    build/hddrv.bin HDDRV 0x4000 \
    build/tlink.bin TLINK 0x4000 \
    build/cc/CCHELLO CCHELLO 0x4000 \
    src/cchello.c CCHELLO.C 0 \
    build/cc/CCHELL.OBJ CCHELL.OBJ 0 \
    build/cc/CCRT.OBJ CCRT.OBJ 0 \
    build/cc/CLIB.A CLIB.A 0 \
    build/ddtst.bin DDTST 0x4000
# Paging-binary disk (tech-22): FS1 ver.1 volume
# (32-bit sizes; a 64KB+ PGB1 container cannot live
# on a ver.0 volume whose size field is 16-bit).
# Minimal boot set + PAGEBIN + 80KB demo container.
python3 tools/mkd88 build/bootstub.bin build/pagebin.d88 0x2000 0x2000 full tp=1c
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/pagebin.d88 --label=PAGEBIN --force
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/pagebin.d88 /SHARE
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/pagebin.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/init.bin /.INIT 0x4000
src/INITRC /INITRC 0
build/epool.bin /.EPOOL 0xd000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/pathrun.bin /PATHRUN 0x4000
build/pagebin.bin /PAGEBIN 0x4000
build/pagedemo.pgb /PGDEMO 0
build/cfio.bin /.CFIO 0x9000
build/cfddovl.bin /.CFDDOVL 0xc800
build/cfio.bin /SHARE/.CFIO 0x9000
build/cfddovl.bin /SHARE/.CFDDOVL 0xc800
build/sysovl.bin /.SYSOVL 0xefa0
build/pmovl.bin /.PMOVL 0xf700
build/serovl.bin /.SEROVL 0xefa0
build/schovl.bin /.SCHOVL 0xefa0
build/dbgovl.bin /.DBGOVL 0xefa0
build/histmod.bin /.HISTMOD 0x9000
EOF
# FSMOD frame proof image (spec 3.7.3): product nucleus
# and front, test-registry veneer, test module/program.
# Not a published image; run FSMPRF on it in the harness.
python3 tools/mkd88 build/bootstub.bin build/fsmod-test.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/fsmod-test.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/fsmven-test.bin .FSMVEN 0xefa0 \
    build/fsmtst.bin .FSMMOD 0xd000 \
    build/fsmprf.bin FSMPRF 0x4000 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/cpmod.bin .CPMMOD 0xd000 \
    build/cpmtst.bin CPMTST 0x4000 \
    build/fatmod.bin .FATMOD 0xd000 \
    build/fatutl.bin .FATUTL 0xd000 \
    build/fattst.bin FATTST 0x4000 \
    build/sosmod.bin .SOSMOD 0xd000 \
    build/sosutl.bin .SOSUTL 0xd000 \
    build/sosmtst.bin SOSMTST 0x4000 \
    build/mnxmod.bin .MNXMOD 0xd000 \
    build/mnxutl.bin .MNXUTL 0xd000 \
    build/mnxwrt.bin .MNXWRT 0xd000 \
    build/mnxcmt.bin .MNXCMT 0xd000 \
    build/mnxdel.bin .MNXDEL 0xd000 \
    build/mnxmkl.bin .MNXMKL 0xd000 \
    build/mnxfmt.bin .MNXFMT 0xd000 \
    build/mnxrb.bin .MNXRB 0xd000 \
    build/mnxtst.bin MNXTST 0x4000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/fs2tst.bin FS2TST 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0
python3 tools/mkd88 build/bootstub.bin build/mced.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/mced.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/mced.bin MCED 0x4000
python3 tools/mkd88 build/bootstub.bin build/mdv.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/mdv.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/mdv.bin MDV 0x4000 \
    build/mdvovl.bin .MDVOVL 0x8000 \
    build/sced.bin SCED 0x4000 \
    build/ksced.bin KSCED 0x4000 \
    build/kjovl.bin .KJOVL 0x8000 \
    dict/kjdict-s.bin .KJDICT 0 \
    src/MDV.CFG MDV.CFG 0 \
    src/misaki8.fnt .MISAKI8 0 \
    src/INDEX.MD INDEX.MD 0 \
    src/GUIDE.MD GUIDE.MD 0 \
    src/REF.MD REF.MD 0 \
    src/JIS.MD JIS.MD 0 \
    src/KANJI.MD KANJI.MD 0 \
    build/rgcs.bin RGCS 0x4000
python3 tools/mkd88 build/bootstub.bin build/calc.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/calc.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/calc.bin CALC 0x4000 \
    build/calccfg.bin CALCCFG 0x4000 \
    build/excalc.bin .EXCALC 0 \
    build/exsfx.bin .EXCSFX 0 \
    build/exclay.bin .EXCLAY 0 \
    src/SAMPLE SAMPLE 0 \
    src/SAMPLE.CSV SAMPLE.CSV 0 \
    build/cc/COBASE COBASE 0x4000 \
    build/cfio.bin .CFIO 0x9000 \
    build/pathrun.bin PATHRUN 0x4000 \
    build/tscm.bin TSCM 0x4000 \
    build/tscmovl.bin .TSCMOVL 0 \
    src/obase.scm OBASE.SCM 0 \
    src/obmemo.scm OBMEMO.SCM 0 \
    src/obblob.scm OBBLOB.SCM 0 \
    src/obimp.scm OBIMP.SCM 0 \
    src/obbrow.scm OBBROW.SCM 0 \
    src/obsql.scm OBSQL.SCM 0
# COBASE/OBASE joined calc.d88 on 2026-12-26
# (B31 .browse: CALC must be findable on the
# same disk; the UNI# set has no room to
# co-locate them, calc.d88 does).
python3 tools/mkd88 build/bootstub.bin build/prt.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/prt.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/prt.bin PRT 0x4000 \
    src/PRTSMP.TXT PRTSMP.TXT 0 \
    src/PRTSMP.BMP PRTSMP.BMP 0
python3 tools/mkd88 build/bootstub.bin build/tinybasic.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/tinybasic.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/tbc.bin TBC 0x4000 \
    build/yahbc.bin YAHBC 0x4000 \
    build/tbi.bin TBI 0x4000 \
    build/tbiovl.bin .TBIOVL 0xC800 \
    build/tbiovl2.bin .TBIOVL2 0x7000 \
    build/tbiovl3.bin .TBIOVL3 0xC800 \
    build/tbiovl4.bin .TBIOVL4 0xD800 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/scmcore.bin .SCMCORE 0x9000 \
    build/scmcore2.bin .SCMCORE2 0xc800 \
    build/scmnt-a.bin .SCMNTA 0xefa0 \
    build/scmnt-b.bin .SCMNTB 0xefa0 \
    build/scmnt-c.bin .SCMNTC 0xefa0 \
    build/scmcold.bin .SCMCOLD 0xefa0 \
    build/cfio.bin .CFIO 0x9000 \
    src/scdrv.tb SCDRV.TB 0x8000 \
    src/fedrv.scm FEDRV.SCM 0 \
    src/fe1.scm FE1.SCM 0 \
    src/fib.tb FIB.TB 0x8000 \
    src/calc.tb CALC.TB 0x8000 \
    src/game.tb GAME.TB 0x8000 \
    src/scm.tb SCM.TB 0x8000 \
    src/fio.tb FIO.TB 0x8000
python3 tools/mkd88 build/bootstub.bin build/smallc.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/smallc.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/scc.bin SCC 0x4000 \
    build/sci.bin SCI 0x4000 \
    build/sciovl.bin .SCIOVL 0xC800 \
    build/sciovl2.bin .SCIOVL2 0xC800 \
    build/sciovl3.bin .SCIOVL3 0xC800 \
    build/sciovl4.bin .SCIOVL4 0xC800 \
    build/sciovl5.bin .SCIOVL5 0xD000 \
    build/sccovl.bin .SCCOVL 0xB2C0 \
    build/sciovl6.bin .SCIOVL6 0xB280 \
    build/sccobj.bin .SCCOBJ 0xB2C0 \
    build/sccclib.a SCCLIB.A 0 \
    build/cc/SCCRT.OBJ SCCRT.OBJ 0 \
    build/use.bin USE 0x4000 \
    build/hooksv.bin HOOKSV 0x4000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/scmcore.bin .SCMCORE 0x9000 \
    build/scmcore2.bin .SCMCORE2 0xc800 \
    build/scmnt-a.bin .SCMNTA 0xefa0 \
    build/scmnt-b.bin .SCMNTB 0xefa0 \
    build/scmnt-c.bin .SCMNTC 0xefa0 \
    build/scmcold.bin .SCMCOLD 0xefa0 \
    build/cfio.bin .CFIO 0x9000 \
    src/fib.c FIB.C 0x8000 \
    src/sccself1.c SCCSELF1.C 0 \
    src/sccself2.c SCCSELF2.C 0 \
    src/sccself3.c SCCSELF3.C 0 \
    src/sccself4.c SCCSELF4.C 0 \
    src/sccself5.c SCCSELF5.C 0 \
    src/scat.c SCAT.C 0 \
    src/sgrep.c SGREP.C 0 \
    src/swc.c SWC.C 0 \
    src/struct.c STRUCT.C 0x8000 \
    src/calc.c CALC.C 0x8000 \
    src/game.c GAME.C 0x8000 \
    src/scm.c SCM.C 0x8000 \
    src/fio.c FIO.C 0x8000 \
    src/sig.c SIG.C 0x8000 \
    src/lit.c LIT.C 0x8000 \
    src/scdrv.c SCDRV.C 0x8000 \
    src/ccsample.c SAMPLE.C 0 \
    src/algo.c ALGO.C 0 \
    src/algosamp.c ALGOSAMP.C 0 \
    src/algosam2.c ALGOSAM2.C 0 \
    src/algosam3.c ALGOSAM3.C 0 \
    src/fedrv.scm FEDRV.SCM 0 \
    src/fe1.scm FE1.SCM 0 \
    src/fe0.scm FE0.SCM 0 \
    src/fea.scm FEA.SCM 0 \
    src/feb.scm FEB.SCM 0
# CC disk: shell + CPP + CC resident/overlays + library
# objects and headers + TLINK, plus FSMVEN/
# FS2MOD/FS2UTL (FS1 directory scan beyond the legacy
# 15 entries; without them .CC8.OVL and later files are
# invisible), EPOOL (EMM overlay cache; without it overlay
# switching falls back to slow FD sector loads), CFIO
# (the library's file I/O) and MATHLIB.A (float core;
# printf %f and float arithmetic link it).  Float
# support grew the compiler past one disk: MATHLIB2.A
# (math.h functions), SCHEME.A, the Scheme-call sample
# and the C tools CCAT/CWC/CGREP moved to the companion
# cc2.d88 below.  The CPP split (2026-12-17) shrank CC
# (resident 32734 -> 27209, overlays 15 -> 13) but CPP
# itself is 28,799 bytes, so CLIB2.A (malloc archive),
# HOOKSV (signal) and the shell .HISTMOD/.DBGOVL modules
# moved off this disk to cc2.d88 (all already there);
# LINK.LST names RD0:CLIB2.A for the sample link.  CC
# is one OVLA single file (2026-12-24); the resident
# manager reopens it by launch path / fixed name.  The set is over 90KB for CC alone,
# so it gets its own disk instead of uni3.d88.
python3 tools/mkd88 build/bootstub.bin build/cc.d88 0x2000 0x2000 full tp=1c
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/cc.d88 --label=CC --force
for d in BIN LIB SHARE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/cc.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/cc.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/pathrun.bin /PATHRUN 0x4000
build/cc/LINK.LST /LINK.LST 0
build/cc/CPP /BIN/CPP 0x4000
build/cc/CC.ovla /BIN/CC 0x4000
build/cfio.bin /SHARE/.CFIO 0x9000
build/cc/CCRT.OBJ /LIB/CCRT.OBJ 0
build/cc/CLIB.A /LIB/CLIB.A 0
build/cc/MATHLIB.A /LIB/MATHLIB.A 0
EOF
# STRING.H/STDLIB.H moved off cc.d88 (2026-12-18:
# CCRT.OBJ RELB records + TLINK TOSR -r overflowed
# the disk by 7 records; both headers remain on
# cc3.d88 -- copy them to the work disk/RAMDISK
# beside SAMPLE.C for the sample flow, cc.md).
# SAMPLE.C moved off cc.d88 to smallc.d88 (2026-12-18:
# CFIO version 5 flush + the fflush sample checks
# overflowed cc.d88 by 12 records, and tools.d88 had
# only 10 free records; copy SAMPLE.C to the RAMDISK
# from smallc.d88 before the sample flow,
# docs/programs/cc.md).
# .FS2UTL moved off cc.d88 (2026-12-20: the CC
# optimizer growth overflowed the disk; .FSMVEN
# must stay -- without it PATHRUN cannot scan
# /BIN on the ver.1 volume, xmil-verified -- while
# .FS2UTL is the FORMAT/ENUM/RENAME/REBUILD write
# utility, remains on cc2.d88/cc3.d88, and the CC
# flow only reads).
# TLINK moved off cc.d88 (2026-12-22: CC/CPP grew
# for FS2 hierarchical file specification and the
# disk overflowed by 6 records; TLINK remains on
# cc2.d88/cc3.d88 -- copy it to the RAMDISK from
# cc2.d88 before the sample link, cc.md).
# SAR/TMAKE/MATH.H moved off cc.d88 (still on cc2.d88):
# the -S disassembler overlays needed their records.
# NEWASM itself stays on uni.d88.
# .EPOOL moved off cc.d88 (2026-12-25: LO0: file
# layer grew FS2MOD/FS2WRT by 2 blocks and MATHLIB.A
# no longer fit; without EPOOL overlay switching
# falls back to FD sector loads, cc.md).
# ECHO/TRUE moved off cc.d88 (RAMDISK limit lift + RD1:
# front growth overflowed the cap); they remain on
# shell.d88, the UNI# set and tools.d88.
# CC companion disk: the second half of the CC set
# that no longer fits cc.d88 after float support --
# MATHLIB2.A (math.h functions), SCHEME.A + the
# Scheme-call sample source, MATHSAMP.C, and the C
# tools.  CLIB2.A (malloc) joined it when CPP took
# its place on cc.d88 (2026-12-17); the SCMSAMP
# binary came off to make room (SCMSAMP.C remains;
# rebuild it with CPP+CC+TLINK).  Bootable shell
# disk; swap it in to copy an archive to the work
# disk or RAMDISK (COPY/DIR included) or link here
# with TLINK/SAR/TMAKE duplicated.
# ECHO/FALSE came off cc2.d88 on 2026-12-20 (DIR
# grew by the dd-mmap segment listing; both remain
# on root.d88 / uni3.d88 / fd.d88).  HOOKSV and
# TRUE followed the same day (SCHEME.A had also
# grown with scmbind; HOOKSV remains on uni3.d88,
# TRUE on root.d88 and the language disks).
# CCTST.C came off cc2.d88 on 2026-12-21 (DIR grew
# by the -r recursive listing on a full disk; the
# sample source remains in src/).
# MON and CFIOTST came off cc2.d88 on 2026-12-22
# (CLIB2.A grew by the REXEC/REXASM returning-exec
# members and REXEC.H joined /LIB; both moved to
# cdev.d88, and remain on tos.d88 / ddmap.d88).
# TMAKE followed the same day (CLIB2.A kept
# growing with the FS2 PATHRUN scan; TMAKE moved
# to cdev.d88), and so
# did CAPSUM / CAPDET / MACRO.M4 (moved to
# cdev.d88; their only disk), and finally M4
# itself (CLIB2.A front-cell/topslot saves;
# M4 moved to cdev.d88 beside MACRO.M4).
# TMAKE returned to cc2.d88 on 2026-12-23: the
# extension (variables / pattern / built-in rules
# / PATH search) grew it 2,448 -> 13,471 bytes,
# which no longer fits cc3.d88 (2 records free);
# cc2.d88 had 76 free, so BIN/TMAKE moved here
# and came off cc3.d88.  It also remains on
# cdev.d88 (root).
# SAMPLEPAD came off cc2.d88 on 2026-12-25 (LO0
# lock ledger kernel growth overflowed the disk
# by one block; it remains on tiad.d88).
# SCMSAMP.C came off cc2.d88 on 2026-12-26 (B20:
# CLIB2.A grew by the rexec rx_gfx member and the
# disk overflowed; the sample source remains in
# src/).
# MATHSMP2.C came off cc2.d88 on 2026-12-29 (B35:
# CLIB2.A grew by the generic signal table in
# stdlib and the disk overflowed; the sample
# source remains in src/mathsample2.c).
python3 tools/mkd88 build/bootstub.bin build/cc2.d88 0x2000 0x2000 full tp=1c
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/cc2.d88 --label=CC2 --force
for d in BIN LIB SHARE SAMPLE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/cc2.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/cc2.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/dbgovl.bin /.DBGOVL 0xefa0
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/epool.bin /.EPOOL 0xd000
build/pathrun.bin /PATHRUN 0x4000
build/histmod.bin /.HISTMOD 0x9000
build/tlink.bin /BIN/TLINK 0x4000
build/sar.bin /BIN/SAR 0x4000
build/tmake.bin /BIN/TMAKE 0x4000
build/copy.bin /BIN/COPY 0x4000
build/dir.bin /BIN/DIR 0x4000
build/cfio.bin /SHARE/.CFIO 0x9000
build/cc/CLIB2.A /LIB/CLIB2.A 0
build/cc/MATHLIB2.A /LIB/MATHLIB2.A 0
build/cc/SCHEME.A /LIB/SCHEME.A 0
src/math.h /LIB/MATH.H 0
src/stdio.h /LIB/STDIO.H 0
src/scheme.h /LIB/SCHEME.H 0
src/scmlib.h /LIB/SCMLIB.H 0
src/rexec.h /LIB/REXEC.H 0
build/scmcore.bin /SHARE/.SCMCORE 0x9000
EOF
# CC third disk (2026-12-18 clib full-set): the
# second-half archives CLIB3.A and CLIB4.A plus
# the new headers, the CLIBTST self-test sources
# and the C tools CCAT/CWC/CGREP (moved off cc2.d88
# when CLIB2.A grew).  They do not fit cc2.d88
# beside MATHLIB2.A/SCHEME.A, and one archive cannot
# hold them (64 KB file limit).  Bootable shell disk
# like cc2.d88; copy an archive to the work disk or
# RAMDISK, or link here.  Link order is CLIB4.A,
# CLIB3.A, CLIB2.A, then CLIB.A (docs/lang-cc.md).
# FALSE came off cc2.d88 2026-12-20 (SCHEME.A grew
# with scmbind; FALSE remains on uni3.d88 / fd.d88).
# FALSE came off cc3.d88 2026-12-19 (EPOOL grew to
# 16 records with NMADR RESOLVE/RELEASE and the disk
# overflowed by one block; FALSE remains on
# uni3.d88 / fd.d88).  TRUE came off cc3.d88
# 2026-12-20 (the FHS layout split /LIB and /SHARE,
# one more directory block on a full disk; TRUE
# remains on cc2.d88 / uni3.d88 / fd.d88).
# CLIBTST3.C came off cc3.d88 on 2026-12-21 (TMSH TOS
# specification front growth +9 records on a full
# disk; the sample source remains in src/).
# ECHO and CLIBTST4.C came off cc3.d88 on
# 2026-12-20 (DIR grew by the dd-mmap segment
# listing on a full disk; ECHO remains on root.d88
# / uni3.d88 / fd.d88, CLIBTST4.C in src/).
# CLIBTST2.C came off cc3.d88 on 2026-12-21 (DIR
# grew by the -r recursive listing; the sample
# source remains in src/).
# .EPOOL came off cc3.d88 on 2026-12-25 (LO0: file
# layer grew FS2MOD/FS2WRT/FS2UTL/COPY/DIR; overlay
# switching falls back to FD sector loads).
# TUPL came off cc3.d88 on 2026-12-24 (FEM joined
# CLIB4.A and FEM.H joined /LIB; TUPL remains on
# tiad.d88).
python3 tools/mkd88 build/bootstub.bin build/cc3.d88 0x2000 0x2000 full tp=1c
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/cc3.d88 --label=CC3 --force
for d in BIN LIB SHARE SAMPLE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/cc3.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/cc3.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/dbgovl.bin /.DBGOVL 0xefa0
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/pathrun.bin /PATHRUN 0x4000
build/histmod.bin /.HISTMOD 0x9000
build/cc/CCAT /BIN/CCAT 0x4000
build/cc/CWC /BIN/CWC 0x4000
build/cc/CGREP /BIN/CGREP 0x4000
build/tlink.bin /BIN/TLINK 0x4000
build/sar.bin /BIN/SAR 0x4000
build/copy.bin /BIN/COPY 0x4000
build/dir.bin /BIN/DIR 0x4000
build/cfio.bin /SHARE/.CFIO 0x9000
build/cc/CLIB3.A /LIB/CLIB3.A 0
build/cc/CLIB4.A /LIB/CLIB4.A 0
src/stdio.h /LIB/STDIO.H 0
src/string.h /LIB/STRING.H 0
src/stdlib.h /LIB/STDLIB.H 0
src/ctype.h /LIB/CTYPE.H 0
src/unistd.h /LIB/UNISTD.H 0
src/fcntl.h /LIB/FCNTL.H 0
src/errno.h /LIB/ERRNO.H 0
src/limits.h /LIB/LIMITS.H 0
src/float.h /LIB/FLOAT.H 0
src/stddef.h /LIB/STDDEF.H 0
src/stdarg.h /LIB/STDARG.H 0
src/assert.h /LIB/ASSERT.H 0
src/signal.h /LIB/SIGNAL.H 0
src/setjmp.h /LIB/SETJMP.H 0
src/time.h /LIB/TIME.H 0
src/locale.h /LIB/LOCALE.H 0
src/fem.h /LIB/FEM.H 0
EOF
# CLIBTST.C came off cc3.d88 on 2026-12-23 (CFIO
# grew by the embedded SASI body on a full disk;
# the sample source remains in src/).
# TPERL disk: shell + TPERL resident/overlays +
# FSMVEN/FS2MOD/FS2UTL (FS1 directory scan beyond
# the legacy 15 entries), EPOOL (EMM overlay cache;
# without it overlay switching falls back to slow
# FD sector loads), CFIO (script/module/file I/O)
# and the HELLO.PL sample with its GREET.PM
# module (LIBPATH default FD0:/SHARE;FD0:/LIB;
# RD0:/SHARE;RD0:/LIB).
# TPERL is one OVLA single file (2026-12-24).
python3 tools/mkd88 build/bootstub.bin build/tperl.d88 0x2000 0x2000 full tp=1c
# FS1 ver.1 since 2026-12-24: the OVLA single
# file exceeds the FS0 64KB file-size limit.
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/tperl.d88 --label=TPERL --force
for d in BIN LIB SHARE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/tperl.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/tperl.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/dbgovl.bin /.DBGOVL 0xefa0
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/epool.bin /.EPOOL 0xd000
build/pathrun.bin /PATHRUN 0x4000
build/histmod.bin /.HISTMOD 0x9000
build/cfio.bin /.CFIO 0x9000
build/cc/TPERL.ovla /BIN/TPERL 0x4000
src/HELLO.PL /HELLO.PL 0
src/GREET.PM /GREET.PM 0
EOF
# TPYTHON disk: shell + TPYTHON + HELLO.PY sample.
# Script reading uses the legacy FS services, so
# no .CFIO is needed for TPYTHON itself; the shell
# set matches cc3.d88 (cc3 is full, hence a
# dedicated disk like tperl.d88).
python3 tools/mkd88 build/bootstub.bin build/tpython.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/tpython.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cc/TPYTHON TPYTHON 0x4000 \
    src/HELLO.PY HELLO.PY 0 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# TPROLOG disk: shell + TPROLOG + FAMILY.PRO
# sample.  Script reading uses the legacy FS
# services, so no .CFIO is needed for TPROLOG
# itself; overlays load from the launch drive
# like TASH.  The shell set matches tpython.d88.
python3 tools/mkd88 build/bootstub.bin build/tprolog.d88 0x2000 0x2000 full tp=1c
# FS1 ver.1 since 2026-12-24: the OVLA single
# file exceeds the FS0 64KB file-size limit.
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/tprolog.d88 --label=TPROLOG --force
for d in BIN LIB SHARE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/tprolog.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/tprolog.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/dbgovl.bin /.DBGOVL 0xefa0
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/epool.bin /.EPOOL 0xd000
build/pathrun.bin /PATHRUN 0x4000
build/histmod.bin /.HISTMOD 0x9000
build/cfio.bin /.CFIO 0x9000
build/cc/TPROLOG.ovla /BIN/TPROLOG 0x4000
src/FAMILY.PRO /FAMILY.PRO 0
build/dir.bin /BIN/DIR 0x4000
build/echo.bin /BIN/ECHO 0x4000
build/true.bin /BIN/TRUE 0x4000
build/false.bin /BIN/FALSE 0x4000
EOF
# TFORTH disk: shell + TFORTH + HELLO.FTH
# sample.  Script reading uses the legacy FS
# services, so no .CFIO is needed for TFORTH
# itself; the shell set matches tpython.d88.
python3 tools/mkd88 build/bootstub.bin build/tforth.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/tforth.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cc/TFORTH TFORTH 0x4000 \
    src/HELLO.FTH HELLO.FTH 0 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# TGO disk: shell + TGO resident + .TGn.OVL
# overlays + HELLO.GO sample.
# Script reading uses the legacy FS services,
# so no .CFIO is needed for TGO itself; the
# shell set matches tforth.d88.
python3 tools/mkd88 build/bootstub.bin build/tgo.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/tgo.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cc/TGO TGO 0x4000 \
    build/cc/.TG1.OVL .TG1.OVL 0xc000 \
    build/cc/.TG2.OVL .TG2.OVL 0xc000 \
    build/cc/.TG3.OVL .TG3.OVL 0xc000 \
    build/cc/.TG4.OVL .TG4.OVL 0xc000 \
    build/cc/.TG5.OVL .TG5.OVL 0xc000 \
    build/cc/.TG6.OVL .TG6.OVL 0xc000 \
    build/cc/.TG7.OVL .TG7.OVL 0xc000 \
    build/cc/.TG8.OVL .TG8.OVL 0xc000 \
    build/cc/.TG9.OVL .TG9.OVL 0xc000 \
    build/cc/.TGA.OVL .TGA.OVL 0xc000 \
    build/cc/.TGB.OVL .TGB.OVL 0xc000 \
    src/HELLO.GO HELLO.GO 0 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# CASL disk: shell + TCASL + HELLO.CASL sample.
# Script reading uses the legacy FS services,
# so no .CFIO is needed for TCASL itself; the
# shell set matches tforth.d88.
python3 tools/mkd88 build/bootstub.bin build/casl.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/casl.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cc/TCASL TCASL 0x4000 \
    src/HELLO.CASL HELLO.CASL 0 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# TERL disk: shell + TERL + HELLO.ERL sample.
# Script reading uses the legacy FS services,
# so no .CFIO is needed for TERL itself; the
# shell set matches tforth.d88.
python3 tools/mkd88 build/bootstub.bin build/terl.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/terl.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cc/TERL TERL 0x4000 \
    build/cc/.TE1.OVL .TE1.OVL 0xc000 \
    build/cc/.TE2.OVL .TE2.OVL 0xc000 \
    build/cc/.TE3.OVL .TE3.OVL 0xc000 \
    build/cc/.TE4.OVL .TE4.OVL 0xc000 \
    build/cc/.TE5.OVL .TE5.OVL 0xc000 \
    build/cc/.TE6.OVL .TE6.OVL 0xc000 \
    build/cc/.TE7.OVL .TE7.OVL 0xc000 \
    src/HELLO.ERL HELLO.ERL 0 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# TOZ disk: shell + TOZ + HELLO.OZ sample.
# Script reading uses the legacy FS services,
# so no .CFIO is needed for TOZ itself; the
# shell set matches terl.d88.
python3 tools/mkd88 build/bootstub.bin build/toz.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/toz.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cc/TOZ TOZ 0x4000 \
    build/cc/.TO1.OVL .TO1.OVL 0xc000 \
    build/cc/.TO2.OVL .TO2.OVL 0xc000 \
    build/cc/.TO3.OVL .TO3.OVL 0xc000 \
    build/cc/.TO4.OVL .TO4.OVL 0xc000 \
    build/cc/.TO5.OVL .TO5.OVL 0xc000 \
    build/cc/.TO6.OVL .TO6.OVL 0xc000 \
    build/cc/.TO7.OVL .TO7.OVL 0xc000 \
    build/cc/.TO8.OVL .TO8.OVL 0xc000 \
    build/cc/.TO9.OVL .TO9.OVL 0xc000 \
    src/HELLO.OZ HELLO.OZ 0 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# TLUCID disk: shell + TLUCID + HELLO.LUC
# sample.  Script reading uses the legacy FS
# services, so no .CFIO is needed for TLUCID
# itself; the shell set matches toz.d88.
# TLUCID is a single resident image (no
# overlays): the demand-driven evaluator is
# small enough for the program seat.
python3 tools/mkd88 build/bootstub.bin build/tlucid.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/tlucid.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cc/TLUCID TLUCID 0x4000 \
    src/HELLO.LUC HELLO.LUC 0 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# TRUST disk: shell + TRUST + HELLO.RS
# sample.  Script reading uses the legacy FS
# services, so no .CFIO is needed for TRUST
# itself; the shell set matches tlucid.d88.
# TRUST resident + .TR1.OVL..TRB.OVL overlays
# (seat 0xC000) must sit on the boot drive
# root; the ownership/borrow checker is
# dynamic (see docs/lang-tinyrust.md).
python3 tools/mkd88 build/bootstub.bin build/trust.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/trust.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cc/TRUST TRUST 0x4000 \
    build/cc/.TR1.OVL .TR1.OVL 0xc000 \
    build/cc/.TR2.OVL .TR2.OVL 0xc000 \
    build/cc/.TR3.OVL .TR3.OVL 0xc000 \
    build/cc/.TR4.OVL .TR4.OVL 0xc000 \
    build/cc/.TR5.OVL .TR5.OVL 0xc000 \
    build/cc/.TR6.OVL .TR6.OVL 0xc000 \
    build/cc/.TR7.OVL .TR7.OVL 0xc000 \
    build/cc/.TR8.OVL .TR8.OVL 0xc000 \
    build/cc/.TR9.OVL .TR9.OVL 0xc000 \
    build/cc/.TRA.OVL .TRA.OVL 0xc000 \
    build/cc/.TRB.OVL .TRB.OVL 0xc000 \
    src/HELLO.RS HELLO.RS 0 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# THSP disk: shell + THSP + HELLO.HSP
# sample.  Script reading uses the legacy FS
# services, so no .CFIO is needed for THSP
# itself; the shell set matches tpython.d88.
python3 tools/mkd88 build/bootstub.bin build/thsp.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/thsp.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cc/THSP THSP 0x4000 \
    src/HELLO.HSP HELLO.HSP 0 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# TJULIA disk: shell + TJULIA + HELLO.JL
# sample.  Script reading uses the legacy FS
# services, so no .CFIO is needed for TJULIA
# itself; overlays load from the launch drive
# like TPROLOG.  The shell set matches
# tpython.d88.
python3 tools/mkd88 build/bootstub.bin build/tjulia.d88 0x2000 0x2000 full tp=1c
# FS1 ver.1 since 2026-12-24: the OVLA single
# file exceeds the FS0 64KB file-size limit.
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/tjulia.d88 --label=TJULIA --force
for d in BIN LIB SHARE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/tjulia.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/tjulia.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/dbgovl.bin /.DBGOVL 0xefa0
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/epool.bin /.EPOOL 0xd000
build/pathrun.bin /PATHRUN 0x4000
build/histmod.bin /.HISTMOD 0x9000
build/cfio.bin /.CFIO 0x9000
build/cc/TJULIA.ovla /BIN/TJULIA 0x4000
src/HELLO.JL /HELLO.JL 0
build/dir.bin /BIN/DIR 0x4000
build/echo.bin /BIN/ECHO 0x4000
build/true.bin /BIN/TRUE 0x4000
build/false.bin /BIN/FALSE 0x4000
EOF
# CDEV disk: shell + LINT/FMT/PROF/SDBG (C development
# aids, 2026-12-19) + samples.  The tools call the
# CFIO entries directly like M4, so .CFIO is on
# the disk; TRUE doubles as the SDBG sample target
# (load at C000, SDBG.MAP names its entry).
# CFILER (2026-12-22) joined with PATHRUN: its
# returning child execution stages PATHRUN from
# the root and needs .EPOOL (already here).  It
# does not fit tools.d88 / shell.d88 / root.d88 /
# uni2.d88 beside FILER.SCM (22/3/0/10 records
# free against its 110), so the TSCM script keeps
# those disks and CFILER lives here.  MON moved
# here from cc2.d88 the same day (CLIB2.A grew by
# the REXEC members; MON remains on tos.d88).
# CFIOTST also moved here then, but came off again
# 2026-12-24: the M4 on-machine rebuild kit
# (stage-4 self-build: M4.C..M4H.C + M4.H +
# CCRTM4.OBJ + M4.LST) needed the room, and
# CFIOTST remains on ddmap.d88.  The kit plus
# CPP/CC from cc.d88 and TLINK from cc2.d88, staged
# on one work disk, rebuilds M4 as RD0:M4NEW by
# hand (CPP/CC per TU, TLINK -d1 @M4.LST; TMAKE
# cannot run CC, its executor seat 0xC600 is
# inside CC's overlay seat); CCRTM4.OBJ is the trimmed
# runtime (the full CCRT.OBJ would push the image
# into the 0x9000 CFIO pool seat).
python3 tools/mkd88 build/bootstub.bin build/cdev.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/cdev.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/pathrun.bin PATHRUN 0x4000 \
    build/cc/CFILER CFILER 0x4000 \
    build/cat.bin CAT 0x4000 \
    build/sced.bin SCED 0x4000 \
    build/tmake.bin TMAKE 0x4000 \
    build/capsum.bin CAPSUM 0x4000 \
    build/capdet.bin CAPDET 0x4000 \
    build/cc/M4 M4 0x4000 \
    src/MACRO.M4 MACRO.M4 0 \
    src/m4.c M4.C 0 \
    src/m4b.c M4B.C 0 \
    src/m4c.c M4C.C 0 \
    src/m4d.c M4D.C 0 \
    src/m4e.c M4E.C 0 \
    src/m4f.c M4F.C 0 \
    src/m4g.c M4G.C 0 \
    src/m4h.c M4H.C 0 \
    src/m4.h M4.H 0 \
    build/cc/obj/ccrt_m4.obj CCRTM4.OBJ 0 \
    src/M4.LST M4.LST 0 \
    build/mon.bin MON 0x4000 \
    build/cc/LINT LINT 0x4000 \
    build/cc/FMT FMT 0x4000 \
    build/cc/PROF PROF 0x4000 \
    build/cc/KPROF KPROF 0x4000 \
    build/cc/SDBG SDBG 0x4000 \
    src/lintsamp.c LINTSMP.C 0 \
    src/fmtsamp.c FMTSMP.C 0 \
    src/profsamp.map PROF.MAP 0 \
    src/profsamp.txt PROF.SMP 0 \
    src/sdbgsamp.map SDBG.MAP 0 \
    build/copy.bin COPY 0x4000 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# PROFILER=kprof stops here: the profiler nucleus is
# larger than the standard one, so the full disks
# below (uni/tools, 0 records free) cannot carry it.
# The measurement disks are the ones built above,
# cdev.d88 (KPROF dump program) first of all; see
# docs/kprof.md.  Rebuild without KCFG to restore
# the standard build/ images.
if [ "$KCFG_PROFILER" = "kprof" ]; then
    echo "== kprof build done: build/cdev.d88 (KPROF) =="
    ls -l build/cdev.d88 build/shell.d88
    exit 0
fi
# TPJS disk: shell + TPJS + HELLO.JS sample.
# Script reading uses the legacy FS services, so
# no .CFIO is needed for TPJS itself; the shell
# set matches tpython.d88.
python3 tools/mkd88 build/bootstub.bin build/tpjs.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/tpjs.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cc/TPJS TPJS 0x4000 \
    src/HELLO.JS HELLO.JS 0 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# TLUA disk: shell + TLUA (OVLA single file) +
# HELLO.LUA sample.  Script reading uses the
# legacy FS services, so no .CFIO is needed for
# TLUA itself; the shell set matches
# tpython.d88.
python3 tools/mkd88 build/bootstub.bin build/tlua.d88 0x2000 0x2000 full tp=1c
# FS1 ver.1 since 2026-12-24: the OVLA single
# file exceeds the FS0 64KB file-size limit.
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/tlua.d88 --label=TLUA --force
for d in BIN LIB SHARE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/tlua.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/tlua.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/dbgovl.bin /.DBGOVL 0xefa0
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/epool.bin /.EPOOL 0xd000
build/pathrun.bin /PATHRUN 0x4000
build/histmod.bin /.HISTMOD 0x9000
build/cfio.bin /.CFIO 0x9000
build/cc/TLUA.ovla /BIN/TLUA 0x4000
src/HELLO.LUA /HELLO.LUA 0
build/dir.bin /BIN/DIR 0x4000
build/echo.bin /BIN/ECHO 0x4000
build/true.bin /BIN/TRUE 0x4000
build/false.bin /BIN/FALSE 0x4000
EOF
# TASH disk: shell + TASH (Tiny ash) + overlays +
# HELLO.SH sample.  Script reading uses the legacy
# FS services; overlays load from the launch drive
# like TPERL.  PATHRUN is the external-command
# loader TASH delegates to (needs EMM for the
# snapshot extent); DDHELLO is the TOSR-origin
# sample for external execution.
python3 tools/mkd88 build/bootstub.bin build/tash.d88 0x2000 0x2000 full tp=1c
# FS1 ver.1 since 2026-12-24: the OVLA single
# file exceeds the FS0 64KB file-size limit.
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/tash.d88 --label=TASH --force
for d in BIN LIB SHARE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/tash.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/tash.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/dbgovl.bin /.DBGOVL 0xefa0
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/epool.bin /.EPOOL 0xd000
build/histmod.bin /.HISTMOD 0x9000
build/cfio.bin /.CFIO 0x9000
build/cc/TASH.ovla /BIN/TASH 0x4000
src/HELLO.SH /HELLO.SH 0
build/pathrun.bin /PATHRUN 0x4000
build/ddhello.tosr /DDHELLO 0xbc00
build/dir.bin /BIN/DIR 0x4000
build/echo.bin /BIN/ECHO 0x4000
build/true.bin /BIN/TRUE 0x4000
build/false.bin /BIN/FALSE 0x4000
EOF
# TCLAS disk: shell + TCOBOL/TFORT/TPASCAL
# (Tiny classical languages, shared core)
# + HELLO.COB/HELLO.FOR/HELLO.PAS samples.
# Script reading uses the legacy FS
# services, so no .CFIO is needed for the
# interpreters themselves; the shell set
# matches tpython.d88.
python3 tools/mkd88 build/bootstub.bin build/tclas.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/tclas.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cc/TCOBOL TCOBOL 0x4000 \
    build/cc/TFORT TFORT 0x4000 \
    build/cc/TPASCAL TPASCAL 0x4000 \
    src/HELLO.COB HELLO.COB 0 \
    src/HELLO.FOR HELLO.FOR 0 \
    src/HELLO.PAS HELLO.PAS 0 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# TIAD disk: shell + TIAD (Tiny Intelligent
# Action Pad, text mode; the former TIAD
# dataflow language is TUPL, below) and
# the TIADAPP sample app.  Legacy FS carries
# app file load/save.
python3 tools/mkd88 build/bootstub.bin build/tiad.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/tiad.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/epool.bin .EPOOL 0xd000 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/cfio.bin .CFIO 0x9000 \
    build/cc/TIAD TIAD 0x4000 \
    build/cc/TUPL TUPL 0x4000 \
    build/pathrun.bin PATHRUN 0x4000 \
    src/TIADAPP TIADAPP 0 \
    src/SAMPLEPAD SAMPLEPAD 0 \
    build/dir.bin DIR 0x4000 \
    build/echo.bin ECHO 0x4000 \
    build/true.bin TRUE 0x4000 \
    build/false.bin FALSE 0x4000
# MAN disks: shell + MAN + MANINDEX + the generated
# pages (tools/mkmanpages from docs/programs, SJIS
# <TOPIC8>.1 plus alias copies), split balanced over
# the three disks in topic order.  Each disk carries
# the full index, so a missing page reports which
# disk holds it.  No DIR/ECHO/MORE: MAN pages itself
# and the page set leaves no room for extras.
# .DBGOVL/.GTLEDIT also came off the man set
# (2026-12-19, cp -r documentation growth overflowed
# the three disks; both remain on the other system
# disks, and MAN needs neither). .FS2UTL came off
# the same day (inventory B3 documentation growth;
# MAN only reads, the write-class overlay remains on
# the other system disks). .EPOOL came off the man
# set 2026-12-20 (CC optimizer documentation growth
# overflowed man.d88; MAN loads no overlays, so the
# EMM preload cache is dead weight here). PATHRUN
# came off the man set 2026-12-21 (TMSH TOS
# specification front growth +9 records overflowed
# man.d88 again; MAN needs only .FS2MOD + .CFIO, and
# PATHRUN remains on the other system disks). The
# shell-q/shell-b pages plus documentation growth
# then overflowed the three-disk set with no extras
# left, so the man set became four disks
# (man4.d88 added, 2026-12-21).
python3 tools/mkmanpages docs/programs build/manpages
for mandisk in 1 2 3 4; do
    if [ "$mandisk" = 1 ]; then manimg=build/man.d88; manlabel=MAN;
    else manimg=build/man$mandisk.d88; manlabel=MAN$mandisk; fi
    python3 tools/mkd88 build/bootstub.bin $manimg 0x2000 0x2000 full tp=1c
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create $manimg --label=$manlabel --force
for d in BIN SHARE MAN; do
        SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir $manimg /$d
    done
    while read -r host dest load; do
        SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put $manimg \
            "$host" "$dest" --load="$load" >/dev/null
    done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/cfio.bin /SHARE/.CFIO 0x9000
build/man.bin /BIN/MAN 0x4000
build/manpages/MANINDEX /MAN/MANINDEX 0
EOF
    while read -r manpage; do
        SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put $manimg \
            "build/manpages/$manpage" "/MAN/$manpage" --load=0 >/dev/null
    done < build/manpages/man$mandisk.list
done
# FALSE left cc.d88 (the pool-seat load guard grew the
# front by one record); it remains on uni3.d88 / fd.d88.
python3 tools/mkd88 build/bootstub.bin build/yahbi.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/yahbi.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/yahbi-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/serovl.bin .SEROVL 0xefa0 \
    build/yahbi_sa.bin YAHBI 0x4000 \
    build/scmcore.bin .SCMCORE 0x9000 \
    build/scmcore2.bin .SCMCORE2 0xc800 \
    build/scmnt-a.bin .SCMNTA 0xefa0 \
    build/scmnt-b.bin .SCMNTB 0xefa0 \
    build/scmnt-c.bin .SCMNTC 0xefa0 \
    build/scmcold.bin .SCMCOLD 0xefa0 \
    src/fib.bas FIB 0x8000 \
    src/guess.bas GUESS 0x8000 \
    src/scm.bas SCM 0x8000
python3 tools/mkd88 build/bootstub.bin build/disasm.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/disasm.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/disasm.bin DISASM 0x4000
python3 tools/mkd88 build/bootstub.bin build/rdbg.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/rdbg.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/rdbg.tosr RDBG 0x4000
python3 tools/mkd88 build/bootstub.bin build/edas.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/edas.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/edas.bin EDAS 0x4000 \
    build/edis.bin .EDIS 0x9000
python3 tools/mkd88 build/bootstub.bin build/ep56.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/ep56.d88 --fs0 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/gtledit-x1.bin .GTLEDIT 0xe180 \
    build/dbgovl.bin .DBGOVL 0xefa0 \
    build/serovl.bin .SEROVL 0xefa0 \
    build/rstub.bin RSTUB 0x4000 \
    build/tbi.bin TBI 0x4000 \
    build/scmcore.bin .SCMCORE 0x9000 \
    build/scmcore2.bin .SCMCORE2 0xc800 \
    build/scmnt-a.bin .SCMNTA 0xefa0 \
    build/scmnt-b.bin .SCMNTB 0xefa0 \
    build/scmnt-c.bin .SCMNTC 0xefa0 \
    build/scmcold.bin .SCMCOLD 0xefa0 \
    build/rhio.bin RHIO 0xD000 \
    build/rhfmt.bin RHFMT "$(cat build/fmtorg.txt)" \
    build/rhdemo.bin RHDEMO 0x8F00 \
    src/rhdbg.tb RHDBG.TB 0x8000 \
    build/kanji.bin KANJI 0x4000 \
    build/help.bin HELP 0x4000 \
    build/ep56test.bin EP56TEST 0x4000
# Tiny UNI# DISK (roadmap 254): the all-in-one FS1 disk set.
# Two 2D disks (320KB each, the plain-X1 ceiling) since
# 2026-12-14: everything fits across the pair.  Disk 1
# (uni.d88) is the everyday disk: shell, Scheme, SCED, the
# filter/pager family, file/media tools, MDV with MISAKI8
# kanji, EDAS, NEWASM, DISASM.  Disk 2 (uni2.d88)
# carries SCC/SCI, TBC/TBI, YAHBI, CALC, MCED, KSCED with
# KJDICT, TAR, RDBG, the S-OS / CP/M wrappers and PRT.
# Both boot standalone.  KSCED's font (MISAKI8) lives on
# disk 1 only: run MDV on disk 1 first so the font lands
# in the EMM pool (MDVFONT), then swap disks and KSCED
# reuses it.  See docs/uni-disk.md.  TLINK (roadmap
# 189, 24 blocks) does not fit either disk (uni 1 free
# block, uni2 0), so it ships on shell.d88 / fd.d88
# only until a redistribution frees space.  CAPDET moved
# to disk 2 in roadmap 179: the shell body's media-switch
# retry grew TOSBODY by one record and disk 1 overflowed;
# CAPSUM/CAPDET are independent drivers, so the pair
# splitting across the disks costs nothing.  CALC module
# auto-load (CALCCFG grew by 3 blocks) pushed disk 2 over
# again, so the PRT samples (PRTSMP.TXT/BMP, 3 blocks)
# left disk 2; they remain on images/prt.d88.  Gaiji
# font loading grew KJOVL by 2 blocks and disk 2
# overflowed once more, so CAPDET returned to disk 1
# (which EDAS unification had freed up), reuniting it
# with CAPSUM.  The TSCM stream primitives grew TSCM
# by 4 blocks on both disks and disk 2 overflowed
# again, so HELP/KANJI (8 blocks) moved to disk 1.
# FS1 ver.1 consumer follow-up grew the front (F ENUM
# listing), TSCM (dir-list) and COPY/REN/DEL/REBUILD;
# disk 1 overflowed by 8 blocks with disk 2 full, so
# SYSTST/BLINK (proof/demo, 12 blocks) left disk 1;
# they remain on shell.d88.  Roadmap 777: COBASE
# (C OBASE, 56 blocks) joined disk 2 beside
# OBASE.SCM; SCALC.SCM (demo, also on shell.d88)
# left disk 2 to make room.  Roadmap 777 (FILER side)
# grew .TSCMOVL by 7 blocks (file-primitive paths) and
# OBASE.SCM grew on disk 2, so RDBG (40 blocks,
# independent) moved from disk 2 to disk 1, whose free
# tail it exactly fills.  Init separation: CAPSUM/CAPDET
# left shell.d88 and disk 1 for fd.d88, freeing the
# records .INIT + INITRC need on the boot disks; the
# pair remains available on fd.d88.  RAMDISK limit lift
# + RD1 (2026-12-17) grew the front by 2 records on
# every boot disk and RESCTL by 2: the AWK/SED/GREP
# samples came off disk 1 (still on tools.d88 /SAMPLE),
# the FIB/CALC samples came off disk 2 (still on the
# language disks), and the proof programs GRMTST /
# HOOKTST / HDDTST / MMLTST / STDIOTST / SOSTST /
# SOSGST moved disk 3 -> fd.d88.
# .SYSOVL (2026-12-19, PCG writer + DISP_MODE
# overlay) needs 3 records: CAT came off disk 1
# (still on shell.d88 and tools.d88).
# HEAD/TAIL/SORT (2026-12-19, 38 records) join
# disk 1 with the filter family; RDBG (40) came
# off (still on rdbg.d88).
# Display-range forms (2026-12-19) grew TSCM /
# TSCMSH by 1 record each and overflowed disk 1
# by 1, so MKTAPE moved disk 1 -> disk 3 (still
# on shell.d88 / fd.d88).
python3 tools/mkd88 build/bootstub.bin build/uni.d88 0x2000 0x2000 full tp=1c
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/uni.d88 --label=UNI --force
for d in BIN SHARE ETC; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/uni.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/uni.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/init.bin /.INIT 0x4000
build/epool.bin /.EPOOL 0xd000
build/pathrun.bin /PATHRUN 0x4000
build/histmod.bin /.HISTMOD 0x9000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/dbgovl.bin /.DBGOVL 0xefa0
build/sysovl.bin /.SYSOVL 0xefa0
build/serovl.bin /.SEROVL 0xefa0
build/schovl.bin /.SCHOVL 0xefa0
build/shbody.scm /.SHBODY 0
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/tscmsh.bin /BIN/TSCMSH 0x4000
build/tscm.bin /BIN/TSCM 0x4000
build/sced.bin /BIN/SCED 0x4000
build/awk.bin /BIN/AWK 0x4000
build/sed.bin /BIN/SED 0x4000
build/grep.bin /BIN/GREP 0x4000
build/head.bin /BIN/HEAD 0x4000
build/tail.bin /BIN/TAIL 0x4000
build/sort.bin /BIN/SORT 0x4000
build/fdir.bin /BIN/FDIR 0x4000
build/fcopy.bin /BIN/FCOPY 0x4000
build/ren.bin /BIN/REN 0x4000
build/mdv.bin /BIN/MDV 0x4000
build/newasm.bin /BIN/NEWASM 0x4000
build/tscmovl.bin /SHARE/.TSCMOVL 0
build/mdvovl.bin /SHARE/.MDVOVL 0x8000
src/misaki8.fnt /SHARE/.MISAKI8 0
build/scmcore.bin /SHARE/.SCMCORE 0x9000
build/cfio.bin /SHARE/.CFIO 0x9000
src/INITRC /ETC/INITRC 0
EOF
# FNEW came off disk 1 (B29 .SHBODY growth; remains
# on fd.d88 / tools.d88).
# MORE came off disk 1 (2026-12-23, HD0: file layer:
# .FS2WRT joins the module set and overflowed the cap;
# MORE remains on shell.d88 / tools.d88).
# WC came off disk 1 (2026-12-24, INIT subdirectory
# paths grew .INIT by 1 record and overflowed the
# cap; WC remains on shell.d88 / root.d88 /
# tools.d88).
# .SYSOVL addition overflowed disk 2, so MDV.CFG
# came off disk 2 (still on
# mdv.d88; MDV itself is on disk 1).  Combined with
# the CFIO version 9 loop-device growth, CPMLD.SCM
# then overflowed disk 2 by 1 record and came off
# too (sample source remains in src/).
# CFIO version 10 (AUX tape audio) growth overflowed
# disk 2 by 1 record again; TAR (56 records, still
# on shell.d88 / fd.d88 / tools.d88) came off disk 2
# and MT + WAVTAPE + .CFAUOVL (24) joined it, so the
# UNI# set carries the tape-audio capture path.
# FS1 three-module split (2026-12-21, subdirectory
# growth): disk 2 carries .FS1MOD + .FS1WRT; .FS1UTL
# (enum/rename/rebuild/format) does not fit with the
# write overlay and came off disk 2 (still on
# tos/fd/uni3; defined failure from disk 2 alone).
# OVLA single-file support (2026-12-22) grew PATHRUN
# by 2 records and overflowed disk 2 (0 free), so
# CPMGST (CPMWRAP proof guest, still on shell.d88)
# came off disk 2.
# FS2 write-overlay split (2026-12-23, HD0: file
# layer): .FS2WRT joins disk 2 and overflowed it, so
# .FS1WRT came off disk 2 (the .FS1UTL precedent:
# FS1 writes from disk 2 alone are a defined failure;
# .FS1WRT remains on shell/fd/uni3/tools).
# SCC/SCI typedef + qualifier growth (2026-12-23:
# .SCCOVL/.SCIOVL6 +6 records) overflowed disk 2, so
# EXCLAY (CALC layout module, still on shell.d88 /
# smallc.d88) came off disk 2; SCC/SCI on disk 2 need
# their overlays.
# B22 tower modules .SCMNTA/B/C joining disk 3
# /SHARE (30 records, 2026-12-26) overflowed disk 3,
# so SOSFIL/SOSWRAP (32 records, still on shell.d88)
# came off disk 3.
# LESS search growth (+3 records, 2026-12-29 B34)
# overflowed tools.d88, so TAIL (10 records, still
# on shell/uni/root/tos) came off tools.d88.
# B22 Single FP5 growth of .TSCMOVL (+13 records,
# 2026-12-26) overflowed disk 2, so PIPE (6 records,
# still on fd.d88) came off disk 2; the B22 fetch
# staging front growth then overflowed it again, so
# FILER.SCM (still on shell.d88 and disk 1) came off
# disk 2 too.
# WAVTAPE T1B1 pack/unpack/music growth (2026-12-25,
# +9 records) overflowed disk 2, so CPMWRAP (still
# on shell.d88; its proof guest CPMGST already came
# off disk 2) came off disk 2.
python3 tools/mkd88 build/bootstub.bin build/uni2.d88 0x2000 0x2000 full tp=1c
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/uni2.d88 --label=UNI2 --force
for d in BIN SHARE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/uni2.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/uni2.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/epool.bin /.EPOOL 0xd000
build/pathrun.bin /PATHRUN 0x4000
build/histmod.bin /.HISTMOD 0x9000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/dbgovl.bin /.DBGOVL 0xefa0
build/sysovl.bin /.SYSOVL 0xefa0
build/serovl.bin /.SEROVL 0xefa0
build/schovl.bin /.SCHOVL 0xefa0
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/fs1mod.bin /.FS1MOD 0xd000
build/tscm.bin /BIN/TSCM 0x4000
build/scc.bin /BIN/SCC 0x4000
build/sci.bin /BIN/SCI 0x4000
build/tbc.bin /BIN/TBC 0x4000
build/tbi.bin /BIN/TBI 0x4000
build/yahbi.bin /BIN/YAHBI 0x4000
build/calc.bin /BIN/CALC 0x4000
build/mced.bin /BIN/MCED 0x4000
build/ksced.bin /BIN/KSCED 0x4000
build/mt.bin /BIN/MT 0x4000
build/wavtape.bin /BIN/WAVTAPE 0x4000
build/tscmovl.bin /SHARE/.TSCMOVL 0
build/scmcore.bin /SHARE/.SCMCORE 0x9000
build/cfio.bin /SHARE/.CFIO 0x9000
build/sciovl.bin /SHARE/.SCIOVL 0xC800
build/sciovl2.bin /SHARE/.SCIOVL2 0xC800
build/sciovl3.bin /SHARE/.SCIOVL3 0xC800
build/sccovl.bin /SHARE/.SCCOVL 0xB2C0
build/sciovl6.bin /SHARE/.SCIOVL6 0xB280
build/sccobj.bin /SHARE/.SCCOBJ 0xB2C0
build/tbiovl.bin /SHARE/.TBIOVL 0xC800
build/tbiovl2.bin /SHARE/.TBIOVL2 0x7000
build/excalc.bin /SHARE/.EXCALC 0
build/exsfx.bin /SHARE/.EXCSFX 0
build/kjovl.bin /SHARE/.KJOVL 0x8000
dict/kjdict-s.bin /SHARE/.KJDICT 0
build/cfauovl.bin /SHARE/.CFAUOVL 0xc800
build/cfpiovl.bin /SHARE/.CFPIOVL 0xc800
build/cfseovl.bin /SHARE/.CFSEOVL 0xc800
build/cfptovl.bin /SHARE/.CFPTOVL 0xc800
EOF
# SCC struct/union overlay growth (2026-12-21:
# .SCCOVL + .SCIOVL6, 35 records) overflowed disk 2,
# so CALCCFG (47 records, still on shell.d88) came
# off disk 2; SCC/SCI on disk 2 need their overlays.
# TMSH TOS specification (2026-12-21) front growth
# (+9 records) overflowed disk 2, so OBASE.SCM came
# off disk 2 (still on shell.d88 and disk 1).
# Disk 3 (uni3.d88, 2026-12-15 user decision: three
# disks are fine): the PATH/LIBPATH consumer growth
# (front fallback, TSCM primitives) overflowed disk 1
# again, so DATE/TIME/CAL/HELP/KANJI moved here from
# disk 1 and RMM/STDIOTST from disk 2; the room also
# takes the FS1 ver.1 set (FSMVEN/FS2MOD/FS2UTL/
# FSUTIL/PATHRUN) and TSHELL/DIFF/PATCH/RCS/TLINK,
# which never fit the two-disk set.  Boots standalone.
# HOOKSV v2 growth overflowed it again, so KEYMON
# (sample module, still on shell.d88) came off uni3.
# TOUCH/ECHO/TRUE/FALSE (with TMAKE) overflowed it
# again, so CFIOTST (proof, now on fd.d88) came off.
# Device-descriptor growth overflowed all three disks:
# the destructive FS2TST/CPMTST/FATTST/SOSMTST came off
# disk 3 (still on fd.d88/fsmod-test.d88), REBUILD moved
# disk 1 -> disk 3, and the GUESS sample came off disk 2
# (still on yahbi.d88).  The CFIO ver.1 loader growth
# then overflowed disk 3 by 2 records, so RDGTST (proof)
# moved to fd.d88; the PATHRUN return trampoline then
# overflowed it by 1 more, so HELLO.TSH came off disk 3
# (still on tools.d88 /SAMPLE).
# Command-line history (.HISTMOD + front growth) then
# overflowed disk 2 by 2 records, so the CALC samples
# SAMPLE/SAMPLE.CSV came off disk 2 (still on calc.d88).
# The same growth overflowed disk 3 by 3 records, so
# JCONTST (proof) moved disk 3 -> fd.d88.
# Device-name access (CFIO growth) overflowed disk 1,
# so NEWFILE came off disk 1 (still on fd.d88).
# TMSH PIN/UNPIN built-in (front +4 records) overflowed
# disk 3 at .SHBODY, so GUIDE.MD / REF.MD / KANJI.TXT /
# PAGE.TXT came off disk 3 (still on shell.d88 samples
# and tools.d88 /DOC + /SAMPLE).
# The PATHRUN return-trampoline raw reload (TMSH-direct
# -x front restore) then overflowed disk 3 by 1 record,
# so KANJI.MD came off disk 3 (still on mdv.d88 and
# tools.d88 /DOC).  TLINK TOSR -r growth (2026-12-18)
# then overflowed disk 3 by 1 record, so INDEX.MD
# came off disk 3 too (still on shell.d88 and
# tools.d88 /DOC).  CFIO version 7 tape growth then
# overflowed disk 3 at .SHBODY, so SOSLD.SCM came
# off disk 3 (sample source remains in src/).  CFIO
# version 9 loop-device growth (+1 record) then
# overflowed disk 3 at .SHBODY by 1 record, so
# TRUE / FALSE came off disk 3 (still on fd.d88
# and cc2.d88).  .SYSOVL addition then overflowed
# disk 3 at .SHBODY, so SAMPLE.WIC /
# WCAT.WIC came off disk 3 (sample sources remain
# in src/; WWC/WGREP stayed then).  MATCH3 GRAM
# background growth (+3 records, 2026-12-19) then
# overflowed disk 3 at .SHBODY, so WWC.WIC came
# off disk 3 too (sample source remains in src/;
# WGREP.WIC stays). TMSH TOS specification
# (2026-12-21: front +9, nmlib ENSURE grow-retry +3
# on each resident installer here, RESCTL +5)
# overflowed disk 3 again, so TLINK + SAR came off
# disk 3 (still on fd.d88, root.d88 and tools.d88).
python3 tools/mkd88 build/bootstub.bin build/uni3.d88 0x2000 0x2000 full tp=1c
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/uni3.d88 --label=UNI3 --force
for d in BIN SHARE SAMPLE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/uni3.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/uni3.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /.SHELL 0x4000
build/epool.bin /.EPOOL 0xd000
build/histmod.bin /.HISTMOD 0x9000
build/gtledit-x1.bin /.GTLEDIT 0xe180
build/dbgovl.bin /.DBGOVL 0xefa0
build/sysovl.bin /.SYSOVL 0xefa0
build/serovl.bin /.SEROVL 0xefa0
build/schovl.bin /.SCHOVL 0xefa0
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/cpmod.bin /.CPMMOD 0xd000
build/fatmod.bin /.FATMOD 0xd000
build/fatutl.bin /.FATUTL 0xd000
build/sosmod.bin /.SOSMOD 0xd000
build/sosutl.bin /.SOSUTL 0xd000
build/mnxmod.bin /.MNXMOD 0xd000
build/mnxutl.bin /.MNXUTL 0xd000
build/mnxwrt.bin /.MNXWRT 0xd000
build/mnxcmt.bin /.MNXCMT 0xd000
build/mnxdel.bin /.MNXDEL 0xd000
build/mnxmkl.bin /.MNXMKL 0xd000
build/mnxfmt.bin /.MNXFMT 0xd000
build/mnxrb.bin /.MNXRB 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/fs1mod.bin /.FS1MOD 0xd000
build/fs1wrt.bin /.FS1WRT 0xd000
build/fs1utl.bin /.FS1UTL 0xd000
build/pathrun.bin /PATHRUN 0x4000
build/gwdrv.bin /GWDRV 0x9000
build/gramsv.bin /GRAMSV 0x9000
build/fsutil.bin /BIN/FSUTIL 0x4000
build/rebuild.bin /BIN/REBUILD 0x4000
build/tshell.bin /BIN/TISH 0x4000
build/tvi.bin /BIN/TVI 0x4000
build/date.bin /BIN/DATE 0x4000
build/cal.bin /BIN/CAL 0x4000
build/help.bin /BIN/HELP 0x4000
build/kanji.bin /BIN/KANJI 0x4000
build/blink.bin /BIN/BLINK 0x4000
build/rmm.bin /BIN/RMM 0x4000
build/diff.bin /BIN/DIFF 0x4000
build/patch.bin /BIN/PATCH 0x4000
build/rcs.bin /BIN/RCS 0x4000
build/touch.bin /BIN/TOUCH 0x4000
build/raydemo.bin /BIN/RAYDEMO 0x4000
build/wics.bin /BIN/WICS 0x4000
build/wicsc.bin /BIN/WICSC 0x4000
build/hooksv.bin /BIN/HOOKSV 0x4000
build/hddrv.bin /BIN/HDDRV 0x4000
build/mmldrv.bin /BIN/MMLDRV 0x4000
build/jcon.bin /BIN/JCON 0x4000
build/ime.bin /BIN/IME 0x4000
build/width.bin /BIN/WIDTH 0x4000
build/resctl.bin /BIN/RESCTL 0x4000
build/rgcs.bin /BIN/RGCS 0x4000
build/disasm.bin /BIN/DISASM 0x4000
build/gramon.bin /BIN/GRAMON 0x4000
build/gramoff.bin /BIN/GRAMOFF 0x4000
build/prt.bin /BIN/PRT 0x4000
build/edas.bin /BIN/EDAS 0x4000
build/cc/COBASE /BIN/COBASE 0x4000
build/cfio.bin /SHARE/.CFIO 0x9000
build/scmcore.bin /SHARE/.SCMCORE 0x9000
build/scmcore2.bin /SHARE/.SCMCORE2 0xc800
build/scmnt-a.bin /SHARE/.SCMNTA 0xefa0
build/scmnt-b.bin /SHARE/.SCMNTB 0xefa0
build/scmnt-c.bin /SHARE/.SCMNTC 0xefa0
build/scmcold.bin /SHARE/.SCMCOLD 0xefa0
build/edis.bin /SHARE/.EDIS 0x9000
build/cpmgst.bin /BIN/CPMGST 0x0100
EOF
# MATCH3 came off uni3.d88 on 2026-12-26 (B31:
# COBASE grew 13427 -> 20295 bytes; the game
# source remains in src/match3.z80).
# SOSCRN came off uni3.d88 on 2026-12-25 (B13: JCON
# font/dict file loader +4 records; SOSCRN remains
# on the tools disk).
# SOSTST/SOSGST came off uni3.d88 on 2026-12-25
# (LO0: file layer grew FS2 modules/CFIO/DIFF/PATCH/
# TOUCH/FSUTIL; proofs remain on fd.d88).
# WGREP.WIC came off uni3.d88 on 2026-12-23
# (CFIO/DIR/COPY grew by the embedded SASI body
# on a full disk; the sample remains in src/).
# Root disk (2026-12-19 user request): a Minix
# root-disk style single boot disk, the UNI# disk 1
# image in spirit.  dd-mmap environment (DDMAP +
# PATHRUN + OVLMGR + .CFIO/.CFDDOVL + USELOOP/DD),
# convenience modules (.GTLEDIT/.HISTMOD/.DBGOVL/
# .SYSOVL, RMM+BLINK), TISH as the initial shell
# with BLINK auto-enabled from INITRC.ROOT
# (POOL/DDMAP init/RMM/BLINK/SHELL=TISH, so the
# dd-mmap ledger and dir SG0: work from the first
# prompt and the residents install as ledger
# entries), TSCM/TSCMSH, SCED,
# file operations (DIR/COPY first) and the filter
# family, all on one 2D disk with work room left
# for scripts.  TVI + RESCTL joined /BIN on
# 2026-12-20 (user request; .GTLEDIT was already
# aboard as the root dot-module): the MDV samples
# INDEX.MD/GUIDE.MD (no MDV on this disk), the
# DDHELLO demo and the TMSH full-text HELP came
# off to make room (samples/demo in src/ and on
# the ddmap/shell disks, HELP on shell/uni disks).
# FS1 ver.1 hierarchical volume
# (2026-12-19: the bootstub scans the ver.1 root
# and stays resident at 0100h as the bootstrap
# reader, spec 3.7.2/3.7.6): /BIN commands, /SHARE
# overlays, /ETC/INITRC, /DOC, /SAMPLE.  Root dot
# modules moved to /SHARE 2026-12-26 (user: DIR root
# unreadable); dot-name search root->/SHARE->/LIB
# finds them.  Root keeps only .TOSBODY (bootstub
# root scan), PATHRUN (self-reload) and DDOVL.  MORE came off
# root.d88 on 2026-12-22 (OVLA single-file support
# grew PATHRUN +2 records and OVLMGR +2 on a disk
# with 0 free; returned 2026-12-26, 53 free blocks
# measured, dir | more is the guinea-pig pipe form
# and MORE is its consumer).  AWK came off
# root.d88 on 2026-12-21 (TMSH TOS specification:
# front +9 records, RMM/BLINK +3 each, RESCTL +5
# overflowed the disk; AWK remains on shell.d88,
# the UNI# set and tools.d88).  Copy the disk
# to RAMDISK (FCOPY/COPY) and swap the FD for a
# FILER.SCM came off root.d88 on 2026-12-25 (LO0
# lock ledger + DD streaming growth overflowed the
# disk; it remains on shell/tools/uni2).
# ECHO and HELLO.TSH came off root.d88 on
# 2026-12-23 (DIR grew +2 records with the -v SG0:
# pool sections on a disk with 0 free; ECHO remains
# on shell/uni/fd, HELLO.TSH in src/).
# work disk; commands keep resolving through
# PATH from the RAMDISK /BIN.  See docs/root-disk.md.
python3 tools/mkd88 build/bootstub.bin build/root.d88 0x2000 0x2000 full tp=1c
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/root.d88 --label=ROOT --force
for d in BIN SHARE ETC DOC SAMPLE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/root.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/root.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/tapeos-x1.tosr /.TOSBODY 0x2000
build/shell-front.bin /SHARE/.SHELL 0x4000
build/init.bin /SHARE/.INIT 0x4000
build/epool.bin /SHARE/.EPOOL 0xd000
build/histmod.bin /SHARE/.HISTMOD 0x9000
build/gtledit-x1.bin /SHARE/.GTLEDIT 0xe180
build/dbgovl.bin /SHARE/.DBGOVL 0xefa0
build/sysovl.bin /SHARE/.SYSOVL 0xefa0
build/fsmven.bin /SHARE/.FSMVEN 0xefa0
build/fs2mod.bin /SHARE/.FS2MOD 0xd000
build/fs2wrt.bin /SHARE/.FS2WRT 0xd000
build/fs1mod.bin /SHARE/.FS1MOD 0xd000
build/fs1wrt.bin /SHARE/.FS1WRT 0xd000
build/fs2utl.bin /SHARE/.FS2UTL 0xd000
build/pathrun.bin /PATHRUN 0x4000
build/ddovl.ovl /DDOVL 0
build/shbody.scm /SHARE/.SHBODY 0
build/ddmap.bin /BIN/DDMAP 0x4000
build/ovlmgr.bin /BIN/OVLMGR 0x4000
build/useloop.bin /BIN/USELOOP 0x4000
build/dd.bin /BIN/DD 0x4000
build/tshell.bin /BIN/TISH 0x4000
build/rmm.bin /BIN/RMM 0x4000
build/blink.bin /BIN/BLINK 0x4000
build/width.bin /BIN/WIDTH 0x4000
build/resctl.bin /BIN/RESCTL 0x4000
build/tscm.bin /BIN/TSCM 0x4000
build/tscmsh.bin /BIN/TSCMSH 0x4000
build/sced.bin /BIN/SCED 0x4000
build/tvi.bin /BIN/TVI 0x4000
build/dir.bin /BIN/DIR 0x4000
build/copy.bin /BIN/COPY 0x4000
build/ren.bin /BIN/REN 0x4000
build/del.bin /BIN/DEL 0x4000
build/fdir.bin /BIN/FDIR 0x4000
build/fcopy.bin /BIN/FCOPY 0x4000
build/fsutil.bin /BIN/FSUTIL 0x4000
build/touch.bin /BIN/TOUCH 0x4000
build/cat.bin /BIN/CAT 0x4000
build/grep.bin /BIN/GREP 0x4000
build/wc.bin /BIN/WC 0x4000
build/head.bin /BIN/HEAD 0x4000
build/tail.bin /BIN/TAIL 0x4000
build/sort.bin /BIN/SORT 0x4000
build/sed.bin /BIN/SED 0x4000
build/less.bin /BIN/LESS 0x4000
build/more.bin /BIN/MORE 0x4000
build/true.bin /BIN/TRUE 0x4000
build/false.bin /BIN/FALSE 0x4000
build/cfio.bin /SHARE/.CFIO 0x9000
build/cfddovl.bin /SHARE/.CFDDOVL 0xc800
build/tscmovl.bin /SHARE/.TSCMOVL 0
build/scmcore.bin /SHARE/.SCMCORE 0x9000
src/INITRC.ROOT /ETC/INITRC 0
EOF
# FNEW came off root.d88 (B29 .SHBODY growth;
# remains on fd.d88 / tools.d88).
# REBUILD came off root.d88 and tools.d88
# (2026-12-23, HD0: file layer growth overflowed
# both caps; REBUILD remains on fd.d88 / uni3.d88).
# NEWFILE came off tools.d88 (2026-12-23, HD0: file
# layer: .FS2WRT joins the module set and overflowed
# the cap; NEWFILE remains on fd.d88).  NEWFILE
# also came off root.d88 the same day (embedded
# SASI body growth in DIR/COPY/REN/CFIO).
# TRUE / FALSE and the PAGE.TXT / HELLO.TSH samples
# came off tools.d88 on 2026-12-19 (CFIO version 9
# + .CFLOOVL overflowed it; TRUE/FALSE still on
# fd.d88 and cc2.d88, samples in src/).
# TAR came off tools.d88 on 2026-12-19 (CFIO
# version 10 + .CFAUOVL + WAVTAPE overflowed it;
# TAR remains on shell.d88 and fd.d88).
# GUIDE.MD / REF.MD came off tools.d88 on
# 2026-12-19 (display-range forms grew TSCM and
# FILER.SCM by 1 record each; MDV samples remain
# in src/ and on shell.d88).
# The RE.AWK/DATA.CSV/FRUIT.TXT/FIX.SED/VEG.TXT/
# KANJI.TXT samples came off tools.d88 on
# 2026-12-19 (COPY -r recursive copy grew COPY by
# 7 records and overflowed it; samples remain in
# src/, SUM.AWK stayed then; SUM.AWK came off
# tools.d88 on 2026-12-19 when EPOOL grew to 16
# records with NMADR RESOLVE/RELEASE, sample in src/).
# KANJI.MD and INDEX.MD came off tools.d88 on
# 2026-12-20 (CLIB.A grew with the -Os helper
# member; both docs remain in src/, INDEX.MD also
# on shell.d88 /DOC).  ECHO came off tools.d88 on
# 2026-12-20 (the FHS layout split /LIB and /SHARE,
# one more directory block on a full disk; ECHO
# remains on root.d88 / uni3.d88 / fd.d88).
# CAL came off tools.d88 on 2026-12-20 (DIR grew
# by the dd-mmap segment listing; CAL remains on
# root.d88 / shell.d88 / fd.d88).
# TIME came off tools.d88 on 2026-12-21 (COPY grew
# by 1 record with the uninitialised-destination
# check and empty-ver.0 upgrade; TIME remains on
# root.d88 / shell.d88 / fd.d88).
# OBASE.SCM came off tools.d88 on 2026-12-21 (TMSH
# TOS specification front growth +9 records
# overflowed the disk; OBASE.SCM remains on
# shell.d88 and uni.d88).
# DATE came off tools.d88 on 2026-12-21 (FILER.SCM
# grew with the u drive toggle; DATE remains on
# root.d88 / shell.d88 / fd.d88 / uni disks).
# Standard directory layout disk (2026-12-17): images/tools.d88
# is an FS1 ver.1 data disk (no .TOSBODY/.INIT, so not a
# boot disk itself; the system disks root/uni/shell/fd/
# man/cc sets are ver.1 bootable since 2026-12-19,
# spec 3.7.2/3.7.6) carrying the standard layout:
# /BIN commands, /LIB library archive + headers,
# /SHARE LIBPATH-wired overlays (.CFIO/.TSCMOVL,
# spec 3.7.6),
# /ETC/INITRC, /DOC docs, /SAMPLE samples.  Root keeps
# only the bootstrap exceptions (PATHRUN, .SHELL for
# front restore after -x, .FSMVEN/.FS2MOD/.FS2UTL,
# .EPOOL + FILER.SCM script).
# TSCM itself is a /BIN command (PATH finds it); its
# overlay is in /SHARE and the .SCM scripts stay root
# exceptions.  Boot from a UNI# disk, swap this
# in as FD0:, and the default PATH=FD0:/BIN;RD0:/BIN finds
# the commands.  SOURCE_DATE_EPOCH pins every mtime so the
# image is byte-reproducible.
python3 tools/mkd88 build/bootstub.bin build/tools.d88 0x2000 0x2000 full tp=1c
SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 create build/tools.d88 --label=TOOLS --force
for d in BIN LIB SHARE ETC DOC SAMPLE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir build/tools.d88 /$d
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put build/tools.d88 \
        "$host" "$dest" --load="$load" >/dev/null
done <<'EOF'
build/pathrun.bin /PATHRUN 0x4000
build/shell-front.bin /.SHELL 0x4000
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/cfio.bin /SHARE/.CFIO 0x9000
build/cfddovl.bin /SHARE/.CFDDOVL 0xc800
build/cft1ovl.bin /SHARE/.CFT1OVL 0xc800
build/cfhdovl.bin /SHARE/.CFHDOVL 0xc800
build/cfloovl.bin /SHARE/.CFLOOVL 0xc800
build/cfauovl.bin /SHARE/.CFAUOVL 0xc800
build/cfpiovl.bin /SHARE/.CFPIOVL 0xc800
build/use.bin /BIN/USE 0x4000
build/tscm.bin /BIN/TSCM 0x4000
build/tscmovl.bin /SHARE/.TSCMOVL 0
src/INITRC /ETC/INITRC 0
src/filer.scm /FILER.SCM 0
build/dir.bin /BIN/DIR 0x4000
build/fsutil.bin /BIN/FSUTIL 0x4000
build/mt.bin /BIN/MT 0x4000
build/cat.bin /BIN/CAT 0x4000
build/grep.bin /BIN/GREP 0x4000
build/sort.bin /BIN/SORT 0x4000
build/sed.bin /BIN/SED 0x4000
build/awk.bin /BIN/AWK 0x4000
build/less.bin /BIN/LESS 0x4000
build/diff.bin /BIN/DIFF 0x4000
build/patch.bin /BIN/PATCH 0x4000
build/rcs.bin /BIN/RCS 0x4000
build/copy.bin /BIN/COPY 0x4000
build/ren.bin /BIN/REN 0x4000
build/del.bin /BIN/DEL 0x4000
build/tlink.bin /BIN/TLINK 0x4000
build/sar.bin /BIN/SAR 0x4000
build/sostst.bin /BIN/SOSTST 0x8000
build/sosgst.bin /BIN/SOSGST 0x8000
build/soscrn.bin /BIN/SOSCRN 0x4000
build/tshell.bin /BIN/TISH 0x4000
build/cc/CLIB.A /LIB/CLIB.A 0
src/stdio.h /LIB/STDIO.H 0
src/string.h /LIB/STRING.H 0
src/stdlib.h /LIB/STDLIB.H 0
src/math.h /LIB/MATH.H 0
src/ctype.h /LIB/CTYPE.H 0
src/unistd.h /LIB/UNISTD.H 0
src/fcntl.h /LIB/FCNTL.H 0
src/errno.h /LIB/ERRNO.H 0
src/scheme.h /LIB/SCHEME.H 0
src/scmlib.h /LIB/SCMLIB.H 0
EOF
# B22 Single FP5 growth of .TSCMOVL (+13 records,
# 2026-12-26) overflowed tools.d88, so WC/HEAD
# (19 records, still on root/tos) came off tools.d88.
# .CFSEOVL is not on tools.d88: the disk is full
# (COPY growth, 2026-12-25) and it has no .SEROVL,
# so /DEV/SE is a defined failure there anyway.
# .EPOOL came off tools.d88 on 2026-12-25 (LO0:
# file layer growth; FD sector-load fallback).
# WAVTAPE came off tools.d88 on 2026-12-24 (TLINK
# span expansion growth on a full disk; WAVTAPE
# remains on uni2.d88).
# SOSCRN moved shell.d88 -> tools.d88 on 2026-12-28
# (B33: SOSFIL/SOSWRAP growth for #SET/#RESET/#NAME/
# #KILL + sequential chunks + the directory iterator
# overflowed shell.d88; SOSCRN is the standalone
# screen/key demo, SOSWRAP on shell.d88 carries the
# same routines, and the S-OS verification guests
# already live here).  CPMGST likewise moved
# shell.d88 -> uni3.d88 (the CPMWRAP proof guest;
# SOSGST already lives off shell.d88 the same way).
# MORE came off tools.d88 on 2026-12-26 (B16 FILER
# window reading + dir-list window form growth on
# a full disk; MORE remains on shell/UNI# disks,
# LESS stays here).
python3 tools/fs1v1 check build/tools.d88
# FS1 (roadmap 68): the tape image carries a shell body
# assembled at 0x1C00 (the two-stage boot's base), so a
# program loaded at 0x4000 cannot overwrite its tail.
# The IPL reads this image at classic speed whatever the
# preset; a tape4800 preset body still runs its tape
# IOCS at 4800 after boot.
rm -rf build/tape1c
mkdir -p build/tape1c
cp -r src build/tape1c/src
sed -i 's/^LOADADDR        equ     02000h/LOADADDR        equ     01c00h/' \
    build/tape1c/src/machine_x1.inc
(cd build/tape1c && "$PASMO" $TAPE_EQU src/tapeos.z80 tapeos-1c.bin)
# TOS standard-set boot disk (2026-12-21, docs/
# tos-disk.md): the root disk's TOS edition.  Flat
# FS0/FS1 (ver.0, 127 entries) volume -- FS2 is a
# foreign format on TOS, handled by the F tools and
# the standard commands' FS2 paths.  No .INIT and no
# INITRC: nothing auto-loads past the core service
# layer (.TOSBODY/.SHELL plus the FS/MM necessities
# .FSMVEN/.FS2MOD/.FS2UTL/.EPOOL, which load lazily);
# the standard residents GTLEDIT (dotless explicit-
# load image) / RMM / BLINK / MON are loaded by the
# user.  Standard external commands PWD/CWD/CD/DIR/
# COPY/DEL/REN/NEWFILE/MKDIR/DELDIR (DIR/COPY -r),
# plus the foreign-format FDIR/FCOPY/FNEW, FSUTIL,
# REBUILD and the media makers MKTAPE/MKTOSD as
# non-standard support, plus GRAMSV/GWDRV/RDGTST
# (2026-12-22): I G loads GRAMSV/GWDRV from drive 0,
# so the X1+GRAM scaled-down RD0 could not be made
# from this disk at all without them; RDGTST is the
# composite's self-check on the same disk.  This
# disk is FS1 (spec
# 3.7.9): MKDIR/DELDIR work on it directly, and the
# TOS scaled-down verification runs FS1-first.
python3 tools/mkd88 build/bootstub.bin build/tos.d88 0x2000 0x2000 full tp=1c
python3 tools/putfiles build/tos.d88 --fs1 \
    build/tapeos-x1.tosr .TOSBODY 0x2000 \
    build/shell-front.bin .SHELL 0x4000 \
    build/epool.bin .EPOOL 0xd000 \
    build/fsmven.bin .FSMVEN 0xefa0 \
    build/fs2mod.bin .FS2MOD 0xd000 \
    build/fs2wrt.bin .FS2WRT 0xd000 \
    build/fs2utl.bin .FS2UTL 0xd000 \
    build/fs1mod.bin .FS1MOD 0xd000 \
    build/fs1wrt.bin .FS1WRT 0xd000 \
    build/fs1utl.bin .FS1UTL 0xd000 \
    build/serovl.bin .SEROVL 0xefa0 \
    build/histmod.bin .HISTMOD 0x9000 \
    build/gtledit-x1.bin GTLEDIT 0xe180 \
    build/tvi.bin TVI 0x4000 \
    build/use.bin USE 0x4000 \
    build/rmm.bin RMM 0x4000 \
    build/blink.bin BLINK 0x4000 \
    build/mon.bin MON 0x4000 \
    build/pwd.bin PWD 0x4000 \
    build/cwd.bin CWD 0x4000 \
    build/cwd.bin CD 0x4000 \
    build/mkdir.bin MKDIR 0x4000 \
    build/deldir.bin DELDIR 0x4000 \
    build/dir.bin DIR 0x4000 \
    build/copy.bin COPY 0x4000 \
    build/del.bin DEL 0x4000 \
    build/ren.bin REN 0x4000 \
    build/newfile.bin NEWFILE 0x4000 \
    build/fsutil.bin FSUTIL 0x4000 \
    build/fdir.bin FDIR 0x4000 \
    build/fcopy.bin FCOPY 0x4000 \
    build/fnew.bin FNEW 0x4000 \
    build/rebuild.bin REBUILD 0x4000 \
    build/mktape.bin MKTAPE 0x4000 \
    build/mktosd.bin MKTOSD 0x4000 \
    build/gramsv.bin GRAMSV 0x9000 \
    build/gwdrv.bin GWDRV 0x9000 \
    build/rdgtst.bin RDGTST 0x4000
python3 tools/mkcmt build/tape1c/tapeos-1c.bin build/tapeos.cmt 0x1C00 0x1C00
# TOS standard-set tape (2026-12-21): the IPL-boot
# nucleus, then .SHELL and the whole standard set as
# ordinary tape programs the TMSH T command loads by
# name (T GTLEDIT / T RMM, G 4000 ...).  The nucleus
# tries the FD front first and then the next tape
# program, so this tape boots standalone to TMSH
# with no FD (front_load_tape, src/frontload.inc).
# images/tos.wav is this image through
# tools/wavclean, like tapeos.wav.
python3 tools/mkcmt build/tape1c/tapeos-1c.bin build/tos.cmt 0x1C00 0x1C00 \
    --file .SHELL:Bin:4000:build/shell-front.bin \
    --file .EPOOL:Bin:d000:build/epool.bin \
    --file GTLEDIT:Bin:e180:build/gtledit-x1.bin \
    --file RMM:Bin:4000:build/rmm.bin \
    --file BLINK:Bin:4000:build/blink.bin \
    --file MON:Bin:4000:build/mon.bin \
    --file PWD:Bin:4000:build/pwd.bin \
    --file CWD:Bin:4000:build/cwd.bin \
    --file CD:Bin:4000:build/cwd.bin \
    --file MKDIR:Bin:4000:build/mkdir.bin \
    --file DELDIR:Bin:4000:build/deldir.bin \
    --file DIR:Bin:4000:build/dir.bin \
    --file COPY:Bin:4000:build/copy.bin \
    --file DEL:Bin:4000:build/del.bin \
    --file REN:Bin:4000:build/ren.bin \
    --file NEWFILE:Bin:4000:build/newfile.bin \
    --file TVI:Bin:4000:build/tvi.bin
python3 tools/mktape --loader build/tsload.bin \
    --script src/stage2.scm --out build/tsboot.cmt \
    --file "TAPEOS:Bin:2000:build/tapeos-shell.bin" \
    --file "TSDEMO:Bin:8000:build/tsdemo.bin"

# FS1T sample container (spec 4.7): empty 16-block volume
# (256 records, RAMDISK-sized) for host/guest verification.
python3 tools/fs1t create build/fs1t.cmt --blocks=16 --force
python3 tools/fs1t check build/fs1t.cmt

# HD distribution image (2026-12-23, HD0: file layer,
# spec 2.17): a 4MB SASI HDD image carrying an FS2
# volume with the core command set, the FSMOD module
# set and HDREADME.TXT, for emulator users
# (XMIL_HDD_IMAGE=build/tapeos-hd.img; boot from FD/
# tape, install HDDRV, then DIR HD0:/ works). The
# image does not boot by itself. Published as
# images/tapeos-hd.img with a ROM-ledger entry.
python3 tools/hddimg create build/tapeos-hd.img 4 --force
SOURCE_DATE_EPOCH=1797433200 python3 tools/hddimg format \
    build/tapeos-hd.img --label=TAPEOSHD
for d in BIN SHARE ETC SAMPLE; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 mkdir \
        build/tapeos-hd.img /$d --raw
done
while read -r host dest load; do
    SOURCE_DATE_EPOCH=1797433200 python3 tools/fs1v1 put \
        build/tapeos-hd.img "$host" "$dest" \
        --load="$load" --raw >/dev/null
done <<'EOF'
src/HDREADME.TXT /README.TXT 0
build/fsmven.bin /.FSMVEN 0xefa0
build/fs2mod.bin /.FS2MOD 0xd000
build/fs2wrt.bin /.FS2WRT 0xd000
build/fs2utl.bin /.FS2UTL 0xd000
build/fs1mod.bin /.FS1MOD 0xd000
build/fs1wrt.bin /.FS1WRT 0xd000
build/fs1utl.bin /.FS1UTL 0xd000
build/dir.bin /BIN/DIR 0x4000
build/copy.bin /BIN/COPY 0x4000
build/del.bin /BIN/DEL 0x4000
build/ren.bin /BIN/REN 0x4000
build/fsutil.bin /BIN/FSUTIL 0x4000
build/touch.bin /BIN/TOUCH 0x4000
build/cat.bin /BIN/CAT 0x4000
build/grep.bin /BIN/GREP 0x4000
build/wc.bin /BIN/WC 0x4000
build/head.bin /BIN/HEAD 0x4000
build/tail.bin /BIN/TAIL 0x4000
build/sort.bin /BIN/SORT 0x4000
build/sed.bin /BIN/SED 0x4000
build/awk.bin /BIN/AWK 0x4000
build/more.bin /BIN/MORE 0x4000
build/less.bin /BIN/LESS 0x4000
build/diff.bin /BIN/DIFF 0x4000
build/patch.bin /BIN/PATCH 0x4000
build/rcs.bin /BIN/RCS 0x4000
build/tshell.bin /BIN/TISH 0x4000
build/tscm.bin /BIN/TSCM 0x4000
build/sced.bin /BIN/SCED 0x4000
build/tvi.bin /BIN/TVI 0x4000
build/date.bin /BIN/DATE 0x4000
build/time.bin /BIN/TIME 0x4000
build/cal.bin /BIN/CAL 0x4000
build/echo.bin /BIN/ECHO 0x4000
build/true.bin /BIN/TRUE 0x4000
build/false.bin /BIN/FALSE 0x4000
build/hddrv.bin /BIN/HDDRV 0x4000
build/hddtst.bin /BIN/HDDTST 0x4000
build/hdftst.bin /BIN/HDFTST 0x4000
build/fdir.bin /BIN/FDIR 0x4000
build/fcopy.bin /BIN/FCOPY 0x4000
build/fnew.bin /BIN/FNEW 0x4000
build/rebuild.bin /BIN/REBUILD 0x4000
build/newfile.bin /BIN/NEWFILE 0x4000
build/cfio.bin /SHARE/.CFIO 0x9000
build/cfddovl.bin /SHARE/.CFDDOVL 0xc800
build/cfhdovl.bin /SHARE/.CFHDOVL 0xc800
build/cfloovl.bin /SHARE/.CFLOOVL 0xc800
build/cft1ovl.bin /SHARE/.CFT1OVL 0xc800
build/cfauovl.bin /SHARE/.CFAUOVL 0xc800
build/cfpiovl.bin /SHARE/.CFPIOVL 0xc800
build/cfseovl.bin /SHARE/.CFSEOVL 0xc800
build/cfptovl.bin /SHARE/.CFPTOVL 0xc800
src/INITRC /ETC/INITRC 0
EOF
python3 tools/fs1v1 check build/tapeos-hd.img --raw
python3 tools/hddimg info build/tapeos-hd.img

# Exhibit source-code disk (2026-12-25): every src/ file on a
# 16MB HD image (main form; /SRC + SRCINDEX.TXT manifest).
# The 2D multi-disk form is on demand:
#   python3 tools/mksrcdisk 2d build/src2d
SOURCE_DATE_EPOCH=1797433200 python3 tools/mksrcdisk hd \
    build/tapeos-src.img
python3 tools/fs1v1 check build/tapeos-src.img --raw

echo "== done =="
ls -l build/
