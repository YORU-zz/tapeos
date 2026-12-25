/* sxfer.c - SXFER: serial file transfer over
 * /DEV/SE (IOCS SIN/SOUT/SPOLL, 9600 8N1).
 * User request 2026-12-25: XMODEM, and the
 * smarter ones too - "all of them".  Protocols:
 * XMODEM (checksum/CRC, 128/1K), YMODEM (batch,
 * name+size), ZMODEM (ZRINIT/ZFILE/ZDATA/ZEOF/
 * ZFIN, in-session ZRPOS resume), Kermit
 * (S/F/D/Z/B, type-1 checksum, control quoting).
 * Reproduction-side seasoning: the novel does
 * not specify a transfer command.
 *
 *   SXFER send xmodem [-k] FILE
 *   SXFER recv xmodem FILE
 *   SXFER send ymodem|zmodem|kermit FILE...
 *   SXFER recv ymodem|zmodem|kermit
 *   SXFER -h | -V
 * Argument form is silent on success (-v prints
 * progress to the console, never to the line;
 * roadmap 82).  Exit 0/1.  X1 only (.SEROVL).
 * Host test build: -DSXFER_HOST_TEST wires the
 * serial face to stdin/stdout for the python
 * peer checks in tools/check-sxfer-*.py. */
#include "sxfer.h"

#ifndef SXFER_HOST_TEST
int __cc_conout(int c);
int __cc_spoll(void);   /* 1 ready, 0 none, -1 no .SEROVL */
int __cc_sin(void);
int __cc_sout(int c);
#endif


int verbose;
char buf[1024];
char namebuf[64];

/* ---- console / serial faces ---- */
void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++) {
#ifdef SXFER_HOST_TEST
        fputc(s[i], stderr);
#else
        __cc_conout(s[i] & 255);
#endif
    }
}

void prog(char *s)
{
    if (verbose)
        out_s(s);
}

#ifdef SXFER_HOST_TEST
#include <unistd.h>
#include <sys/select.h>
int ser_get(int ticks)
{
    fd_set rf;
    struct timeval tv;
    unsigned char c;
    FD_ZERO(&rf);
    FD_SET(0, &rf);
    tv.tv_sec = ticks / 100;
    tv.tv_usec = (ticks % 100) * 10000;
    if (select(1, &rf, 0, 0, &tv) <= 0)
        return -1;
    if (read(0, &c, 1) != 1)
        return -1;
    return c;
}
int ser_put(int c)
{
    unsigned char b;
    b = c & 255;
    return write(1, &b, 1) == 1 ? 0 : -1;
}
int ser_present(void) { return 1; }
#else
/* ticks are poll-loop units (~0.1s each at the
 * shell clock; exact rate is not contractual,
 * only that retries eventually fire). */
int ser_get(int ticks)
{
    int i;
    int j;
    for (i = 0; i < ticks; i++) {
        int r;
        r = __cc_spoll();
        if (r < 0)
            return -2;
        if (r > 0)
            return __cc_sin() & 255;
        for (j = 0; j < 3000; j++)
            ;
    }
    return -1;
}
int ser_put(int c)
{
    return __cc_sout(c & 255);
}
int ser_present(void)
{
    return __cc_spoll() >= 0;
}
#endif

void ser_flush_in(void)
{
    while (ser_get(1) >= 0)
        ;
}

/* ---- checksums ---- */
int crc16(char *p, int n, int crc)
{
    int i;
    int j;
    for (i = 0; i < n; i++) {
        crc ^= (p[i] & 255) << 8;
        for (j = 0; j < 8; j++)
            crc = (crc & 0x8000) ?
                ((crc << 1) ^ 0x1021) : (crc << 1);
        crc &= 0xffff;
    }
    return crc;
}

long crc32_upd(long crc, int c)
{
    int j;
    crc ^= c & 255;
    for (j = 0; j < 8; j++)
        crc = (crc & 1) ?
            (((crc >> 1) & 0x7fffffffL) ^ 0xEDB88320L)
            : ((crc >> 1) & 0x7fffffffL);
    return crc;
}

/* ---- file face: one CFIO handle (no stdio:
 * its workspace would push the image over the
 * 0x9000 CFIO pool seat) ---- */
