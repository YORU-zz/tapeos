#!/usr/bin/env python3
"""Build a KJDICT binary kana-kanji dictionary for TapeOS (KSCED stage 0).

Format specification: docs/kjdict-format.md.  The container is shared
with the future resident IME (roadmap 139): a generic
reading -> candidate-list table meant to live in an EMM pool
allocation (KJDICT) and be probed by binary search over a fixed-size
index, never loaded into main RAM whole.

Inputs (auto-detected):
  * SKK dictionary text (EUC-JP or UTF-8): lines "reading /cand1/cand2/"
    under the ";; okuri-ari entries." / ";; okuri-nasi entries."
    section markers.  Annotations (";...") are stripped and Lisp-form
    candidates ("(concat ...)") are dropped.
  * Plain TSV (UTF-8): "reading<TAB>cand1/cand2" per line, with
    "# okuri-ari" / "# okuri-nasi" section lines.  This is the form
    of the bundled seed dictionary (dict/kjdict-seed.txt).

Dictionary data licensing: this tool is MIT like the rest of TapeOS,
but dictionary *data* keeps its own license.  The intended full-size
source is SKK-JISYO.S from skk-dev/dict (GPL-2.0-or-later); a KJDICT
built from it must be distributed with the GPL text and source
attribution (see docs/kjdict-format.md).  The bundled seed dictionary
is original to this project (MIT).

usage:
  mkkjdict.py <input> <output.kjd> [--source-id N] [--license-id N]
  mkkjdict.py --verify <file.kjd> [--probe READING ...]
"""
import struct
import sys

MAGIC = b"KJDC"
VERSION = 1
HEADER = 64
PAGE = 4096
BLOCK = 16  # entries per index block

# JIS X 0201 halfwidth katakana, codes 0xA1..0xDF in order.
HW = ("｡｢｣､･ｦｧｨｩｪｫｬｭｮｯｰ"
      "ｱｲｳｴｵｶｷｸｹｺｻｼｽｾｿﾀﾁﾂﾃﾄﾅﾆﾇﾈﾉﾊﾋﾌﾍﾎﾏﾐﾑﾒﾓﾔﾕﾖﾗﾘﾙﾚﾛﾜﾝﾞﾟ")
FW = ("。「」、・ヲァィゥェォャュョッー"
      "アイウエオカキクケコサシスセソタチツテトナニヌネノハヒフヘホマミムメモヤユヨラリルレロワン゛゜")
assert len(HW) == len(FW) == 63

# Voiced / semi-voiced kana decompose to base + 0xDE / 0xDF.
VOICED = dict(zip("ガギグゲゴザジズゼゾダヂヅデドバビブベボヴ",
                  "カキクケコサシスセソタチツテトハヒフヘホウ"))
SEMI = dict(zip("パピプペポ", "ハヒフヘホ"))
FW2HW = {f: 0xA1 + i for i, f in enumerate(FW)}


def encode_reading(reading):
    """Hiragana/katakana reading -> JIS X 0201 halfwidth bytes.

    A trailing ASCII letter (SKK okuri-ari marker, e.g. the 'k' in
    かk) is kept as-is.  Returns None for characters outside the
    kana set (such entries are dropped by the builder).
    """
    out = bytearray()
    for ch in reading:
        if "ぁ" <= ch <= "ん":            # hiragana -> katakana
            ch = chr(ord(ch) + 0x60)
        if ch in VOICED:
            out.append(FW2HW[VOICED[ch]])
            out.append(0xDE)
        elif ch in SEMI:
            out.append(FW2HW[SEMI[ch]])
            out.append(0xDF)
        elif ch in FW2HW:
            out.append(FW2HW[ch])
        elif ch == "ヰ":
            out.append(FW2HW["イ"])
        elif ch == "ヱ":
            out.append(FW2HW["エ"])
        elif "a" <= ch <= "z" or ch in "-":
            out.append(ord(ch))
        else:
            return None
    return bytes(out)


def encode_candidate(cand):
    """Candidate -> Shift_JIS bytes, or None if not JIS X 0208."""
    try:
        return cand.encode("shift_jis")
    except UnicodeEncodeError:
        return None


