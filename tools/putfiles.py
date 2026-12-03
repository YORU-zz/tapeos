#!/usr/bin/env python3
"""Insert several files into a blank full-format TapeOS
(TOSD) D88 image at once.

tapeos/tools/putfile.py writes a fresh directory holding
exactly one entry and refuses a non-blank directory, which
is the safe behaviour for its one-file use; development
disks need several files at once, so this sibling writes
them in one pass with the same on-disk layout: directory
sector = record 32 ("TOSD", descriptor gen. 2, next-free
at +6, 16-byte entries from +16: name 10 space-padded /
start record LE16 / size LE16 / load address LE16), file
data contiguous from record 48.

With --fs1 the disk is written in FS1 form instead
(spec 3.7): the directory spans records 32..39 (up to
127 entries), +5 = 8 directory blocks, +6 is pinned to
the medium end (1280) so legacy tools see a full disk,
+12 = 40 (free-index record), +14 bit 0 set, and the
index sector at record 40 holds "TOSF" with the single
free extent that remains after the inserted files.

usage: putfiles.py <image.d88> [--fs1] <file> <NAME> <loadaddr>
                    [<file> <NAME> <loadaddr> ...]

With --append the image must already carry a TOSD directory
(e.g. a two-stage shell disk holding TOSBODY): the files are
added to it - at the next-free pointer on a legacy disk, by
first-fit over the free index on an FS1 disk - instead of
requiring a blank directory. Duplicate names are refused.
"""
import struct
import sys

D88_HEADER_SIZE = 0x2B0
DIRREC = 32
DATAREC0 = 48
TOTALREC = 1280
IDXREC = 40
FS1_NBLK = 8


def record_map(img):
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


def _slots(nblk):
    """(block, offset) of every directory slot, in order."""
    out = []
    for blk in range(nblk):
        base = 16 if blk == 0 else 0
        for i in range(15 if blk == 0 else 16):
            out.append((blk, base + 16 * i))
    return out


def append_files(img, offs, img_path, specs):
    if DIRREC not in offs:
        raise SystemExit("directory record not materialised")
    hdr = bytes(img[offs[DIRREC]:offs[DIRREC] + 256])
    if hdr[0:4] != b"TOSD":
        raise SystemExit("existing directory is not TOSD; refusing")
    gen = hdr[4]
    nblk = hdr[5] if hdr[5] else 1
    total = struct.unpack_from("<H", hdr, 10)[0] if gen >= 2 else TOTALREC
    idxrec = struct.unpack_from("<H", hdr, 12)[0] if gen >= 2 else IDXREC
    is_fs1 = gen >= 2 and (hdr[14] & 1) != 0
    dsecs = {}
    names = set()
    free_slots = []
    for blk, eoff in _slots(nblk):
        if blk not in dsecs:
            o = offs[DIRREC + blk]
            dsecs[blk] = bytearray(img[o:o + 256])
        e = dsecs[blk][eoff:eoff + 16]
        if e[0] == 0:
            free_slots.append((blk, eoff))
        else:
            names.add(bytes(e[0:10]).decode("ascii", "replace").rstrip())
    extents = None
    if is_fs1:
        io = offs[idxrec]
        isec = bytearray(img[io:io + 256])
        if isec[0:4] != b"TOSF":
            raise SystemExit("FS1 disk without a TOSF index; refusing")
        extents = []
        for i in range(isec[4]):
            extents.append(list(struct.unpack_from("<HH", isec, 8 + 4 * i)))
    nextfree = struct.unpack_from("<H", hdr, 6)[0]
    for path, name, load in specs:
        assert 1 <= len(name) <= 10, f"name {name!r} must be 1..10 chars"
        if name in names:
            raise SystemExit(f"{name} already exists; refusing")
        if not free_slots:
            raise SystemExit("directory is full; refusing")
        data = open(path, "rb").read()
        nrec = (len(data) + 255) // 256
        if is_fs1:
            start = None
            for ext in extents:
                if ext[1] >= nrec:
                    start = ext[0]
                    ext[0] += nrec
                    ext[1] -= nrec
                    if ext[1] == 0:
                        extents.remove(ext)
                    break
            if start is None:
                raise SystemExit(f"no FS1 extent fits {name}; refusing")
        else:
            start = nextfree
            if start + nrec > total:
                raise SystemExit(f"disk full at {name}; refusing")
            nextfree += nrec
        for i in range(nrec):
            if start + i not in offs:
                raise SystemExit(f"record {start + i} not materialised")
            chunk = data[i * 256:(i + 1) * 256].ljust(256, b"\0")
            o = offs[start + i]
            img[o:o + 256] = chunk
        blk, eoff = free_slots.pop(0)
        esec = dsecs[blk]
        esec[eoff:eoff + 10] = name.encode().ljust(10, b" ")
        struct.pack_into("<H", esec, eoff + 10, start)
        struct.pack_into("<H", esec, eoff + 12, len(data))
        struct.pack_into("<H", esec, eoff + 14, load)
        names.add(name)
        print(f"{img_path}: file '{name}' ({len(data)} bytes, load "
              f"0x{load:04x}) at records {start}..{start + nrec - 1} (append)")
    if not is_fs1:
        struct.pack_into("<H", dsecs[0], 6, nextfree)
    for blk, sec in dsecs.items():
        o = offs[DIRREC + blk]
        img[o:o + 256] = sec
    if is_fs1:
        io = offs[idxrec]
        isec = bytearray(256)
        isec[0:4] = b"TOSF"
        isec[4] = len(extents)
        for i, (st, ln) in enumerate(extents):
            struct.pack_into("<HH", isec, 8 + 4 * i, st, ln)
        img[io:io + 256] = isec
    with open(img_path, "wb") as f:
        f.write(img)