#ifdef SXFER_HOST_TEST
static FILE *hf;
int xf_open(char *name, int mode)
{
    hf = fopen(name, mode == 'r' ? "rb" : "wb");
    return hf != NULL;
}
int xf_getc(void) { return fgetc(hf); }
int xf_putc(int c) { return fputc(c, hf); }
int xf_close(void) { return fclose(hf); }
#else
int __cc_cfio_open(char *name, int mode);
int __cc_cfio_close(void);
int __cc_cfio_getc(void);
int __cc_cfio_putc(int c);
int xf_open(char *name, int mode)
{
    return __cc_cfio_open(name, mode);
}
int xf_getc(void)
{
    int c;
    c = __cc_cfio_getc();
    return c < 0 ? -1 : (c & 255);
}
int xf_putc(int c)
{
    return __cc_cfio_putc(c & 255);
}
int xf_close(void) { return __cc_cfio_close(); }
#endif

long xf_size(char *name)
{
    long n;
    if (!xf_open(name, 'r'))
        return -1;
    n = 0;
    while (xf_getc() >= 0)
        n++;
    xf_close();
    return n;
}

/* reopen and discard pos bytes (ZRPOS resume) */
int xf_skip(char *name, long pos)
{
    xf_close();
    if (!xf_open(name, 'r'))
        return -1;
    while (pos > 0) {
        if (xf_getc() < 0)
            return -1;
        pos--;
    }
    return 0;
}

/* peer-supplied name -> local name: basename,
 * at most 16 chars, no drive/path separators. */
void local_name(char *dst, char *src)
{
    int i;
    int j;
    j = 0;
    for (i = 0; src[i]; i++)
        if (src[i] == '/' || src[i] == ':' ||
            src[i] == '\\')
            j = i + 1;
    i = 0;
    while (src[j] && i < 16) {
        dst[i++] = src[j++];
    }
    dst[i] = 0;
    if (i == 0)
        strcpy(dst, "RECVFILE");
}

/* ================= main ================= */
static int eq(char *a, char *b)
{
    return strcmp(a, b) == 0;
}

int main(int argc, char **argv)
{
    int i;
    int base;
    int onek;
    int sendf;
    char *proto;
#ifdef SXFER_HOST_TEST
    argc--;                     /* TapeOS argv has */
    argv++;                     /* no program name */
#endif
    verbose = 0;
    onek = 0;
    base = 0;
    for (i = 0; i < argc; i++) {
        if (eq(argv[i], "-V") ||
            eq(argv[i], "--version")) {
            out_s("SXFER - SERIAL FILE TRANSFER\r\n");
            return 0;
        }
        if (eq(argv[i], "-h") ||
            eq(argv[i], "--help")) {
            out_s("USAGE: SXFER [-v] send|recv "
                  "xmodem|ymodem|zmodem|kermit "
                  "[-k] [FILE...]\r\n");
            return 0;
        }
        if (eq(argv[i], "-v")) {
            verbose = 1;
            base = i + 1;
        }
    }
    if (argc - base < 2) {
        out_s("USAGE: SXFER [-v] send|recv "
              "xmodem|ymodem|zmodem|kermit "
              "[-k] [FILE...]\r\n");
        return 1;
    }
    if (eq(argv[base], "send"))
        sendf = 1;
    else if (eq(argv[base], "recv"))
        sendf = 0;
    else
        return 1;
    proto = argv[base + 1];
    base += 2;
    if (base < argc && eq(argv[base], "-k")) {
        onek = 1;
        base++;
    }
    if (!ser_present()) {
        out_s("SXFER: NO SERIAL (.SEROVL)\r\n");
        return 1;
    }
    if (eq(proto, "xmodem")) {
        if (argc - base != 1)
            return 1;
        return sendf ? xmodem_send(argv[base], onek)
                     : xmodem_recv(argv[base]);
    }
    if (eq(proto, "ymodem"))
        return sendf ? (argc - base >= 1 ?
                        ymodem_send(argc, argv, base)
                        : 1)
                     : ymodem_recv();
    if (eq(proto, "zmodem"))
        return sendf ? (argc - base >= 1 ?
                        zmodem_send(argc, argv, base)
                        : 1)
                     : zmodem_recv();
    if (eq(proto, "kermit"))
        return sendf ? (argc - base >= 1 ?
                        kermit_send(argc, argv, base)
                        : 1)
                     : kermit_recv();
    return 1;
}
