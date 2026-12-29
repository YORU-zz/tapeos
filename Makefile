# TapeOS host build -- incremental wrapper around build.sh
#
# Written in the common subset of GNU make, BSD make and
# TMAKE (variables, pattern rules, $@/$</$*): no GNU
# functions, so GNU make, BSD make and the make in Termux
# on G64 alike accept it.
# build.sh remains the single build recipe; this Makefile
# only decides whether it needs to run at all, so a no-change
# `make` on a slow device (G64) returns immediately instead
# of rebuilding everything.
#
# Targets:
#   make          build into build/ (skipped when nothing
#                 under src/, tools/, config/, dict/, docs/programs/
#                 and neither build.sh nor this Makefile is
#                 newer than the stamp build/.make-stamp)
#   make images   build, then populate images/ with the
#                 distribution images (build/*.d88, *.img,
#                 *.cmt, the .wav tape forms via
#                 tools/wavclean, and tos-ipl.bin).
#                 images/font.d88 (tracked) and the persona
#                 disks (built separately, see below) are
#                 never touched.
#   make check    build, then run the same checks as CI
#                 (contract, ROM ledger, disk docs and
#                 fscompat freshness, smoke, source
#                 comments)
#   make clean    remove build/ (with the stamp) and the
#                 generated files under images/ except
#                 font.d88, persona-*.d88 and .gitignore
#   make build/awk.bin
#                 assemble one binary alone with pasmo
#                 (pattern rule src/%.z80 -> build/%.bin,
#                 plus explicit rules for renamed, -I,
#                 fixed --equ and asm_m4 outputs; see the
#                 generated section at the end).  Outputs
#                 one pasmo run cannot reproduce refuse
#                 with a pointer to the full build.  The
#                 stamp is not updated, so the next plain
#                 `make` still rebuilds everything the
#                 edit touched.
#   make build/uni.d88
#                 ensure one disk/image artifact (.d88,
#                 .img, .cmt, .tosr, .ovl, .ovla) is
#                 current: runs the full build only when
#                 inputs changed or the file is missing.
#
# Nothing here needs the executable bit: build.sh runs
# through `sh`, tools through python3/sh, so a checkout
# where chmod +x does not stick (G64 shared storage)
# builds the same.
#
# Environment passes through to build.sh unchanged:
#   PASMO=/path/to/pasmo make
#   GCC=/path/to/cc make
#   KCFG=config/tape4800.kcfg make
# A KCFG build always reruns build.sh (the stamp tracks the
# default configuration only); changing PASMO/GCC likewise
# needs `make clean` first to take effect.

STAMP = build/.make-stamp
PASMO ?= pasmo

all: build-stamp

# FORCE makes the recipe run on every invocation; the recipe
# itself compares mtimes and only reruns build.sh when an
# input is newer than the stamp.  Directory prerequisites
# alone would miss edits to existing files, and listing
# every source file would need non-POSIX make extensions,
# so the scan is done with find(1) in the recipe.
build-stamp: FORCE
	@if [ -n "$$KCFG" ]; then \
		echo "make: KCFG=$$KCFG -- running sh ./build.sh"; \
		sh ./build.sh && rm -f $(STAMP); \
	elif [ ! -f $(STAMP) ]; then \
		echo "make: no stamp -- running sh ./build.sh"; \
		sh ./build.sh && touch $(STAMP); \
	elif [ build.sh -nt $(STAMP) ] || [ Makefile -nt $(STAMP) ] || [ -n "`find src tools config dict docs/programs -name __pycache__ -prune -o -newer $(STAMP) -print 2>/dev/null | head -n 1`" ]; then \
		echo "make: inputs changed -- running sh ./build.sh"; \
		sh ./build.sh && touch $(STAMP); \
	else \
		echo "make: up to date (build/ unchanged; 'make clean' forces a rebuild)"; \
	fi