def main():
    img_path = sys.argv[1]
    args = sys.argv[2:]
    fs1 = False
    append = False
    while args and args[0] in ("--fs1", "--append"):
        if args[0] == "--fs1":
            fs1 = True
        else:
            append = True
        args = args[1:]
    specs = []
    assert len(args) % 3 == 0, "arguments must be file/NAME/load triples"
    for i in range(0, len(args), 3):
        specs.append((args[i], args[i + 1].upper(), int(args[i + 2], 0)))
    if fs1:
        assert len(specs) <= 127, "FS1 directory holds at most 127 files"
    else:
        assert len(specs) <= 15, "legacy directory holds at most 15 files"
    img = bytearray(open(img_path, "rb").read())
    offs = record_map(img)
    if append:
        return append_files(img, offs, img_path, specs)
    if DIRREC not in offs:
        raise SystemExit("directory record not materialised "
                         "(use a 'full' mkd88 image)")
    diroff = offs[DIRREC]
    if any(img[diroff:diroff + 256]):
        raise SystemExit("directory sector is not blank; refusing")
    if fs1:
        for rec in range(DIRREC + 1, IDXREC + 1):
            if rec not in offs:
                raise SystemExit(f"record {rec} not materialised "
                                 "(use a 'full' mkd88 image)")
            o = offs[rec]
            if any(img[o:o + 256]):
                raise SystemExit(f"record {rec} is not blank; refusing")

    # directory blocks (1 in legacy form, FS1_NBLK in FS1 form)
    nblk = FS1_NBLK if fs1 else 1
    dsecs = [bytearray(256) for _ in range(nblk)]
    dsec = dsecs[0]
    dsec[0:4] = b"TOSD"
    dsec[4] = 2                                   # descriptor gen.
    # device descriptor (spec 3.6): conventional FD values
    struct.pack_into("<H", dsec, 8, DATAREC0)          # data start
    struct.pack_into("<H", dsec, 10, TOTALREC)         # total records
    if fs1:
        dsec[5] = FS1_NBLK                             # dir blocks
        struct.pack_into("<H", dsec, 12, IDXREC)       # index record
        dsec[14] = 1                                   # FS1 flag
    rec = DATAREC0
    for idx, (path, name, load) in enumerate(specs):
        assert 1 <= len(name) <= 10, f"name {name!r} must be 1..10 chars"
        data = open(path, "rb").read()
        nrec = (len(data) + 255) // 256
        for i in range(nrec):
            if rec + i not in offs:
                raise SystemExit(f"record {rec + i} not materialised")
            chunk = data[i * 256:(i + 1) * 256].ljust(256, b"\0")
            o = offs[rec + i]
            img[o:o + 256] = chunk
        if idx < 15:
            blk, eoff = 0, 16 + 16 * idx
        else:
            blk, slot = divmod(idx - 15, 16)
            blk += 1
            eoff = 16 * slot
        esec = dsecs[blk]
        esec[eoff:eoff + 10] = name.encode().ljust(10, b" ")
        struct.pack_into("<H", esec, eoff + 10, rec)
        struct.pack_into("<H", esec, eoff + 12, len(data))
        struct.pack_into("<H", esec, eoff + 14, load)
        print(f"{img_path}: file '{name}' ({len(data)} bytes, load "
              f"0x{load:04x}) at records {rec}..{rec + nrec - 1}")
        rec += nrec
    if fs1:
        struct.pack_into("<H", dsec, 6, TOTALREC)  # pinned: "full"
        for blk in range(nblk):
            o = offs[DIRREC + blk]
            img[o:o + 256] = dsecs[blk]
        # free index: the single extent past the last file
        isec = bytearray(256)
        isec[0:4] = b"TOSF"
        if rec < TOTALREC:
            isec[4] = 1
            struct.pack_into("<H", isec, 8, rec)
            struct.pack_into("<H", isec, 10, TOTALREC - rec)
        o = offs[IDXREC]
        img[o:o + 256] = isec
    else:
        struct.pack_into("<H", dsec, 6, rec)          # next free
        img[diroff:diroff + 256] = dsec
    with open(img_path, "wb") as f:
        f.write(img)
    print(f"next free record = {rec}" + (" (FS1)" if fs1 else ""))


if __name__ == "__main__":
    main()
