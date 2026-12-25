/* sxferx.c - SXFER XMODEM/YMODEM TU. */
#include "sxfer.h"

static int xm_eot_nak;  /* YMODEM: NAK first EOT */
static int xm_first_to = 600;

/* ================= XMODEM / YMODEM core ================= */
/* receive one packet: returns length 128/1024,
 * 0 = EOT, -1 = timeout/bad, -2 = CAN abort.
 * blk_out gets the block number. */
static int xm_recv_pkt(int use_crc, int *blk_out)
{
    int c;
    int len;
    int blk;
    int i;
    int sum;
    int crc;
    c = ser_get(xm_first_to);
    if (c == EOT)
        return 0;
    if (c == CAN) {
        if (ser_get(10) == CAN)
            return -2;
        return -1;
    }
    if (c == SOH)
        len = 128;
    else if (c == STX)
        len = 1024;
    else
        return -1;
    blk = ser_get(10);
    if (blk < 0 || ser_get(10) != (255 - blk))
        return -1;
    for (i = 0; i < len; i++) {
        c = ser_get(10);
        if (c < 0)
            return -1;
        buf[i] = c;
    }
    if (use_crc) {
        int hi;
        hi = ser_get(10);
        c = ser_get(10);
        if (hi < 0 || c < 0)
            return -1;
        crc = crc16(buf, len, 0);
        if (crc != ((hi << 8) | c))
            return -1;
    } else {
        c = ser_get(10);
        if (c < 0)
            return -1;
        sum = 0;
        for (i = 0; i < len; i++)
            sum += buf[i] & 255;
        if ((sum & 255) != c)
            return -1;
    }
    *blk_out = blk;
    return len;
}

static int xm_send_pkt(int blk, int len, int use_crc)
{
    int i;
    int sum;
    int crc;
    ser_put(len == 1024 ? STX : SOH);
    ser_put(blk & 255);
    ser_put(255 - (blk & 255));
    sum = 0;
    for (i = 0; i < len; i++) {
        ser_put(buf[i]);
        sum += buf[i] & 255;
    }
    if (use_crc) {
        crc = crc16(buf, len, 0);
        ser_put(crc >> 8);
        ser_put(crc & 255);
    } else
        ser_put(sum & 255);
    return 0;
}

/* wait ACK (1), NAK (0), timeout/other (-1) */
static int xm_wait_ack(void)
{
    int c;
    c = ser_get(600);
    if (c == ACK)
        return 1;
    if (c == NAK)
        return 0;
    if (c == CAN && ser_get(10) == CAN)
        return -2;
    return -1;
}

static int xm_send_data(int use_crc, int onek,
                        long total)
{
    int blk;
    int n;
    int len;
    int retry;
    int i;
    long sent;
    blk = 1;
    sent = 0;
    for (;;) {
        len = onek ? 1024 : 128;
        n = 0;
        while (n < len) {
            i = xf_getc();
            if (i < 0)
                break;
            buf[n++] = i;
        }
        if (n == 0)
            break;
        if (!onek || n <= 128)
            len = 128;
        for (i = n; i < len; i++)
            buf[i] = 0x1a;
        retry = 0;
        for (;;) {
            int r;
            xm_send_pkt(blk, len, use_crc);
            r = xm_wait_ack();
            if (r == 1)
                break;
            if (r == -2 || ++retry > 10)
                return -1;
        }
        blk++;
        sent += n;
        if (total >= 0 && sent >= total)
            break;
    }
    retry = 0;
    for (;;) {
        int r;
        ser_put(EOT);
        r = xm_wait_ack();
        if (r == 1)
            return 0;
        if (r == 0 && retry == 0) {
            /* YMODEM peer NAKs first EOT: resend */
            retry++;
            continue;
        }
        if (++retry > 10)
            return -1;
    }
}

/* receive data blocks into f until EOT.
 * size < 0: keep padding (plain XMODEM). */
static int xm_recv_data(int use_crc, long size)
{
    int expect;
    int retry;
    long got;
    expect = 1;
    retry = 0;
    got = 0;
    for (;;) {
        int blk;
        int len;
        int i;
        int w;
        len = xm_recv_pkt(use_crc, &blk);
        if (len == 0) {
            if (xm_eot_nak) {
                xm_eot_nak = 0;
                ser_put(NAK);
                continue;
            }
            ser_put(ACK);
            /* linger: if the ACK was lost the
             * sender resends EOT; ACK it again
             * (also lets the ACK drain at
             * 9600 baud before close/exit) */
            if (ser_get(200) == EOT)
                ser_put(ACK);
            return 0;
        }
        if (len == -2)
            return -1;
        if (len < 0) {
            if (++retry > 10)
                return -1;
            ser_flush_in();
            ser_put(NAK);
            continue;
        }
        if (blk == ((expect - 1) & 255)) {
            ser_put(ACK);       /* duplicate */
            continue;
        }
        if (blk != (expect & 255)) {
            if (++retry > 10)
                return -1;
            ser_put(NAK);
            continue;
        }
        retry = 0;
        w = len;
        if (size >= 0 && got + w > size)
            w = (int)(size - got);
        for (i = 0; i < w; i++)
            xf_putc(buf[i] & 255);
        got += len;
        expect++;
        ser_put(ACK);
    }
}

int xmodem_send(char *name, int onek)
{
    int f;
    int c;
    int retry;
    int use_crc;
    f = xf_open(name, 'r');
    if (!f)
        return 1;
    use_crc = -1;
    for (retry = 0; retry < 60 && use_crc < 0; retry++) {
        c = ser_get(600);
        if (c == 'C')
            use_crc = 1;
        else if (c == NAK)
            use_crc = 0;
        else if (c == CAN)
            break;
    }
    if (use_crc < 0) {
        xf_close();
        return 1;
    }
    c = xm_send_data(use_crc, onek, -1);
    xf_close();
    return c == 0 ? 0 : 1;
}

