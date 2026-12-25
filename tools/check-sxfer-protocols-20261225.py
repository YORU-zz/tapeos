#!/usr/bin/env python3
"""check-sxfer-protocols: host peer checks for SXFER.

Compiles src/sxfer.c with -DSXFER_HOST_TEST (serial
face = stdin/stdout) and speaks XMODEM / YMODEM /
ZMODEM / Kermit from this python peer, both
directions.  Exit 0 = all PASS.
"""
import os
import select
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOH, STX, EOT, ACK, NAK, CAN = 1, 2, 4, 6, 21, 24
ZPAD, ZDLE = 42, 24


def crc16(data, crc=0):
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else crc << 1
            crc &= 0xFFFF
    return crc


class Peer:
    def __init__(self, argv, cwd):
        self.p = subprocess.Popen(
            argv, cwd=cwd, stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE)

    def get(self, n=1, timeout=10):
        out = b""
        while len(out) < n:
            r, _, _ = select.select([self.p.stdout], [], [], timeout)
            if not r:
                raise TimeoutError(f"wanted {n} got {out!r}")
            chunk = os.read(self.p.stdout.fileno(), n - len(out))
            if not chunk:
                raise EOFError(out)
            out += chunk
        return out

    def get1(self):
        return self.get(1)[0]

    def put(self, data):
        self.p.stdin.write(data)
        self.p.stdin.flush()

    def finish(self):
        rc = self.p.wait(timeout=10)
        err = self.p.stderr.read().decode(errors="replace")
        assert rc == 0, f"exit {rc}: {err}"


def xm_packet(blk, data, use_crc=True, pad=0x1A):
    ln = 1024 if len(data) > 128 else 128
    data = data + bytes([pad]) * (ln - len(data))
    head = bytes([STX if ln == 1024 else SOH, blk & 255,
                  255 - (blk & 255)])
    if use_crc:
        c = crc16(data)
        return head + data + bytes([c >> 8, c & 255])
    return head + data + bytes([sum(data) & 255])


def xm_read_packet(peer, use_crc=True):
    c = peer.get1()
    if c == EOT:
        return None, None
    assert c in (SOH, STX), c
    ln = 128 if c == SOH else 1024
    blk = peer.get1()
    assert peer.get1() == 255 - blk
    data = peer.get(ln)
    if use_crc:
        hi, lo = peer.get(2)
        assert crc16(data) == (hi << 8) | lo
    else:
        assert peer.get1() == sum(data) & 255
    return blk, data


def test_xmodem(exe, tmp):
    payload = bytes(range(256)) * 3 + b"tail"
    # peer sends (CRC, 1K first block) -> sxfer recv
    peer = Peer([exe, "recv", "xmodem", "OUT.BIN"], tmp)
    assert peer.get1() == ord('C')
    peer.put(xm_packet(1, payload[:1024]))
    assert peer.get1() == ACK
    peer.put(xm_packet(2, payload[1024:]))
    assert peer.get1() == ACK
    peer.put(bytes([EOT]))
    assert peer.get1() == ACK
    peer.finish()
    got = open(os.path.join(tmp, "OUT.BIN"), "rb").read()
    assert got[:len(payload)] == payload
    assert set(got[len(payload):]) <= {0x1A}
    # peer sends checksum-only: sxfer falls back to NAK
    peer = Peer([exe, "recv", "xmodem", "OUT2.BIN"], tmp)
    for _ in range(5):
        assert peer.get1() == ord('C')
    assert peer.get1() == NAK
    peer.put(xm_packet(1, b"hello", use_crc=False))
    assert peer.get1() == ACK
    peer.put(bytes([EOT]))
    assert peer.get1() == ACK
    peer.finish()
    # sxfer sends -> peer receives (CRC + 1K)
    open(os.path.join(tmp, "IN.BIN"), "wb").write(payload)
    peer = Peer([exe, "send", "xmodem", "-k", "IN.BIN"], tmp)
    peer.put(b"C")
    got = b""
    while True:
        blk, data = xm_read_packet(peer)
        if blk is None:
            peer.put(bytes([ACK]))
            break
        got += data
        peer.put(bytes([ACK]))
    peer.finish()
    assert got[:len(payload)] == payload
    print("xmodem PASS")


