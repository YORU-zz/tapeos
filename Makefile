# TapeOS host build -- incremental wrapper around build.sh
#
# POSIX make compatible (no GNU/BSD extensions): works with
# GNU make, BSD make and the make in Termux on G64 alike.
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
#
# Environment passes through to build.sh unchanged:
#   PASMO=/path/to/pasmo make
#   GCC=/path/to/cc make
#   KCFG=config/tape4800.kcfg make
# A KCFG build always reruns build.sh (the stamp tracks the
# default configuration only); changing PASMO/GCC likewise
# needs `make clean` first to take effect.

STAMP = build/.make-stamp

all: build-stamp

# FORCE makes the recipe run on every invocation; the recipe
# itself compares mtimes and only reruns build.sh when an
# input is newer than the stamp.  Directory prerequisites
# alone would miss edits to existing files, and listing
# every source file would need non-POSIX make extensions,
# so the scan is done with find(1) in the recipe.
build-stamp: FORCE
	@if [ -n "$$KCFG" ]; then \
		echo "make: KCFG=$$KCFG -- running ./build.sh"; \
		./build.sh && rm -f $(STAMP); \
	elif [ ! -f $(STAMP) ]; then \
		echo "make: no stamp -- running ./build.sh"; \
		./build.sh && touch $(STAMP); \
	elif [ build.sh -nt $(STAMP) ] || [ Makefile -nt $(STAMP) ] || [ -n "`find src tools config dict docs/programs -name __pycache__ -prune -o -newer $(STAMP) -print 2>/dev/null | head -n 1`" ]; then \
		echo "make: inputs changed -- running ./build.sh"; \
		./build.sh && touch $(STAMP); \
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

FORCE:

# .PHONY is not POSIX; the FORCE prerequisite above is the
# portable equivalent for all/build-stamp, and images/check/
# clean have no files of those names in the tree (images/ is
# a directory, so it must be declared phony where supported
# to run its recipe -- GNU and BSD make both accept this).
.PHONY: all build-stamp images check clean FORCE
