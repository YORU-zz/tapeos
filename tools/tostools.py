#!/usr/bin/env python3
"""tostools - inspect and edit TapeOS (TOSD) D88 disk images.

A general-purpose host-side tool in the spirit of mtools: unlike
the build-only putfile.py / putfiles.py, tostools works on an
existing image in place - list its directory, extract files,
add files, and delete files.

Both on-disk forms are supported:

  * legacy form: one directory block at record 32 (up to 15
    entries), files appended at the next-free pointer.
    Deleting clears the entry; the space is not reclaimed
    (run REBUILD on the guest, or use an FS1 disk).
  * FS1 form (spec 3.7, the current default): 8 directory
    blocks at records 32..39 (up to 127 entries) plus a
    free-extent index ("TOSF") at record 40.  Allocation is
    first-fit over the free extents; deleting returns the
    extent to the index (adjacent extents are merged).

Directory entries are 16 bytes: name (10, space padded) /
start record LE16 / size LE16 / load address LE16.  A record
is 256 bytes; record = ((track * 2 + side) << 4) | (sector-1).
File data normally starts at record 48; records 0..31 hold
the boot/system area and are never touched by this tool.

usage:
  tostools.py dir    <image.d88>
  tostools.py info   <image.d88>
  tostools.py get    <image.d88> <NAME> [outfile|-]
  tostools.py put    <image.d88> <file> [NAME] [--load 0x4000]
                     [--replace]
  tostools.py del    <image.d88> <NAME>
  tostools.py create <image.d88> [--legacy] [--force]

NAME is 1..10 characters, stored upper-case.  For put, NAME
defaults to the file's base name upper-cased; --load sets the
recorded load address (default 0x4000).  create makes a blank
full-format data disk (FS1 unless --legacy); it is not
bootable - use MKTOSD on the guest for a bootable disk.
"""
import os
import struct
import sys

DIRREC = 32
DATAREC0 = 48
TOTALREC = 1280
IDXREC = 40
FS1_NBLK = 8
SECTOR = 256


def die(msg):
    raise SystemExit("tostools: " + msg)


def record_map(img):
    """record number -> absolute offset of its 256 data bytes."""
    offsets = {}
    if len(img) < 0x2B0:
        die("file too small to be a D88 image")
    for unit in range(164):
        base = struct.unpack_from("<I", img, 0x20 + 4 * unit)[0]
        if base == 0:
            continue
        pos = base
        for _ in range(16):
            if pos + 16 > len(img):
                die("truncated D88 track data")
            c, h, r, _n = struct.unpack_from("<BBBB", img, pos)
            dsize = struct.unpack_from("<H", img, pos + 14)[0]
            if dsize == SECTOR:
                offsets[(c * 2 + h) * 16 + (r - 1)] = pos + 16
            pos += 16 + dsize
    return offsets


def slots(nblk):
    """(block, offset) of every directory slot, in order."""
    out = []
    for blk in range(nblk):
        base = 16 if blk == 0 else 0
        for i in range(15 if blk == 0 else 16):
            out.append((blk, base + 16 * i))
    return out


def check_name(name):
    name = name.upper()
    if not 1 <= len(name) <= 10:
        die("name %r must be 1..10 chars" % name)
    if any(not (33 <= ord(ch) <= 126) for ch in name):
        die("name %r contains unusable characters" % name)
    return name


