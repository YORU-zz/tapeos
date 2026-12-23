TapeOS HD image (HD0:)
======================

This is an FS2 volume on a SASI hard-disk image for
emulator users (interface-spec section 2.17). Attach
it to the xmil core and boot TapeOS from a floppy or
tape image as usual:

  XMIL_HDD_IMAGE=tapeos-hd.img <emulator>

The HDD does not boot by itself yet. No driver
install step is needed: the SASI driver body is
embedded in the file-layer commands and modules.
After the shell prompt appears, the whole file
layer works on HD0::

  DIR HD0:/
  DIR HD0:/BIN
  COPY FD0: HD0: FOO.TXT
  COPY HD0: RD0: BIN/DIR
  DEL HD0:/FOO.TXT
  REN HD0:/OLD.TXT HD0:/NEW.TXT
  FSUTIL mkdir HD0:/WORK

Programs on HD0: do not run through PATH yet
(the PATHRUN seat cannot hold the driver body);
copy a program to FD/RD first, then run it. A
program body is loaded into memory to run; the
disk itself is not memory-mapped.

Limits (2026-12-23):
- The FS2 volume is at most 65535 blocks (just
  under 16MB). This image is 4MB; a bigger image
  formatted with tools/hddimg format uses its
  first 65535 blocks for files. The rest stays
  reachable as a raw sector stream (/DEV/HD0).
- There is no per-drive current directory for HD0:
  yet: relative paths on HD0: resolve from the
  root, and CD HD0:/... is a defined failure.
  Use absolute HD0:/... paths.
- FSUTIL 3 FORMAT FS2 reformats the volume on the
  machine; tools/hddimg + tools/fs1v1 --raw do the
  same on the host.

Verify the file layer on the machine with HDFTST
(/BIN/HDFTST, prints HDFTST PASS) and the driver
with HDDTST. Real hardware is unverified; this
image is for emulators.