int xmodem_recv(char *name)
{
    int f;
    int use_crc;
    int retry;
    int blk;
    int len;
    f = xf_open(name, 'w');
    if (!f)
        return 1;
    /* probe CRC first, fall back to checksum:
     * the first packet decides; xm_recv_data
     * cannot re-probe, so peek by hand here via
     * a one-packet handshake loop. */
    use_crc = 1;
    xm_first_to = 100;
    len = -1;
    for (retry = 0; retry < 10 && len < 0; retry++) {
        ser_put(retry < 5 ? 'C' : NAK);
        if (retry == 5)
            use_crc = 0;
        len = xm_recv_pkt(use_crc, &blk);
        if (len == 0) {         /* empty file */
            ser_put(ACK);
            xf_close();
            return 0;
        }
        if (len == -2) {
            xf_close();
            return 1;
        }
    }
    xm_first_to = 600;
    if (len < 0) {
        xf_close();
        return 1;
    }
    /* first block in buf: write it, ACK, then
     * continue with the generic loop seeded at
     * block 2 by replaying through a wrapper:
     * simplest is to write + ACK here and call
     * the loop with expect preset via globals
     * is overkill; instead handle inline. */
    {
        int i;
        int expect;
        int r2;
        for (i = 0; i < len; i++)
            xf_putc(buf[i] & 255);
        ser_put(ACK);
        expect = 2;
        r2 = 0;
        for (;;) {
            int b2;
            int l2;
            l2 = xm_recv_pkt(use_crc, &b2);
            if (l2 == 0) {
                ser_put(ACK);
                if (ser_get(200) == EOT)
                    ser_put(ACK);
                break;
            }
            if (l2 == -2) {
                xf_close();
                return 1;
            }
            if (l2 < 0 || (b2 != (expect & 255) &&
                           b2 != ((expect - 1) & 255))) {
                if (++r2 > 10) {
                    xf_close();
                    return 1;
                }
                ser_flush_in();
                ser_put(NAK);
                continue;
            }
            r2 = 0;
            if (b2 == (expect & 255)) {
                for (i = 0; i < l2; i++)
                    xf_putc(buf[i] & 255);
                expect++;
            }
            ser_put(ACK);
        }
    }
    return xf_close() == 0 ? 0 : 1;
}

/* ================= YMODEM ================= */
static int ymodem_send_one(char *name)
{
    int f;
    long size;
    int i;
    int retry;
    int c;
    char num[16];
    size = xf_size(name);
    f = xf_open(name, 'r');
    if (!f)
        return 1;
    /* wait for 'C' */
    c = -1;
    for (retry = 0; retry < 60; retry++) {
        c = ser_get(600);
        if (c == 'C')
            break;
    }
    if (c != 'C') {
        xf_close();
        return 1;
    }
    for (i = 0; i < 128; i++)
        buf[i] = 0;
    local_name(namebuf, name);
    strcpy(buf, namebuf);
    i = strlen(buf) + 1;
    /* decimal size */
    {
        long v;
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
    retry = 0;
    for (;;) {
        int r;
        xm_send_pkt(0, 128, 1);
        r = xm_wait_ack();
        if (r == 1)
            break;
        if (++retry > 10) {
            xf_close();
            return 1;
        }
    }
    /* peer sends 'C' for data phase */
    c = -1;
    for (retry = 0; retry < 60; retry++) {
        c = ser_get(600);
        if (c == 'C')
            break;
    }
    if (c != 'C') {
        xf_close();
        return 1;
    }
    i = xm_send_data(1, 1, size);
    xf_close();
    return i == 0 ? 0 : 1;
}

int ymodem_send(int argc, char **argv, int base)
{
    int i;
    int retry;
    for (i = base; i < argc; i++)
        if (ymodem_send_one(argv[i]) != 0)
            return 1;
    /* final empty block 0 */
    for (i = 0; i < 128; i++)
        buf[i] = 0;
    for (retry = 0; retry < 60; retry++) {
        int c;
        c = ser_get(600);
        if (c == 'C')
            break;
        if (retry == 59)
            return 1;
    }
    for (retry = 0; retry < 10; retry++) {
        xm_send_pkt(0, 128, 1);
        if (xm_wait_ack() == 1)
            return 0;
    }
    return 1;
}

int ymodem_recv(void)
{
    int files;
    files = 0;
    for (;;) {
        int blk;
        int len;
        int retry;
        long size;
        int f;
        char lname[20];
        len = -1;
        xm_first_to = 100;
        for (retry = 0; retry < 10 && len < 0; retry++) {
            ser_put('C');
            len = xm_recv_pkt(1, &blk);
            if (len == -2)
                return 1;
        }
        xm_first_to = 600;
        if (len < 0)
            return 1;
        if (buf[0] == 0) {      /* batch end */
            ser_put(ACK);
            return files > 0 ? 0 : 1;
        }
        local_name(lname, buf);
        size = -1;
        {
            int i;
            i = strlen(buf) + 1;
            if (buf[i] >= '0' && buf[i] <= '9') {
                size = 0;
                while (buf[i] >= '0' && buf[i] <= '9')
                    size = size * 10 + (buf[i++] - '0');
            }
        }
        f = xf_open(lname, 'w');
        if (!f)
            return 1;
        prog("SXFER: RECV ");
        prog(lname);
        prog("\r\n");
        ser_put(ACK);
        ser_put('C');
        xm_eot_nak = 1;
        if (xm_recv_data(1, size) != 0) {
            xf_close();
            return 1;
        }
        if (xf_close() != 0)
            return 1;
        files++;
    }
}