def ym_send_file(peer, name, data):
    assert peer.get1() == ord('C')
    hdr = name.encode() + b"\0" + str(len(data)).encode() + b"\0"
    peer.put(xm_packet(0, hdr, pad=0))
    assert peer.get1() == ACK
    assert peer.get1() == ord('C')
    blk = 1
    for i in range(0, len(data), 1024):
        peer.put(xm_packet(blk, data[i:i + 1024]))
        assert peer.get1() == ACK
        blk += 1
    peer.put(bytes([EOT]))
    assert peer.get1() == NAK
    peer.put(bytes([EOT]))
    assert peer.get1() == ACK


def test_ymodem(exe, tmp):
    a = b"A" * 300
    b = bytes(range(200))
    peer = Peer([exe, "recv", "ymodem"], tmp)
    ym_send_file(peer, "A.TXT", a)
    ym_send_file(peer, "B.BIN", b)
    assert peer.get1() == ord('C')
    peer.put(xm_packet(0, b"", pad=0))
    assert peer.get1() == ACK
    peer.finish()
    assert open(os.path.join(tmp, "A.TXT"), "rb").read() == a
    assert open(os.path.join(tmp, "B.BIN"), "rb").read() == b
    # sxfer sends two files
    peer = Peer([exe, "send", "ymodem", "A.TXT", "B.BIN"], tmp)
    for name, want in (("A.TXT", a), ("B.BIN", b)):
        peer.put(b"C")
        blk, hdr = xm_read_packet(peer)
        assert blk == 0 and hdr.split(b"\0")[0] == name.encode()
        assert int(hdr.split(b"\0")[1]) == len(want)
        peer.put(bytes([ACK]) + b"C")
        got = b""
        while True:
            blk, data = xm_read_packet(peer)
            if blk is None:
                peer.put(bytes([NAK]))
                assert peer.get1() == EOT
                peer.put(bytes([ACK]))
                break
            got += data
            peer.put(bytes([ACK]))
        assert got[:len(want)] == want
    peer.put(b"C")
    blk, hdr = xm_read_packet(peer)
    assert blk == 0 and hdr[0] == 0
    peer.put(bytes([ACK]))
    peer.finish()
    print("ymodem PASS")


def z_hexhdr(peer):
    # skip to ZPAD ZPAD ZDLE B
    while True:
        if peer.get1() != ZPAD:
            continue
        c = peer.get1()
        if c == ZPAD:
            c = peer.get1()
        assert c == ZDLE
        assert peer.get1() == ord('B')
        break
    raw = peer.get(14)
    h = bytes(int(raw[i:i + 2], 16) for i in range(0, 14, 2))
    assert crc16(h[:5]) == (h[5] << 8) | h[6]
    # eat CR LF XON if present (peek with short timeout)
    for _ in range(3):
        r, _, _ = select.select([peer.p.stdout], [], [], 0.2)
        if not r:
            break
        c = peer.get1()
        if c not in (13, 10, 0x11):
            raise AssertionError(f"hdr tail {c}")
    pos = int.from_bytes(h[1:5], "little")
    return h[0], pos


def z_put_hexhdr(peer, typ, pos=0):
    h = bytes([typ]) + pos.to_bytes(4, "little")
    c = crc16(h)
    h += bytes([c >> 8, c & 255])
    peer.put(b"**\x18B" + h.hex().encode() + b"\r\n\x11")


def z_esc(data):
    out = b""
    for b in data:
        if b in (ZDLE, 0x10, 0x11, 0x13, 0x90, 0x91, 0x93, 0x7F, 0xFF):
            out += bytes([ZDLE, b ^ 0x40])
        else:
            out += bytes([b])
    return out


