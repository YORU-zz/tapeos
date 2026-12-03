#!/usr/bin/env python3
"""Insert a file into a TapeOS (TOSD) D88 disk image, with a
load address. Generalised sibling of putfont.py (M6: used to
place the EDAS program file on the development disk).

The image must be a full-format one (all 80 track/side units
materialised, as produced by `mkd88.py ... full`) whose file
area is still blank. The tool writes a fresh TOSD directory
sector (record 32) holding exactly one entry, and the file
data at records 48.. (contiguous), setting the directory's
next-free-record past the file. Refuses to run if the
directory sector is not blank, so it cannot clobber a disk
that already carries files.

Disk layout (see README / src/tapeos.z80): record =
((track * 2 + side) << 4) | (sector - 1), 256 bytes each;
record 32 = directory ("TOSD", descriptor gen. 2, entries of 16 bytes
from +16: name 10 space-padded / start record LE16 / size
LE16 / load address LE16); file data starts at record 48.

usage: putfile.py <image.d88> <file.bin> <NAME> <loadaddr>
       (NAME: 1..10 chars, stored upper-case, space padded;
        loadaddr: e.g. 0x4000)
"""
import struct
import sys

D88_HEADER_SIZE = 0x2B0
DIRREC = 32
DATAREC0 = 48


def record_map(img):
    """record number -> absolute offset of its 256 data bytes."""
    offsets = {}
    for unit in range(164):
        base = struct.unpack_from("<I", img, 0x20 + 4 * unit)[0]
        if base == 0:
            continue
        pos = base
        for _ in range(16):
            c, h, r, _n = struct.unpack_from("<BBBB", img, pos)
            dsize = struct.unpack_from("<H", img, pos + 14)[0]
            offsets[(c * 2 + h) * 16 + (r - 1)] = pos + 16
            pos += 16 + dsize
    return offsets


def main():
    img_path, file_path, name = sys.argv[1], sys.argv[2], sys.argv[3]
    load_addr = int(sys.argv[4], 0)
    fs1 = len(sys.argv) > 5 and sys.argv[5] == "--fs1"
    name = name.upper()
    assert 1 <= len(name) <= 10, "name must be 1..10 chars"
    img = bytearray(open(img_path, "rb").read())
    data = open(file_path, "rb").read()
    offs = record_map(img)

    nrec = (len(data) + 255) // 256
    need = [DIRREC] + [DATAREC0 + i for i in range(nrec)]
    for rec in need:
        if rec not in offs:
            raise SystemExit(f"record {rec} not materialised in image "
                             "(use a 'full' mkd88 image)")

    diroff = offs[DIRREC]
    if any(img[diroff:diroff + 256]):
        raise SystemExit("directory sector is not blank; refusing "
                         "to overwrite an existing TOSD directory")
    if fs1:
        for rec in range(DIRREC + 1, 41):
            if rec not in offs or any(img[offs[rec]:offs[rec] + 256]):
                raise SystemExit(f"record {rec} not blank/materialised; "
                                 "refusing an FS1 write")

    # file data
    for i in range(nrec):
        chunk = data[i * 256:(i + 1) * 256].ljust(256, b"\0")
        o = offs[DATAREC0 + i]
        img[o:o + 256] = chunk

    # directory sector
    dsec = bytearray(256)
    dsec[0:4] = b"TOSD"
    dsec[4] = 2                                   # descriptor gen.
    if fs1:
        # FS1 form (spec 3.7): 8 directory blocks, +6 pinned
        # to the medium end, index record at +12, flag at +14
        dsec[5] = 8
        struct.pack_into("<H", dsec, 6, 1280)
        struct.pack_into("<H", dsec, 12, 40)
        dsec[14] = 1
    else:
        struct.pack_into("<H", dsec, 6, DATAREC0 + nrec)   # next free
    # device descriptor (spec 3.6): conventional FD values
    struct.pack_into("<H", dsec, 8, DATAREC0)          # data start
    struct.pack_into("<H", dsec, 10, 1280)             # total records
    entry = name.encode().ljust(10, b" ")
    dsec[16:26] = entry
    struct.pack_into("<H", dsec, 26, DATAREC0)         # start record
    struct.pack_into("<H", dsec, 28, len(data))        # size
    struct.pack_into("<H", dsec, 30, load_addr)        # load address
    img[diroff:diroff + 256] = dsec
    if fs1:
        isec = bytearray(256)
        isec[0:4] = b"TOSF"
        if DATAREC0 + nrec < 1280:
            isec[4] = 1
            struct.pack_into("<H", isec, 8, DATAREC0 + nrec)
            struct.pack_into("<H", isec, 10, 1280 - DATAREC0 - nrec)
        img[offs[40]:offs[40] + 256] = isec

    with open(img_path, "wb") as f:
        f.write(img)
    print(f"{img_path}: file '{name}' ({len(data)} bytes, load "
          f"0x{load_addr:04x}) at records {DATAREC0}.."
          f"{DATAREC0 + nrec - 1}, next free = {DATAREC0 + nrec}")


if __name__ == "__main__":
    main()
