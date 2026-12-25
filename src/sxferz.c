/* sxferz.c - SXFER ZMODEM TU
 * (see src/sxfer.c header). */
#include "sxfer.h"

/* ================= ZMODEM ================= */
static int z_escape_needed(int c)
{
    c &= 255;
    return c == ZDLE || c == 0x10 || c == 0x11 ||
        c == 0x13 || c == 0x90 || c == 0x91 ||
        c == 0x93 || c == 0x7f || c == 0xff;
}

static void z_put_esc(int c)
{
    c &= 255;
    if (z_escape_needed(c)) {
        ser_put(ZDLE);
        ser_put(c ^ 0x40);
    } else
        ser_put(c);
}

static char hexd[] = "0123456789abcdef";

static void z_send_hexhdr(int type, long pos)
{
    char h[9];
    int crc;
    int i;
    h[0] = type;
    h[1] = pos & 255;
    h[2] = (pos >> 8) & 255;
    h[3] = (pos >> 16) & 255;
    h[4] = (pos >> 24) & 255;
    crc = crc16(h, 5, 0);
    h[5] = crc >> 8;
    h[6] = crc & 255;
    ser_put(ZPAD);
    ser_put(ZPAD);
    ser_put(ZDLE);
    ser_put(ZHEX);
    for (i = 0; i < 7; i++) {
        ser_put(hexd[(h[i] >> 4) & 15]);
        ser_put(hexd[h[i] & 15]);
    }
    ser_put(13);
    ser_put(10);
    if (type != 8)              /* not ZFIN */
        ser_put(0x11);          /* XON */
}

/* read one escaped byte; -1 timeout, -3 = ZDLE
 * frame end marker in z_end */
static int z_end;
static int z_hdr_crc32;
static int z_get_esc(void)
{
    int c;
    c = ser_get(600);
    if (c < 0)
        return -1;
    if (c != ZDLE)
        return c;
    c = ser_get(10);
    if (c < 0)
        return -1;
    if (c >= ZCRCE && c <= ZCRCW) {
        z_end = c;
        return -3;
    }
    if (c == 0x6c)
        return 0x7f;            /* ZRUB0 */
    if (c == 0x6d)
        return 0xff;            /* ZRUB1 */
    return (c ^ 0x40) & 255;
}

