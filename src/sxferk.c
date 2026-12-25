/* sxferk.c - SXFER Kermit TU. */
#include "sxfer.h"

/* ================= Kermit ================= */
static int k_seq;
static char k_pkt[120];

static int k_check(char *p, int n)
{
    int i;
    int s;
    s = 0;
    for (i = 0; i < n; i++)
        s += p[i] & 255;
    return ((s + ((s >> 6) & 3)) & 63) + 32;
}

static void k_send(int type, char *data, int n)
{
    int i;
    int len;
    len = n + 3;                /* seq,type,check */
    k_pkt[0] = SOH;
    k_pkt[1] = len + 32;
    k_pkt[2] = k_seq + 32;
    k_pkt[3] = type;
    for (i = 0; i < n; i++)
        k_pkt[4 + i] = data[i];
    k_pkt[4 + n] = k_check(k_pkt + 1, n + 3);
    k_pkt[5 + n] = 13;
    for (i = 0; i < n + 6; i++)
        ser_put(k_pkt[i]);
}

/* receive packet: type or -1; data in buf,
 * length in *n_out, seq in *seq_out */
static int k_recv(int *n_out, int *seq_out)
{
    int c;
    int len;
    int i;
    char raw[120];
    for (;;) {
        c = ser_get(600);
        if (c < 0)
            return -1;
        if (c == SOH)
            break;
    }
    c = ser_get(10);
    if (c < 32)
        return -1;
    len = c - 32;
    if (len < 3 || len > 95)
        return -1;
    raw[0] = c;
    for (i = 1; i <= len; i++) {
        c = ser_get(10);
        if (c < 0)
            return -1;
        raw[i] = c;
    }
    c = ser_get(10);            /* EOL */
    if (k_check(raw, len) != (raw[len] & 255))
        return -1;
    *seq_out = raw[1] - 32;
    *n_out = len - 3;
    for (i = 0; i < len - 3; i++)
        buf[i] = raw[3 + i];
    buf[len - 3] = 0;
    return raw[2] & 255;
}

static int k_wait_ack(char *data, int *n_out)
{
    int retry;
    for (retry = 0; retry < 10; retry++) {
        int n;
        int seq;
        int type;
        type = k_recv(&n, &seq);
        if (type == 'Y') {
            if (data != NULL) {
                int i;
                for (i = 0; i < n; i++)
                    data[i] = buf[i];
                data[n] = 0;
            }
            if (n_out != NULL)
                *n_out = n;
            k_seq = (k_seq + 1) & 63;
            return 0;
        }
        if (type == 'E')
            return -1;
        /* NAK/timeout: caller resends by
         * returning 1 with same seq */
        return 1;
    }
    return -1;
}

/* send packet with retry on NAK/timeout */
static int k_send_wait(int type, char *data, int n,
                       char *ackdata, int *ackn)
{
    int retry;
    for (retry = 0; retry < 10; retry++) {
        int r;
        k_send(type, data, n);
        r = k_wait_ack(ackdata, ackn);
        if (r == 0)
            return 0;
        if (r < 0)
            return -1;
    }
    return -1;
}

static char k_params[] = {
    94 + 32, 5 + 32, 0 + 32, 0, 13 + 32, '#',
    'N', '1', 0
};

int kermit_send(int argc, char **argv, int base)
{
    int i;
    k_seq = 0;
    if (k_send_wait('S', k_params, 8, NULL, NULL) != 0)
        return 1;
    for (i = base; i < argc; i++) {
        int f;
        f = xf_open(argv[i], 'r');
        if (!f)
            return 1;
        local_name(namebuf, argv[i]);
        if (k_send_wait('F', namebuf,
                        strlen(namebuf),
                        NULL, NULL) != 0) {
            xf_close();
            return 1;
        }
        for (;;) {
            char enc[92];
            int n;
            int c;
            n = 0;
            while (n < 88) {
                c = xf_getc();
                if (c < 0)
                    break;
                c &= 255;
                if (c < 32 || c == 127) {
                    enc[n++] = '#';
                    enc[n++] = c ^ 64;
                } else if (c == '#') {
                    enc[n++] = '#';
                    enc[n++] = '#';
                } else
                    enc[n++] = c;
            }
            if (n == 0)
                break;
            if (k_send_wait('D', enc, n,
                            NULL, NULL) != 0) {
                xf_close();
                return 1;
            }
        }
        xf_close();
        if (k_send_wait('Z', "", 0, NULL, NULL) != 0)
            return 1;
    }
    return k_send_wait('B', "", 0, NULL, NULL) == 0
        ? 0 : 1;
}

int kermit_recv(void)
{
    int f;
    int files;
    int expect;
    f = 0;
    files = 0;
    expect = 0;
    for (;;) {
        int n;
        int seq;
        int type;
        int retry;
        type = -1;
        for (retry = 0; retry < 10; retry++) {
            type = k_recv(&n, &seq);
            if (type >= 0)
                break;
        }
        if (type < 0)
            return 1;
        if (seq != expect) {
            /* duplicate: re-ACK previous */
            k_seq = seq;
            k_send('Y', "", 0);
            continue;
        }
        k_seq = seq;
        if (type == 'S') {
            k_send('Y', k_params, 8);
        } else if (type == 'F') {
            char lname[20];
            local_name(lname, buf);
            f = xf_open(lname, 'w');
            if (!f) {
                k_send('E', "CANNOT CREATE", 13);
                return 1;
            }
            prog("SXFER: RECV ");
            prog(lname);
            prog("\r\n");
            k_send('Y', "", 0);
        } else if (type == 'D') {
            int i;
            if (!f)
                return 1;
            for (i = 0; i < n; i++) {
                int c;
                c = buf[i] & 255;
                if (c == '#' && i + 1 < n) {
                    c = buf[++i] & 255;
                    if (c != '#')
                        c ^= 64;
                }
                xf_putc(c);
            }
            k_send('Y', "", 0);
        } else if (type == 'Z') {
            if (f) {
                if (xf_close() != 0)
                    return 1;
                f = 0;
                files++;
            }
            k_send('Y', "", 0);
        } else if (type == 'B') {
            k_send('Y', "", 0);
            return files > 0 ? 0 : 1;
        } else if (type == 'E') {
            return 1;
        } else {
            k_send('N', "", 0);
            continue;
        }
        expect = (expect + 1) & 63;
    }
}