def parse_skk(text):
    """Yield (section, reading, [candidates]); section 0=ari 1=nasi."""
    section = 1
    for line in text.splitlines():
        if line.startswith(";; okuri-ari"):
            section = 0
            continue
        if line.startswith(";; okuri-nasi"):
            section = 1
            continue
        if not line or line.startswith(";"):
            continue
        reading, sep, rest = line.partition(" ")
        if not sep or not rest.startswith("/"):
            continue
        cands = []
        for cand in rest.strip("/").split("/"):
            cand = cand.split(";")[0]          # strip annotation
            if cand and not cand.startswith("("):
                cands.append(cand)
        if cands:
            yield section, reading, cands


def parse_tsv(text):
    section = 1
    for line in text.splitlines():
        if line.startswith("# okuri-ari"):
            section = 0
            continue
        if line.startswith("# okuri-nasi"):
            section = 1
            continue
        if not line or line.startswith("#"):
            continue
        reading, sep, rest = line.partition("\t")
        if not sep:
            continue
        cands = [c for c in rest.split("/") if c]
        if cands:
            yield section, reading, cands


def build(entries, source_id=0, license_id=0):
    """entries: list of (section, reading_str, [cand_str]).

    Returns (blob, stats dict).  Duplicate readings merge candidate
    lists in first-seen order.
    """
    merged = {}
    dropped_reading = dropped_cand = 0
    for section, reading, cands in entries:
        key = encode_reading(reading)
        if key is None or not key or len(key) > 31:
            dropped_reading += 1
            continue
        slot = merged.setdefault((section, key), [])
        for cand in cands:
            enc = encode_candidate(cand)
            if enc is None or not enc or len(enc) > 63:
                dropped_cand += 1
                continue
            if enc not in slot:
                slot.append(enc)
    sections = []
    for section in (0, 1):
        items = sorted((k, v) for (s, k), v in merged.items()
                       if s == section and v)
        sections.append(items)

    # Layout: header | block index[ari] | block index[nasi] | blobs.
    # One index entry per BLOCK entries: 3-byte LE offset of the
    # block's first entry blob + 1-byte entry count in the block.
    # Entry blob: reading length (1B), reading bytes, candidate
    # count (1B), then per candidate: length (1B) + Shift_JIS bytes.
    # Search: binary search over blocks (comparing each block's
    # first reading), then a linear scan of at most BLOCK entries,
    # which are contiguous in EMM.
    counts = [len(s) for s in sections]
    blocks = [(c + BLOCK - 1) // BLOCK for c in counts]
    index_off = [HEADER, HEADER + 4 * blocks[0]]
    blob_off = HEADER + 4 * sum(blocks)
    index = bytearray()
    blobs = bytearray()
    for items in sections:
        for start in range(0, len(items), BLOCK):
            chunk = items[start:start + BLOCK]
            off = blob_off + len(blobs)
            index += struct.pack("<I", off)[:3] + bytes([len(chunk)])
            for key, cands in chunk:
                blobs.append(len(key))
                blobs += key
                blobs.append(min(len(cands), 255))
                for enc in cands[:255]:
                    blobs.append(len(enc))
                    blobs += enc
    total = blob_off + len(blobs)
    header = bytearray(HEADER)
    header[0:4] = MAGIC
    header[4] = VERSION
    header[5] = source_id
    header[6] = license_id
    struct.pack_into("<II", header, 8, counts[0], counts[1])
    struct.pack_into("<II", header, 16, index_off[0], index_off[1])
    struct.pack_into("<I", header, 24, total)
    struct.pack_into("<I", header, 28, blob_off)
    struct.pack_into("<II", header, 32, blocks[0], blocks[1])
    header[40] = BLOCK
    blob = bytes(header) + bytes(index) + bytes(blobs)
    assert len(blob) == total
    stats = {
        "ari": counts[0], "nasi": counts[1],
        "entries": sum(counts),
        "candidates": sum(len(v) for s in sections for _, v in s),
        "bytes": total, "pages": (total + PAGE - 1) // PAGE,
        "index_bytes": 4 * sum(blocks), "blob_bytes": len(blobs),
        "dropped_reading": dropped_reading,
        "dropped_candidate": dropped_cand,
    }
    return blob, stats


class Dict:
    """Reader with EMM-style probe accounting (4KB page touches)."""

    def __init__(self, blob):
        assert blob[:4] == MAGIC and blob[4] == VERSION
        self.blob = blob
        self.counts = struct.unpack_from("<II", blob, 8)
        self.index_off = struct.unpack_from("<II", blob, 16)
        self.total, self.blob_off = struct.unpack_from("<II", blob, 24)
        self.blocks = struct.unpack_from("<II", blob, 32)
        assert blob[40] == BLOCK
        assert self.total == len(blob)

    def _block(self, section, b):
        at = self.index_off[section] + 4 * b
        off = struct.unpack_from("<I", self.blob[at:at + 3] + b"\0")[0]
        return off, self.blob[at + 3]

    def _entry_at(self, off):
        rlen = self.blob[off]
        key = self.blob[off + 1:off + 1 + rlen]
        at = off + 1 + rlen
        n = self.blob[at]
        at += 1
        cands = []
        for _ in range(n):
            ln = self.blob[at]
            cands.append(self.blob[at + 1:at + 1 + ln])
            at += 1 + ln
        return key, cands, at

    def lookup(self, section, key):
        """Block binary search + in-block scan.

        Returns (candidates|None, probes, pages): probes counts
        block comparisons plus scanned entries, pages counts the
        distinct 4KB EMM pages touched.
        """
        pages = set()
        probes = 0
        lo, hi = 0, self.blocks[section] - 1
        target = None
        while lo <= hi:
            mid = (lo + hi) // 2
            probes += 1
            pages.add((self.index_off[section] + 4 * mid) // PAGE)
            off, _ = self._block(section, mid)
            pages.add(off // PAGE)
            first, _, _ = self._entry_at(off)
            if first <= key:
                target = mid
                lo = mid + 1
            else:
                hi = mid - 1
        if target is None:
            return None, probes, len(pages)
        off, count = self._block(section, target)
        for _ in range(count):
            probes += 1
            pages.add(off // PAGE)
            found, cands, nxt = self._entry_at(off)
            pages.add((nxt - 1) // PAGE)
            if found == key:
                return cands, probes, len(pages)
            if found > key:
                break
            off = nxt
        return None, probes, len(pages)

    def verify_all(self):
        """Every entry must be findable and sorted; returns stats."""
        worst_probes = worst_pages = 0
        for section in (0, 1):
            prev = None
            seen = 0
            for b in range(self.blocks[section]):
                off, count = self._block(section, b)
                for _ in range(count):
                    key, _, off = self._entry_at(off)
                    assert prev is None or prev < key, "not sorted"
                    prev = key
                    seen += 1
                    cands, probes, pages = self.lookup(section, key)
                    assert cands, "entry not findable"
                    worst_probes = max(worst_probes, probes)
                    worst_pages = max(worst_pages, pages)
            assert seen == self.counts[section]
        return {"worst_probes": worst_probes, "worst_pages": worst_pages}


def main(argv):
    if argv[1:2] == ["--verify"]:
        blob = open(argv[2], "rb").read()
        d = Dict(blob)
        print("entries ari=%d nasi=%d bytes=%d pages=%d"
              % (d.counts[0], d.counts[1], d.total,
                 (d.total + PAGE - 1) // PAGE))
        print("verify:", d.verify_all())
        probes = argv[3:]
        if probes and probes[0] == "--probe":
            for reading in probes[1:]:
                for section in (0, 1):
                    key = encode_reading(reading)
                    cands, p, pg = d.lookup(section, key)
                    if cands:
                        print(reading, "ari" if section == 0 else "nasi",
                              [c.decode("shift_jis") for c in cands],
                              "probes=%d pages=%d" % (p, pg))
        return 0
    src, dst = argv[1], argv[2]
    source_id = license_id = 0
    rest = argv[3:]
    while rest:
        if rest[0] == "--source-id":
            source_id = int(rest[1]); rest = rest[2:]
        elif rest[0] == "--license-id":
            license_id = int(rest[1]); rest = rest[2:]
        else:
            raise SystemExit("unknown option " + rest[0])
    raw = open(src, "rb").read()
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError:
        text = raw.decode("euc_jp")
    parser = parse_skk if ";; okuri-" in text else parse_tsv
    blob, stats = build(list(parser(text)), source_id, license_id)
    open(dst, "wb").write(blob)
    print(stats)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