def z_put_sub(peer, data, end=107, crc32f=False):
    import binascii
    if crc32f:
        crc = binascii.crc32(data + bytes([end])) & 0xFFFFFFFF
        tail = crc.to_bytes(4, "little")
    else:
        c = crc16(data + bytes([end]))
        tail = bytes([c >> 8, c & 255])
    peer.put(z_esc(data) + bytes([ZDLE, end]) + z_esc(tail))


def z_get_sub(peer):
    data = b""
    while True:
        c = peer.get1()
        if c == ZDLE:
            c = peer.get1()
            if c in (104, 105, 106, 107):
                end = c
                break
            data += bytes([c ^ 0x40])
        else:
            data += bytes([c])
    tail = b""
    while len(tail) < 2:
        c = peer.get1()
        if c == ZDLE:
            tail += bytes([peer.get1() ^ 0x40])
        else:
            tail += bytes([c])
    assert crc16(data + bytes([end])) == (tail[0] << 8) | tail[1]
    return data, end


def z_put_binhdr(peer, typ, pos=0, crc32f=False):
    import binascii
    h = bytes([typ]) + pos.to_bytes(4, "little")
    if crc32f:
        crc = binascii.crc32(h) & 0xFFFFFFFF
        peer.put(b"*\x18C" + z_esc(h + crc.to_bytes(4, "little")))
    else:
        c = crc16(h)
        peer.put(b"*\x18A" + z_esc(h + bytes([c >> 8, c & 255])))


def test_zmodem(exe, tmp):
    payload = bytes(range(256)) * 5
    # peer sends with ZBIN32 headers + CRC32 subpackets
    peer = Peer([exe, "recv", "zmodem"], tmp)
    typ, pos = z_hexhdr(peer)
    assert typ == 1  # ZRINIT
    z_put_binhdr(peer, 4, 0, crc32f=True)  # ZFILE
    info = b"Z.BIN\0" + str(len(payload)).encode() + b"\0"
    z_put_sub(peer, info, crc32f=True)
    typ, pos = z_hexhdr(peer)
    assert typ == 9 and pos == 0  # ZRPOS
    z_put_binhdr(peer, 10, 0, crc32f=True)  # ZDATA
    z_put_sub(peer, payload[:1024], end=105, crc32f=True)  # ZCRCG
    z_put_sub(peer, payload[1024:], end=107, crc32f=True)  # ZCRCW
    typ, pos = z_hexhdr(peer)
    assert typ == 3 and pos == len(payload)  # ZACK
    z_put_binhdr(peer, 11, len(payload), crc32f=True)  # ZEOF
    typ, pos = z_hexhdr(peer)
    assert typ == 1  # ZRINIT again
    z_put_hexhdr(peer, 8)  # ZFIN
    typ, pos = z_hexhdr(peer)
    assert typ == 8
    peer.put(b"OO")
    peer.finish()
    assert open(os.path.join(tmp, "Z.BIN"), "rb").read() == payload
    # sxfer sends
    peer = Peer([exe, "send", "zmodem", "Z.BIN"], tmp)
    typ, pos = z_hexhdr(peer)
    assert typ == 0  # ZRQINIT
    z_put_hexhdr(peer, 1, 0x23 << 24)  # ZRINIT
    typ, pos = z_hexhdr(peer)
    assert typ == 4  # ZFILE
    info, end = z_get_sub(peer)
    assert info.split(b"\0")[0] == b"Z.BIN"
    z_put_hexhdr(peer, 9, 0)  # ZRPOS 0
    got = b""
    while True:
        typ, pos = z_hexhdr(peer)
        if typ == 11:  # ZEOF
            break
        assert typ == 10  # ZDATA
        data, end = z_get_sub(peer)
        got += data
        z_put_hexhdr(peer, 3, len(got))  # ZACK
    assert got == payload
    z_put_hexhdr(peer, 1, 0x23 << 24)
    typ, pos = z_hexhdr(peer)
    assert typ == 8  # ZFIN
    z_put_hexhdr(peer, 8)
    assert peer.get(2) == b"OO"
    peer.finish()
    print("zmodem PASS")