static int hexval(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* receive a header: returns type, pos in *pos,
 * -1 timeout/bad.  Skips garbage/XON. */
static int z_recv_hdr(long *pos)
{
    int c;
    int i;
    int tries;
    char h[9];
    for (tries = 0; tries < 200; tries++) {
        c = ser_get(600);
        if (c < 0)
            return -1;
        if (c != ZPAD)
            continue;
        c = ser_get(10);
        if (c == ZPAD)
            c = ser_get(10);
        if (c != ZDLE)
            continue;
        c = ser_get(10);
        if (c == ZHEX) {
            z_hdr_crc32 = 0;
            for (i = 0; i < 7; i++) {
                int hi;
                int lo;
                hi = hexval(ser_get(10));
                lo = hexval(ser_get(10));
                if (hi < 0 || lo < 0)
                    return -1;
                h[i] = (hi << 4) | lo;
            }
            /* eat CR LF [XON] loosely */
            c = ser_get(2);
            if (c == 13)
                c = ser_get(2);
            if (c == 10)
                ser_get(1);
            if (crc16(h, 5, 0) !=
                (((h[5] & 255) << 8) | (h[6] & 255)))
                return -1;
            *pos = (h[1] & 255) |
                ((long)(h[2] & 255) << 8) |
                ((long)(h[3] & 255) << 16) |
                ((long)(h[4] & 255) << 24);
            return h[0] & 255;
        }
        if (c == ZBIN || c == ZBIN32) {
            int n;
            int crc32f;
            long crc;
            long want;
            crc32f = (c == ZBIN32);
            z_hdr_crc32 = crc32f;
            n = crc32f ? 9 : 7;
            for (i = 0; i < n; i++) {
                int b;
                z_end = 0;
                b = z_get_esc();
                if (b < 0)
                    return -1;
                h[i] = b;
            }
            if (crc32f) {
                crc = 0xffffffffL;
                for (i = 0; i < 5; i++)
                    crc = crc32_upd(crc, h[i]);
                crc = ~crc & 0xffffffffL;
                want = (h[5] & 255) |
                    ((long)(h[6] & 255) << 8) |
                    ((long)(h[7] & 255) << 16) |
                    ((long)(h[8] & 255) << 24);
                if (crc != want)
                    return -1;
            } else if (crc16(h, 5, 0) !=
                       (((h[5] & 255) << 8) |
                        (h[6] & 255)))
                return -1;
            *pos = (h[1] & 255) |
                ((long)(h[2] & 255) << 8) |
                ((long)(h[3] & 255) << 16) |
                ((long)(h[4] & 255) << 24);
            return h[0] & 255;
        }
        if (c == CAN)
            return -2;
    }
    return -1;
}

/* receive a data subpacket into buf: returns
 * length, end marker in z_end, -1 on CRC error */
static int z_recv_sub(int crc32f)
{
    int n;
    int i;
    long crc;
    long want;
    n = 0;
    z_end = 0;
    for (;;) {
        int c;
        c = z_get_esc();
        if (c == -3)
            break;
        if (c < 0)
            return -1;
        if (n < 1024)
            buf[n++] = c;
        else
            return -1;
    }
    if (crc32f) {
        crc = 0xffffffffL;
        for (i = 0; i < n; i++)
            crc = crc32_upd(crc, buf[i]);
        crc = crc32_upd(crc, z_end);
        crc = ~crc & 0xffffffffL;
        want = 0;
        for (i = 0; i < 4; i++) {
            int b;
            b = z_get_esc();
            if (b < 0)
                return -1;
            want |= (long)(b & 255) << (8 * i);
        }
        if (crc != want)
            return -1;
    } else {
        int c16;
        int hi;
        int lo;
        c16 = crc16(buf, n, 0);
        c16 = crc16((char *)&z_end, 1, c16);
        hi = z_get_esc();
        lo = z_get_esc();
        if (hi < 0 || lo < 0)
            return -1;
        if (c16 != ((hi << 8) | lo))
            return -1;
    }
    return n;
}

static void z_send_sub(int n, int endmark)
{
    int i;
    int crc;
    for (i = 0; i < n; i++)
        z_put_esc(buf[i]);
    ser_put(ZDLE);
    ser_put(endmark);
    crc = crc16(buf, n, 0);
    crc = crc16((char *)&endmark, 1, crc);
    z_put_esc(crc >> 8);
    z_put_esc(crc & 255);
}

int zmodem_recv(void)
{
    int files;
    files = 0;
    for (;;) {
        long pos;
        int type;
        int retry;
        /* ZRINIT: CANFDX|CANOVIO|CANFC32 */
        z_send_hexhdr(1, 0x23L << 24);
        type = -1;
        for (retry = 0; retry < 10; retry++) {
            type = z_recv_hdr(&pos);
            if (type >= 0)
                break;
            z_send_hexhdr(1, 0x23L << 24);
        }
        if (type == 8) {        /* ZFIN */
            z_send_hexhdr(8, 0);
            ser_get(10);
            ser_get(10);
            return files > 0 ? 0 : 1;
        }
        if (type != 4)          /* ZFILE */
            return 1;
        {
            int n;
            long size;
            char lname[20];
            int f;
            long got;
            n = z_recv_sub(z_hdr_crc32);
            if (n < 0)
                return 1;
            local_name(lname, buf);
            size = -1;
            {
                int i;
                i = strlen(buf) + 1;
                if (i < n && buf[i] >= '0' &&
                    buf[i] <= '9') {
                    size = 0;
                    while (buf[i] >= '0' &&
                           buf[i] <= '9')
                        size = size * 10 +
                            (buf[i++] - '0');
                }
            }
            f = xf_open(lname, 'w');
            if (!f) {
                z_send_hexhdr(5, 0);    /* ZSKIP */
                continue;
            }
            prog("SXFER: RECV ");
            prog(lname);
            prog("\r\n");
            got = 0;
            z_send_hexhdr(9, 0);        /* ZRPOS 0 */
            for (;;) {
                type = z_recv_hdr(&pos);
                if (type == 10) {       /* ZDATA */
                    /* subpacket CRC width follows
                     * the ZDATA header format
                     * (ZBIN32 = CRC32) */
                    int crc32f;
                    crc32f = z_hdr_crc32;
                    for (;;) {
                        int m;
                        int i;
                        m = z_recv_sub(crc32f);
                        if (m < 0) {
                            z_send_hexhdr(9, got);
                            break;
                        }
                        for (i = 0; i < m; i++)
                            xf_putc(buf[i] & 255);
                        got += m;
                        if (z_end == ZCRCW) {
                            z_send_hexhdr(3, got);
                            break;
                        }
                        if (z_end == ZCRCQ)
                            z_send_hexhdr(3, got);
                        if (z_end == ZCRCE)
                            break;
                    }
                    continue;
                }
                if (type == 11)         /* ZEOF */
                    break;
                if (type < 0) {
                    z_send_hexhdr(9, got);
                    continue;
                }
                xf_close();
                return 1;
            }
            if (xf_close() != 0)
                return 1;
            files++;
            (void)size;
        }
    }
}

static int zmodem_send_one(char *name, long *peerflags)
{
    int f;
    long size;
    long pos;
    int type;
    int retry;
    int i;
    size = xf_size(name);
    f = xf_open(name, 'r');
    if (!f)
        return 1;
    /* ZFILE header + info subpacket */
    z_send_hexhdr(4, 0);
    for (i = 0; i < 128; i++)
        buf[i] = 0;
    local_name(namebuf, name);
    strcpy(buf, namebuf);
    i = strlen(buf) + 1;
    {
        long v;
        char num[16];
        int n;
        v = size < 0 ? 0 : size;
        n = 0;
        if (v == 0)
            num[n++] = '0';
        while (v > 0) {
            num[n++] = '0' + (int)(v % 10);
            v /= 10;
        }
        while (n > 0)
            buf[i++] = num[--n];
    }
    z_send_sub(i, ZCRCW);
    pos = 0;
    type = z_recv_hdr(&pos);
    if (type == 5) {            /* ZSKIP */
        xf_close();
        return 0;
    }
    if (type != 9 && type != 3) {
        xf_close();
        return 1;
    }
    if (pos > 0)
        xf_skip(name, pos);
    for (;;) {
        int n;
        n = 0;
        while (n < 1024) {
            i = xf_getc();
            if (i < 0)
                break;
            buf[n++] = i;
        }
        if (n == 0)
            break;
        retry = 0;
        for (;;) {
            long p2;
            z_send_hexhdr(10, pos);
            z_send_sub(n, ZCRCW);
            type = z_recv_hdr(&p2);
            if (type == 3 && p2 >= pos + n)
                break;
            if (type == 9) {
                /* resume from p2 */
                xf_skip(name, p2);
                pos = p2;
                goto next_chunk;
            }
            if (++retry > 10) {
                xf_close();
                return 1;
            }
        }
        pos += n;
    next_chunk:
        ;
    }
    xf_close();
    for (retry = 0; retry < 10; retry++) {
        long p2;
        z_send_hexhdr(11, size < 0 ? pos : size);
        type = z_recv_hdr(&p2);
        if (type == 1) {        /* ZRINIT */
            *peerflags = p2;
            return 0;
        }
    }
    return 1;
}

int zmodem_send(int argc, char **argv, int base)
{
    long pos;
    long flags;
    int type;
    int retry;
    int i;
    flags = 0;
    type = -1;
    for (retry = 0; retry < 10; retry++) {
        z_send_hexhdr(0, 0);    /* ZRQINIT */
        type = z_recv_hdr(&pos);
        if (type == 1)
            break;
    }
    if (type != 1)
        return 1;
    flags = pos;
    for (i = base; i < argc; i++)
        if (zmodem_send_one(argv[i], &flags) != 0)
            return 1;
    for (retry = 0; retry < 10; retry++) {
        z_send_hexhdr(8, 0);    /* ZFIN */
        type = z_recv_hdr(&pos);
        if (type == 8) {
            ser_put('O');
            ser_put('O');
            return 0;
        }
    }
    return 1;
}