class Disk:
    def __init__(self, path):
        self.path = path
        self.img = bytearray(open(path, "rb").read())
        self.offs = record_map(self.img)
        if DIRREC not in self.offs:
            die("directory record not materialised in image")
        hdr = self.sector(DIRREC)
        if hdr[0:4] != b"TOSD":
            die("not a TOSD disk (no TOSD directory at record 32)")
        self.gen = hdr[4]
        self.nblk = hdr[5] if hdr[5] else 1
        self.nextfree = struct.unpack_from("<H", hdr, 6)[0]
        self.datastart = (struct.unpack_from("<H", hdr, 8)[0]
                          if self.gen >= 2 else DATAREC0)
        self.total = (struct.unpack_from("<H", hdr, 10)[0]
                      if self.gen >= 2 else TOTALREC)
        self.idxrec = (struct.unpack_from("<H", hdr, 12)[0]
                       if self.gen >= 2 else IDXREC)
        self.fs1 = self.gen >= 2 and (hdr[14] & 1) != 0
        self.dsecs = {}
        for blk in range(self.nblk):
            if DIRREC + blk not in self.offs:
                die("directory block %d not materialised" % blk)
            self.dsecs[blk] = bytearray(self.sector(DIRREC + blk))
        self.extents = None
        if self.fs1:
            if self.idxrec not in self.offs:
                die("FS1 index record not materialised")
            isec = self.sector(self.idxrec)
            if isec[0:4] != b"TOSF":
                die("FS1 disk without a TOSF index; refusing")
            self.extents = [list(struct.unpack_from(
                "<HH", isec, 8 + 4 * i)) for i in range(isec[4])]

    def sector(self, rec):
        o = self.offs[rec]
        return bytes(self.img[o:o + SECTOR])

    def entries(self):
        """[(name, start, size, load, blk, eoff)] for live entries."""
        out = []
        for blk, eoff in slots(self.nblk):
            e = self.dsecs[blk][eoff:eoff + 16]
            if e[0] == 0:
                continue
            name = bytes(e[0:10]).decode("ascii", "replace").rstrip()
            start, size, load = struct.unpack_from("<HHH", e, 10)
            out.append((name, start, size, load, blk, eoff))
        return out

    def find(self, name):
        for ent in self.entries():
            if ent[0] == name:
                return ent
        return None

    def read_file(self, ent):
        _name, start, size, _load, _blk, _eoff = ent
        data = bytearray()
        for i in range((size + SECTOR - 1) // SECTOR):
            if start + i not in self.offs:
                die("record %d not materialised" % (start + i))
            data += self.sector(start + i)
        return bytes(data[:size])

    def free_records(self):
        if self.fs1:
            return sum(ln for _st, ln in self.extents)
        return max(0, self.total - self.nextfree)

    def save(self):
        for blk, sec in self.dsecs.items():
            o = self.offs[DIRREC + blk]
            self.img[o:o + SECTOR] = sec
        if self.fs1:
            io = self.offs[self.idxrec]
            isec = bytearray(SECTOR)
            isec[0:4] = b"TOSF"
            isec[4] = len(self.extents)
            for i, (st, ln) in enumerate(self.extents):
                struct.pack_into("<HH", isec, 8 + 4 * i, st, ln)
            self.img[io:io + SECTOR] = isec
        tmp = self.path + ".tmp"
        with open(tmp, "wb") as f:
            f.write(self.img)
        os.replace(tmp, self.path)

    # -- mutations -------------------------------------------------
    def alloc(self, nrec):
        if self.fs1:
            for ext in self.extents:
                if ext[1] >= nrec:
                    start = ext[0]
                    ext[0] += nrec
                    ext[1] -= nrec
                    if ext[1] == 0:
                        self.extents.remove(ext)
                    return start
            die("no free extent fits %d records" % nrec)
        start = self.nextfree
        if start + nrec > self.total:
            die("disk full")
        self.nextfree += nrec
        struct.pack_into("<H", self.dsecs[0], 6, self.nextfree)
        return start

    def release(self, start, nrec):
        if not self.fs1 or nrec == 0:
            return
        exts = sorted(self.extents + [[start, nrec]])
        merged = []
        for st, ln in exts:
            if merged and merged[-1][0] + merged[-1][1] == st:
                merged[-1][1] += ln
            else:
                merged.append([st, ln])
        if len(merged) > 62:
            die("free index overflow; run REBUILD on the guest")
        self.extents = merged

    def delete(self, ent):
        _name, start, size, _load, blk, eoff = ent
        self.dsecs[blk][eoff:eoff + 16] = bytes(16)
        self.release(start, (size + SECTOR - 1) // SECTOR)

    def put(self, data, name, load, replace=False):
        ent = self.find(name)
        if ent is not None:
            if not replace:
                die("%s already exists (use --replace)" % name)
            if not self.fs1:
                # legacy: reuse the old extent if it fits
                nrec = max(1, (len(data) + SECTOR - 1) // SECTOR)
                old = (ent[2] + SECTOR - 1) // SECTOR
                if nrec > old:
                    die("legacy disk: %s would grow past its old "
                        "extent; delete it and append instead" % name)
                self._write(ent[1], data)
                struct.pack_into("<H", self.dsecs[ent[4]],
                                 ent[5] + 12, len(data))
                struct.pack_into("<H", self.dsecs[ent[4]],
                                 ent[5] + 14, load)
                return ent[1]
            self.delete(ent)
        free = [(blk, eoff) for blk, eoff in slots(self.nblk)
                if self.dsecs[blk][eoff] == 0]
        if not free:
            die("directory is full")
        if len(data) > 0xFFFF:
            die("file too large (size field is LE16)")
        nrec = max(1, (len(data) + SECTOR - 1) // SECTOR)
        start = self.alloc(nrec)
        self._write(start, data)
        blk, eoff = free[0]
        esec = self.dsecs[blk]
        esec[eoff:eoff + 16] = bytes(16)
        esec[eoff:eoff + 10] = name.encode().ljust(10, b" ")
        struct.pack_into("<HHH", esec, eoff + 10, start,
                         len(data), load)
        return start

    def _write(self, start, data):
        nrec = max(1, (len(data) + SECTOR - 1) // SECTOR)
        for i in range(nrec):
            if start + i not in self.offs:
                die("record %d not materialised in image "
                    "(not a full-format image?)" % (start + i))
            chunk = data[i * SECTOR:(i + 1) * SECTOR]
            o = self.offs[start + i]
            self.img[o:o + SECTOR] = chunk.ljust(SECTOR, b"\0")


def cmd_dir(path):
    d = Disk(path)
    ents = d.entries()
    for name, start, size, load, _b, _e in ents:
        print("%-10s %6d bytes  load 0x%04x  record %d"
              % (name, size, load, start))
    print("%d file(s), %s form, %d free record(s) (%d bytes)"
          % (len(ents), "FS1" if d.fs1 else "legacy",
             d.free_records(), d.free_records() * SECTOR))


def cmd_info(path):
    d = Disk(path)
    print("%s: TOSD gen %d, %s form" %
          (path, d.gen, "FS1" if d.fs1 else "legacy"))
    print("  directory blocks: %d (records %d..%d), entries %d/%d"
          % (d.nblk, DIRREC, DIRREC + d.nblk - 1,
             len(d.entries()), len(slots(d.nblk))))
    print("  data start record %d, total records %d"
          % (d.datastart, d.total))
    if d.fs1:
        print("  free index record %d, extents: %s"
              % (d.idxrec,
                 ", ".join("%d+%d" % tuple(e) for e in d.extents)
                 or "(none)"))
    else:
        print("  next free record %d" % d.nextfree)
    print("  free: %d records (%d bytes)"
          % (d.free_records(), d.free_records() * SECTOR))


def cmd_get(path, name, outfile):
    d = Disk(path)
    name = check_name(name)
    ent = d.find(name)
    if ent is None:
        die("%s not found" % name)
    data = d.read_file(ent)
    if outfile == "-":
        sys.stdout.buffer.write(data)
    else:
        out = outfile or name
        with open(out, "wb") as f:
            f.write(data)
        print("%s: %d bytes (load 0x%04x) -> %s"
              % (name, len(data), ent[3], out))


def cmd_put(path, file_path, name, load, replace):
    data = open(file_path, "rb").read()
    if name is None:
        name = os.path.basename(file_path)
    name = check_name(name)
    d = Disk(path)
    start = d.put(data, name, load, replace)
    d.save()
    print("%s: file '%s' (%d bytes, load 0x%04x) at record %d"
          % (path, name, len(data), load, start))


def cmd_del(path, name):
    name = check_name(name)
    d = Disk(path)
    ent = d.find(name)
    if ent is None:
        die("%s not found" % name)
    d.delete(ent)
    d.save()
    note = "" if d.fs1 else \
        " (legacy form: space not reclaimed; REBUILD on guest)"
    print("%s: deleted '%s'%s" % (path, name, note))


def sector_block(c, h, r, data):
    hdr = struct.pack("<BBBBHBBBBxxxBH", c, h, r, 1, 16, 1, 0, 0,
                      0, 0, len(data))
    return hdr + data


def cmd_create(path, legacy, force):
    if os.path.exists(path) and not force:
        die("%s exists (use --force)" % path)
    # full-format image: 80 track/side units, all zero except
    # the directory (and FS1 index) sectors
    nblk = 1 if legacy else FS1_NBLK
    dsec = bytearray(SECTOR)
    dsec[0:4] = b"TOSD"
    dsec[4] = 2
    if legacy:
        struct.pack_into("<H", dsec, 6, DATAREC0)
    else:
        dsec[5] = FS1_NBLK
        struct.pack_into("<H", dsec, 6, TOTALREC)
        struct.pack_into("<H", dsec, 12, IDXREC)
        dsec[14] = 1
    struct.pack_into("<H", dsec, 8, DATAREC0)
    struct.pack_into("<H", dsec, 10, TOTALREC)
    isec = bytearray(SECTOR)
    if not legacy:
        isec[0:4] = b"TOSF"
        isec[4] = 1
        struct.pack_into("<HH", isec, 8, DATAREC0,
                         TOTALREC - DATAREC0)
    units = []
    for unit in range(80):
        c, h = unit // 2, unit % 2
        blocks = bytearray()
        for r in range(1, 17):
            rec = unit * 16 + (r - 1)
            if rec == DIRREC:
                data = bytes(dsec)
            elif rec == IDXREC and not legacy:
                data = bytes(isec)
            else:
                data = bytes(SECTOR)
            blocks += sector_block(c, h, r, data)
        units.append(bytes(blocks))
    header = bytearray(0x2B0)
    header[0:16] = b"TOSTOOLS DATA".ljust(16, b"\0")
    header[0x1A] = 0x00          # write protect off
    header[0x1B] = 0x00          # disk type: 2D
    total_size = 0x2B0 + sum(len(u) for u in units)
    struct.pack_into("<I", header, 0x1C, total_size)
    pos = 0x2B0
    for unit, blocks in enumerate(units):
        struct.pack_into("<I", header, 0x20 + 4 * unit, pos)
        pos += len(blocks)
    with open(path, "wb") as f:
        f.write(header)
        for blocks in units:
            f.write(blocks)
    print("%s: created blank %s data disk (%d bytes, not bootable)"
          % (path, "legacy" if legacy else "FS1", total_size))


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    cmd, path = argv[1], argv[2]
    args = argv[3:]
    if cmd == "dir":
        cmd_dir(path)
    elif cmd == "info":
        cmd_info(path)
    elif cmd == "get":
        if not args:
            die("get needs a NAME")
        cmd_get(path, args[0], args[1] if len(args) > 1 else None)
    elif cmd == "put":
        if not args:
            die("put needs a file")
        file_path, rest = args[0], args[1:]
        name, load, replace = None, 0x4000, False
        i = 0
        while i < len(rest):
            if rest[i] == "--load":
                load = int(rest[i + 1], 0)
                i += 2
            elif rest[i] == "--replace":
                replace = True
                i += 1
            else:
                name = rest[i]
                i += 1
        cmd_put(path, file_path, name, load, replace)
    elif cmd == "del":
        if not args:
            die("del needs a NAME")
        cmd_del(path, args[0])
    elif cmd == "create":
        cmd_create(path, "--legacy" in args, "--force" in args)
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