images: build-stamp
	@mkdir -p images
	cp build/*.d88 build/*.img build/*.cmt images/
	cp build/ipl.bin images/tos-ipl.bin
	python3 tools/wavclean build/tapeos.cmt images/tapeos.wav
	python3 tools/wavclean build/tos.cmt images/tos.wav
	python3 tools/wavclean build/tsboot.cmt images/tsboot.wav
	@echo "make: images/ updated"

check: build-stamp
	python3 tools/gen-makefile-targets.py --check
	sh tools/contract-check.sh
	python3 tools/check-rom-ledger
	python3 tools/mkdiskdocs --check
	python3 tools/fscompat --check
	python3 tools/smoke-check
	python3 tools/check-source-comments
	@echo "make: check OK"

clean:
	rm -rf build
	@for f in images/*.d88 images/*.img images/*.cmt images/*.wav images/tos-ipl.bin; do \
		case "$$f" in \
		images/font.d88|images/persona-*.d88) ;; \
		*) rm -f "$$f" ;; \
		esac; \
	done
	@echo "make: clean done (images/font.d88 and persona disks kept)"

# One disk/image artifact by name.  Disks are packed by
# build.sh as a whole, so this only ensures currency via
# the stamp (full build when inputs changed); a missing
# file despite a fresh stamp reruns the full build, and a
# name build.sh never produces is an error, not a silent
# success.
build/%.d88: build-stamp
	@if [ ! -f $@ ]; then \
		echo "make: $@ missing -- running sh ./build.sh"; \
		sh ./build.sh && { [ -n "$$KCFG" ] || touch $(STAMP); }; \
	fi
	@test -f $@ || { echo "make: $@ is not produced by build.sh" >&2; exit 1; }

build/%.img: build-stamp
	@if [ ! -f $@ ]; then \
		echo "make: $@ missing -- running sh ./build.sh"; \
		sh ./build.sh && { [ -n "$$KCFG" ] || touch $(STAMP); }; \
	fi
	@test -f $@ || { echo "make: $@ is not produced by build.sh" >&2; exit 1; }

build/%.cmt: build-stamp
	@if [ ! -f $@ ]; then \
		echo "make: $@ missing -- running sh ./build.sh"; \
		sh ./build.sh && { [ -n "$$KCFG" ] || touch $(STAMP); }; \
	fi
	@test -f $@ || { echo "make: $@ is not produced by build.sh" >&2; exit 1; }

build/%.tosr: build-stamp
	@if [ ! -f $@ ]; then \
		echo "make: $@ missing -- running sh ./build.sh"; \
		sh ./build.sh && { [ -n "$$KCFG" ] || touch $(STAMP); }; \
	fi
	@test -f $@ || { echo "make: $@ is not produced by build.sh" >&2; exit 1; }

build/%.ovl: build-stamp
	@if [ ! -f $@ ]; then \
		echo "make: $@ missing -- running sh ./build.sh"; \
		sh ./build.sh && { [ -n "$$KCFG" ] || touch $(STAMP); }; \
	fi
	@test -f $@ || { echo "make: $@ is not produced by build.sh" >&2; exit 1; }

build/%.ovla: build-stamp
	@if [ ! -f $@ ]; then \
		echo "make: $@ missing -- running sh ./build.sh"; \
		sh ./build.sh && { [ -n "$$KCFG" ] || touch $(STAMP); }; \
	fi
	@test -f $@ || { echo "make: $@ is not produced by build.sh" >&2; exit 1; }

FORCE:

# .PHONY is not POSIX; the FORCE prerequisite above is the
# portable equivalent for all/build-stamp, and images/check/
# clean have no files of those names in the tree (images/ is
# a directory, so it must be declared phony where supported
# to run its recipe -- GNU and BSD make both accept this).
.PHONY: all build-stamp images check clean FORCE

# --- BEGIN generated individual targets (tools/gen-makefile-targets.py) ---
# Do not edit by hand: rerun tools/gen-makefile-targets.py after
# changing a pasmo line in build.sh or adding a src/*.inc file.
# 117 same-name plain binaries via the pattern rule, 111 explicit
# rules (renamed / -I / fixed --equ / asm_m4), 16 guard rules
# refusing outputs one pasmo run cannot reproduce (full build).
# Every rule depends on all src/*.inc, so an include edit rebuilds
# the requested binary.  -I build rules also need the generated
# includes from one full `make` first.

INCS = src/arglib.inc src/awkfp.inc src/bf16.inc src/boot_x1.inc \
	src/calc_ex.inc src/capdef.inc src/capdet.inc src/capsum.inc \
	src/cmd_core.inc src/cmd_date.inc src/cmd_kanji.inc src/cmd_media.inc \
	src/cmd_mem.inc src/cmd_pin.inc src/cmd_pool.inc src/cmd_tape.inc \
	src/common.inc src/console.inc src/data_x1.inc src/datetime.inc \
	src/dbgdef.inc src/dbgstub.inc src/ddhello.inc src/diffpatch.inc \
	src/disasm_core.inc src/disasm_util.inc src/edcore.inc src/emmpool.inc \
	src/epadr.inc src/extiocs_x1.inc src/fat_core.inc src/fd_x1.inc \
	src/filter.inc src/fmtprog.inc src/frontload.inc src/fs1_core.inc \
	src/fs1prog.inc src/fs1t.inc src/fs2_core.inc src/fs2cons.inc \
	src/fs2utl.inc src/fs_core.inc src/fsmdef.inc src/ggdrv.inc \
	src/gram_x1.inc src/gramctl.inc src/hdbody.inc src/hddlib.inc \
	src/heapdemo.inc src/helpers.inc src/hooklib.inc src/hubsig.inc \
	src/imelib.inc src/kanji_x1.inc src/kb_x1.inc src/kprof.inc \
	src/kprofdef.inc src/lobody.inc src/lolock.inc src/looprec.inc \
	src/lzrc.inc src/machine_x1.inc src/minfo.inc src/mmllib.inc \
	src/mnx_core.inc src/nmadr.inc src/nmlib.inc src/nmpool.inc \
	src/nmtest.inc src/numtower.inc src/ovlhello.inc src/pager.inc \
	src/pathlib.inc src/poolgrow.inc src/poolhdr.inc src/prt_core.inc \
	src/ramdisk.inc src/regex.inc src/rmminst.inc src/rmmlib.inc \
	src/rrel.inc src/sccore.inc src/scdrvaux.inc src/scdrvcore.inc \
	src/scdrvdef.inc src/scdrvswap.inc src/scdrvvars.inc src/sched.inc \
	src/scroll.inc src/selib.inc src/seq.inc src/serial_x1.inc \
	src/shell.inc src/shellsvc.inc src/sos_core.inc src/stdiolib.inc \
	src/tail.inc src/tape_x1.inc src/tbcore.inc src/template_x1.inc \
	src/tishhook.inc src/tmake-common.inc src/tscm-ovl-autoload.inc src/tscm-ovl-errland.inc \
	src/tscm-ovl-exec-a.inc src/tscm-ovl-exec-b.inc src/tscm-ovl-file.inc src/tscm-ovl-foreign.inc \
	src/tscm-ovl-init.inc src/tscm-ovl-misc.inc src/tscm-ovl-mod.inc src/tscm-ovl-rdrprt.inc \
	src/tscm-ovl-res.inc src/tscm-ovl-sched.inc src/tscm-ovl-seg.inc src/tscm-ovl-stream.inc \
	src/tscore.inc src/veropt.inc src/vram_x1.inc src/ybcore.inc \
	src/ybfile.inc src/ybfp.inc src/ybfp2.inc src/ybgfx.inc \
	src/ybstmt.inc

build/%.bin: src/%.z80 $(INCS)
	mkdir -p build
	$(PASMO) $< $@ build/$*.lst

build/tapeos.bin: src/boot.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/boot.z80 $@ build/tapeos.lst
build/ipl.bin: src/ipl_x1.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/ipl_x1.z80 $@ build/ipl.lst
build/bootstub-core.bin: src/bootstub_core.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/bootstub_core.z80 $@
build/bootstub.bin: src/bootstub_x1.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I build src/bootstub_x1.z80 $@ build/bootstub.lst
build/gtledit-x1.bin: src/gtledit.z80 $(INCS)
	mkdir -p build
	$(PASMO) --equ IOCS_BASE=0e400h --equ GTLED_SEAT=$$(python3 tools/address_ledger get gtledit-x1) --equ GTLED_CURX=0e900h src/gtledit.z80 $@
build/pwd.bin: src/fsutil.z80 $(INCS)
	mkdir -p build
	$(PASMO) --equ FSUTIL_PRESET=1 src/fsutil.z80 $@
build/cwd.bin: src/fsutil.z80 $(INCS)
	mkdir -p build
	$(PASMO) --equ FSUTIL_PRESET=2 src/fsutil.z80 $@
build/mkdir.bin: src/fsutil.z80 $(INCS)
	mkdir -p build
	$(PASMO) --equ FSUTIL_PRESET=3 src/fsutil.z80 $@
build/deldir.bin: src/fsutil.z80 $(INCS)
	mkdir -p build
	$(PASMO) --equ FSUTIL_PRESET=4 src/fsutil.z80 $@
build/echo.bin: src/echo.z80 $(INCS)
	mkdir -p build
	python3 tools/m4expand.py src/echo.z80 > build/echo.m4.z80
	$(PASMO) build/echo.m4.z80 $@ build/echo.lst
build/true.bin: src/true.z80 $(INCS)
	mkdir -p build
	python3 tools/m4expand.py src/true.z80 > build/true.m4.z80
	$(PASMO) build/true.m4.z80 $@ build/true.lst
build/false.bin: src/false.z80 $(INCS)
	mkdir -p build
	python3 tools/m4expand.py src/false.z80 > build/false.m4.z80
	$(PASMO) build/false.m4.z80 $@ build/false.lst
build/mktosd-pc88.bin: src/mktosd_pc88.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/mktosd_pc88.z80 $@
build/fs1t-mz.bin: src/fs1t_mz.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/fs1t_mz.z80 $@
build/mt-mz.bin: src/mt_mz.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/mt_mz.z80 $@
build/mktape-mz80b.bin: src/mktape_mz80b.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/mktape_mz80b.z80 $@
build/mktape-mz80k.bin: src/mktape_mz80k.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/mktape_mz80k.z80 $@
build/tshell-body.bin: src/tshell.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/tshell.z80 $@ build/tshell.lst
build/pmovl.bin: src/pmovl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/pmovl.z80 $@ build/pmovl.lst
build/pathrun-body.bin: src/pathrun.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/pathrun.z80 $@ build/pathrun.lst
build/use-body.bin: src/use.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/use.z80 $@ build/use.lst
build/init-body.bin: src/init.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/init.z80 $@ build/init.lst
build/fsmven.bin: src/fsmven.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fsmven.z80 $@ build/fsmven.lst
build/fsmven-test.bin: src/fsmven.z80 $(INCS)
	mkdir -p build
	$(PASMO) --equ FSM_REG_TEST=1 -I src src/fsmven.z80 $@
build/fs2mod.bin: src/fs2mod.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fs2mod.z80 $@ build/fs2mod.lst
build/fs2wrt.bin: src/fs2wrt.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fs2wrt.z80 $@ build/fs2wrt.lst
build/fs2utl.bin: src/fs2utl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fs2utl.z80 $@ build/fs2utl.lst
build/fs1mod.bin: src/fs1mod.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fs1mod.z80 $@ build/fs1mod.lst
build/fs1utl.bin: src/fs1utl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fs1utl.z80 $@ build/fs1utl.lst
build/fs1wrt.bin: src/fs1wrt.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fs1wrt.z80 $@ build/fs1wrt.lst
build/fs2tst.bin: src/fs2tst.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fs2tst.z80 $@ build/fs2tst.lst
build/cpmod.bin: src/cpmod.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/cpmod.z80 $@ build/cpmod.lst
build/cpmtst.bin: src/cpmtst.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/cpmtst.z80 $@ build/cpmtst.lst
build/fatmod.bin: src/fatmod.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fatmod.z80 $@ build/fatmod.lst
build/fatutl.bin: src/fatutl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fatutl.z80 $@ build/fatutl.lst
build/fattst.bin: src/fattst.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fattst.z80 $@ build/fattst.lst
build/sosmod.bin: src/sosmod.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/sosmod.z80 $@ build/sosmod.lst
build/sosutl.bin: src/sosutl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/sosutl.z80 $@ build/sosutl.lst
build/sosmtst.bin: src/sosmtst.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/sosmtst.z80 $@ build/sosmtst.lst
build/mnxmod.bin: src/mnxmod.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/mnxmod.z80 $@ build/mnxmod.lst
build/mnxutl.bin: src/mnxutl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/mnxutl.z80 $@ build/mnxutl.lst
build/mnxwrt.bin: src/mnxwrt.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/mnxwrt.z80 $@ build/mnxwrt.lst
build/mnxcmt.bin: src/mnxcmt.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/mnxcmt.z80 $@ build/mnxcmt.lst
build/mnxdel.bin: src/mnxdel.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/mnxdel.z80 $@ build/mnxdel.lst
build/mnxmkl.bin: src/mnxmkl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/mnxmkl.z80 $@ build/mnxmkl.lst
build/mnxfmt.bin: src/mnxfmt.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/mnxfmt.z80 $@ build/mnxfmt.lst
build/mnxrb.bin: src/mnxrb.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/mnxrb.z80 $@ build/mnxrb.lst
build/mnxtst.bin: src/mnxtst.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/mnxtst.z80 $@ build/mnxtst.lst
build/fsmtst.bin: src/fsmtst.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fsmtst.z80 $@ build/fsmtst.lst
build/fsmprf.bin: src/fsmprf.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fsmprf.z80 $@ build/fsmprf.lst
build/hdftst.bin: src/hdftst.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/hdftst.z80 $@ build/hdftst.lst
build/gfxdrv.bin: src/gfxdrv.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/gfxdrv.z80 $@ build/gfxdrv.lst
build/jcontst.bin: src/jcontst.z80 $(INCS)
	mkdir -p build
	python3 tools/m4expand.py src/jcontst.z80 > build/jcontst.m4.z80
	$(PASMO) build/jcontst.m4.z80 $@ build/jcontst.lst
build/dbgovl.bin: src/dbgovl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/dbgovl.z80 $@ build/dbgovl.lst
build/sysovl.bin: src/sysovl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/sysovl.z80 $@ build/sysovl.lst
build/serovl.bin: src/serovl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/serovl.z80 $@ build/serovl.lst
build/schovl.bin: src/schovl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/schovl.z80 $@ build/schovl.lst
build/sced.bin: src/sced.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/sced.z80 $@ build/sced.lst
build/ksced.bin: src/sced.z80 $(INCS)
	mkdir -p build
	$(PASMO) --equ KJ_ED=1 -I src src/sced.z80 $@ build/ksced.lst
build/mced.bin: src/mced.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/mced.z80 $@ build/mced.lst
build/mdv.bin: src/mdv.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/mdv.z80 $@ build/mdv.lst
build/prt.bin: src/prt.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/prt.z80 $@ build/prt.lst
build/tbc.bin: src/tbc.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/tbc.z80 $@ build/tbc.lst
build/yahbc.bin: src/tbc.z80 $(INCS)
	mkdir -p build
	$(PASMO) --equ YAHBC_BUILD=1 -I src -I build src/tbc.z80 $@ build/yahbc.lst
build/tbi.bin: src/tbi.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/tbi.z80 $@ build/tbi.lst
build/tbiovl.bin: src/tbiovl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/tbiovl.z80 $@ build/tbiovl.lst
build/tbiovl2.bin: src/tbiovl2.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/tbiovl2.z80 $@ build/tbiovl2.lst
build/tbidrvstub.bin: src/tbidrvstub.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/tbidrvstub.z80 $@ build/tbidrvstub.lst
build/tbidrvtramp.bin: src/tbidrvtramp.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/tbidrvtramp.z80 $@ build/tbidrvtramp.lst
build/tbiovl3.bin: src/tbiovl3.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/tbiovl3.z80 $@ build/tbiovl3.lst
build/tbiovl4.bin: src/tbiovl4.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/tbiovl4.z80 $@ build/tbiovl4.lst
build/cfddovl.bin: src/cfio-dd.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/cfio-dd.z80 $@ build/cfddovl.lst
build/cft1ovl.bin: src/cfio-t1.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/cfio-t1.z80 $@ build/cft1ovl.lst
build/cfhdovl.bin: src/cfio-hd.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/cfio-hd.z80 $@ build/cfhdovl.lst
build/cfloovl.bin: src/cfio-lo.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/cfio-lo.z80 $@ build/cfloovl.lst
build/cfauovl.bin: src/cfio-aux.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/cfio-aux.z80 $@ build/cfauovl.lst
build/cfpiovl.bin: src/cfio-pipe.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/cfio-pipe.z80 $@ build/cfpiovl.lst
build/cfseovl.bin: src/cfio-se.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/cfio-se.z80 $@ build/cfseovl.lst
build/cfptovl.bin: src/cfio-pty.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/cfio-pty.z80 $@ build/cfptovl.lst
build/scc.bin: src/scc.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/scc.z80 $@ build/scc.lst
build/sci.bin: src/sci.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/sci.z80 $@ build/sci.lst
build/sccovl.bin: src/sccovl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/sccovl.z80 $@ build/sccovl.lst
build/sciovl6.bin: src/sciovl6.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/sciovl6.z80 $@ build/sciovl6.lst
build/sccobj.bin: src/sccobj.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/sccobj.z80 $@ build/sccobj.lst
build/swstub.bin: src/swstub.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/swstub.z80 $@ build/swstub.lst
build/sciovl.bin: src/sciovl.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/sciovl.z80 $@ build/sciovl.lst
build/sciovl2.bin: src/sciovl2.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/sciovl2.z80 $@ build/sciovl2.lst
build/sciovl3.bin: src/sciovl3.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/sciovl3.z80 $@ build/sciovl3.lst
build/scdrvstub.bin: src/scdrvstub.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/scdrvstub.z80 $@ build/scdrvstub.lst
build/scdrvtramp.bin: src/scdrvtramp.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/scdrvtramp.z80 $@ build/scdrvtramp.lst
build/sciovl4.bin: src/sciovl4.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/sciovl4.z80 $@ build/sciovl4.lst
build/sciovl5.bin: src/sciovl5.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/sciovl5.z80 $@ build/sciovl5.lst
build/kanji.bin: src/kanji.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/kanji.z80 $@ build/kanji.lst
build/help.bin: src/help.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/help.z80 $@ build/help.lst
build/fddiag.bin: src/fddiag.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/fddiag.z80 $@ build/fddiag.lst
build/emmdiag.bin: src/emmdiag.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/emmdiag.z80 $@ build/emmdiag.lst
build/tpdiag.bin: src/tpdiag.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/tpdiag.z80 $@ build/tpdiag.lst
build/tpdiag2.bin: src/tpdiag2.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/tpdiag2.z80 $@ build/tpdiag2.lst
build/ep56test.bin: src/ep56test.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/ep56test.z80 $@ build/ep56test.lst
build/argtest.bin: src/argtest.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/argtest.z80 $@ build/argtest.lst
build/rstub.bin: src/rstub.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/rstub.z80 $@ build/rstub.lst
build/rhdemo.bin: src/rhdemo.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/rhdemo.z80 $@ build/rhdemo.lst
build/rhio.bin: src/rhio.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/rhio.z80 $@ build/rhio.lst
build/rhfmt.bin: src/rhfmt.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/rhfmt.z80 $@ build/rhfmt.lst
build/ldfin.bin: src/ldfin.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src src/ldfin.z80 $@
build/tsload.bin: src/tsload.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/tsload.z80 $@ build/tsload.lst
build/scmcore-res.bin: src/scmcore.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/scmcore.z80 $@ build/scmcore.lst
build/scmcore2.bin: src/scmcore2.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/scmcore2.z80 $@ build/scmcore2.lst
build/tscm.bin: src/tscm.z80 $(INCS)
	mkdir -p build
	$(PASMO) -I src -I build src/tscm.z80 $@ build/tscm.lst
build/tscmsh.bin: src/tscm.z80 $(INCS)
	mkdir -p build
	$(PASMO) --equ SHVARIANT=1 -I src -I build src/tscm.z80 $@ build/tscmsh.lst
build/yahbi-front.bin: src/front_yahbi.z80 $(INCS)
	mkdir -p build
	$(PASMO) src/front_yahbi.z80 $@

build/init.bin: FORCE
	@echo "make: $@ (stub+body composite) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/initboot.bin: FORCE
	@echo "make: $@ (--equ INIT_BODY_SIZE depends on body size) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/pathrun.bin: FORCE
	@echo "make: $@ (stub+body composite) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/pathrunboot.bin: FORCE
	@echo "make: $@ (generated source (size placeholder)) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/resctl.bin: FORCE
	@echo "make: $@ (KernelConfig-dependent assembly) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/scmcold.bin: FORCE
	@echo "make: $@ (generated source under build/) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/scmcore.bin: FORCE
	@echo "make: $@ (resident+cold-module composite) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/shell-front.bin: FORCE
	@echo "make: $@ (KernelConfig-dependent assembly) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/soswrap.bin: FORCE
	@echo "make: $@ (generated source under build/) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/tapeos-4800.bin: FORCE
	@echo "make: $@ (KernelConfig-dependent assembly) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/tapeos-shell.bin: FORCE
	@echo "make: $@ (KernelConfig-dependent assembly) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/tshell.bin: FORCE
	@echo "make: $@ (stub+body composite) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/use.bin: FORCE
	@echo "make: $@ (stub+body composite) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/useboot.bin: FORCE
	@echo "make: $@ (generated source (size placeholder)) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/yahbi.bin: FORCE
	@echo "make: $@ (generated source under build/) cannot be built alone; run 'make' for the full build" >&2; exit 1
build/yahbi_sa.bin: FORCE
	@echo "make: $@ (generated source under build/) cannot be built alone; run 'make' for the full build" >&2; exit 1
# --- END generated individual targets ---