def k_check(data):
    s = sum(data)
    return ((s + ((s >> 6) & 3)) & 63) + 32


def k_put(peer, seq, typ, data=b""):
    body = bytes([len(data) + 3 + 32, seq + 32]) + typ + data
    peer.put(bytes([SOH]) + body + bytes([k_check(body), 13]))


def k_get(peer):
    assert peer.get1() == SOH
    ln = peer.get1() - 32
    raw = peer.get(ln)
    assert peer.get1() == 13
    body = bytes([ln + 32]) + raw[:-1]
    assert k_check(body) == raw[-1]
    return raw[0] - 32, chr(raw[1]), raw[2:-1]


def k_encode(data):
    out = b""
    for b in data:
        if b < 32 or b == 127:
            out += bytes([35, b ^ 64])
        elif b == 35:
            out += b"##"
        else:
            out += bytes([b])
    return out


def k_decode(data):
    out = b""
    i = 0
    while i < len(data):
        if data[i] == 35:
            i += 1
            c = data[i]
            out += bytes([c if c == 35 else c ^ 64])
        else:
            out += bytes([data[i]])
        i += 1
    return out


def test_kermit(exe, tmp):
    payload = bytes(range(256)) * 2
    peer = Peer([exe, "recv", "kermit"], tmp)
    seq = 0
    k_put(peer, seq, b"S", bytes([94 + 32, 5 + 32, 32, 0, 13 + 32,
                                  35, 78, 49]))
    s, t, d = k_get(peer)
    assert t == 'Y'
    seq += 1
    k_put(peer, seq, b"F", b"K.BIN")
    assert k_get(peer)[1] == 'Y'
    seq += 1
    enc = k_encode(payload)
    for i in range(0, len(enc), 88):
        k_put(peer, seq & 63, b"D", enc[i:i + 88])
        assert k_get(peer)[1] == 'Y'
        seq += 1
    k_put(peer, seq & 63, b"Z")
    assert k_get(peer)[1] == 'Y'
    seq += 1
    k_put(peer, seq & 63, b"B")
    assert k_get(peer)[1] == 'Y'
    peer.finish()
    assert open(os.path.join(tmp, "K.BIN"), "rb").read() == payload
    # sxfer sends
    peer = Peer([exe, "send", "kermit", "K.BIN"], tmp)
    got = b""
    while True:
        seq, t, d = k_get(peer)
        if t == 'S':
            k_put(peer, seq, b"Y", d)
        elif t == 'F':
            assert d == b"K.BIN"
            k_put(peer, seq, b"Y")
        elif t == 'D':
            got += k_decode(d)
            k_put(peer, seq, b"Y")
        elif t == 'Z':
            k_put(peer, seq, b"Y")
        elif t == 'B':
            k_put(peer, seq, b"Y")
            break
        else:
            raise AssertionError(t)
    peer.finish()
    assert got == payload
    print("kermit PASS")


def main():
    tmp = tempfile.mkdtemp(prefix="sxfer-check-")
    exe = os.path.join(tmp, "sxfer-host")
    subprocess.run(
        ["cc", "-DSXFER_HOST_TEST", "-o", exe, os.path.join(ROOT, "src", "sxfer.c"),
         os.path.join(ROOT, "src", "sxferx.c"),
         os.path.join(ROOT, "src", "sxferz.c"),
         os.path.join(ROOT, "src", "sxferk.c")],
        check=True)
    # host build must not pull the TapeOS stdio.h
    test_xmodem(exe, tmp)
    test_ymodem(exe, tmp)
    test_zmodem(exe, tmp)
    test_kermit(exe, tmp)
    print("ALL PASS")


if __name__ == "__main__":
    main()
