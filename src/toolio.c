/* toolio.c - see toolio.h. */
#include "toolio.h"
#include "string.h"

void tio_putc(int c)
{
    __cc_conout(c & 255);
}

static void out_s(char *s)
{
    int i;
    for (i = 0; s[i] != 0; i++)
        tio_putc(s[i]);
}

static void out_pad(int n, int c)
{
    while (n > 0) {
        tio_putc(c);
        n--;
    }
}

static void out_num(unsigned long v, int base,
                    int upper, int sign, int width,
                    int left, int zero)
{
    char tmp[12];
    int n;
    int len;
    n = 0;
    if (v == 0)
        tmp[n++] = '0';
    while (v != 0) {
        int d;
        d = (int)(v % (unsigned long)base);
        tmp[n++] = d < 10 ? '0' + d :
            (upper ? 'A' : 'a') + d - 10;
        v = v / (unsigned long)base;
    }
    len = n + (sign != 0);
    if (!left && !zero)
        out_pad(width - len, ' ');
    if (sign)
        tio_putc(sign);
    if (!left && zero)
        out_pad(width - len, '0');
    while (n > 0)
        tio_putc(tmp[--n]);
    if (left)
        out_pad(width - len, ' ');
}

int tio_printf(char *fmt, ...)
{
    int *ap;
    int i;
    ap = (int *)&fmt + 1;
    i = 0;
    while (fmt[i] != 0) {
        int left;
        int zero;
        int width;
        int islong;
        int c;
        c = fmt[i++] & 255;
        if (c != '%') {
            tio_putc(c);
            continue;
        }
        left = 0;
        zero = 0;
        width = 0;
        islong = 0;
        while (fmt[i] == '-' || fmt[i] == '0') {
            if (fmt[i] == '-')
                left = 1;
            else
                zero = 1;
            i++;
        }
        while (fmt[i] >= '0' && fmt[i] <= '9')
            width = width * 10 + (fmt[i++] - '0');
        if (fmt[i] == 'l') {
            islong = 1;
            i++;
        }
        c = fmt[i] != 0 ? fmt[i++] & 255 : 0;
        if (c == 'd' || c == 'i') {
            long v;
            int sign;
            unsigned long mag;
            if (islong) {
                v = *(long *)ap;
                ap += 2;
            } else
                v = *ap++;
            sign = 0;
            if (v < 0) {
                sign = '-';
                mag = (unsigned long)(-(v + 1)) + 1;
            } else
                mag = (unsigned long)v;
            out_num(mag, 10, 0, sign, width, left,
                    zero);
        } else if (c == 'u' || c == 'x' ||
                   c == 'X') {
            unsigned long v;
            if (islong) {
                v = *(unsigned long *)ap;
                ap += 2;
            } else
                v = (unsigned int)*ap++;
            out_num(v, c == 'u' ? 10 : 16,
                    c == 'X', 0, width, left, zero);
        } else if (c == 's') {
            char *s;
            int len;
            s = (char *)*ap++;
            if (s == 0)
                s = "(null)";
            len = (int)strlen(s);
            if (!left)
                out_pad(width - len, ' ');
            out_s(s);
            if (left)
                out_pad(width - len, ' ');
        } else if (c == 'c') {
            int ch;
            ch = *ap++;
            if (!left)
                out_pad(width - 1, ' ');
            tio_putc(ch);
            if (left)
                out_pad(width - 1, ' ');
        } else if (c == '%') {
            tio_putc('%');
        } else if (c != 0) {
            tio_putc(c);
        }
    }
    return 0;
}

int tio_open(char *name)
{
    return __cc_cfio_open(name, 'r');
}

int tio_getc(void)
{
    int c;
    c = __cc_cfio_getc();
    return c < 0 ? -1 : (c & 255);
}

void tio_close(void)
{
    __cc_cfio_close();
}

int tio_readline(char *buf, int max)
{
    int n;
    int c;
    n = 0;
    while (n < max - 1) {
        c = tio_getc();
        if (c < 0)
            break;
        buf[n++] = (char)c;
        if (c == '\n')
            break;
    }
    buf[n] = 0;
    return n;
}

int tio_getline(char *buf, int max)
{
    int n;
    if (max > 128)
        max = 128;
    n = __cc_getlin(buf, max - 2);
    if (n < 0)
        n = 0;
    buf[n] = '\n';
    buf[n + 1] = 0;
    return n + 1;
}

char *tio_scratch(int *cap)
{
    int base;
    base = (int)__end;
    if (base < 0x9000)
        *cap = 0x9000 - base;
    else
        *cap = 0;
    return __end;
}

static int st_handle;
static int st_stdin;
static int st_peek;
static char st_line[128];
static int st_pos;
static int st_len;

int tio_stream_open(char *name)
{
    st_peek = -2;
    st_pos = 0;
    st_len = 0;
    if (name[0] == '-' && name[1] == 0) {
        st_stdin = 1;
        st_handle = 0;
        return 1;
    }
    st_stdin = 0;
    st_handle = tio_open(name);
    return st_handle != 0;
}

static int st_raw(void)
{
    if (st_stdin) {
        if (st_pos >= st_len) {
            st_len = tio_getline(st_line, 128);
            if (st_len <= 1)
                return -1;
            st_pos = 0;
        }
        return st_line[st_pos++] & 255;
    }
    return tio_getc();
}

int tio_sgetc(void)
{
    int c;
    if (st_peek != -2) {
        c = st_peek;
        st_peek = -2;
        return c;
    }
    return st_raw();
}

int tio_speek(void)
{
    if (st_peek == -2)
        st_peek = st_raw();
    return st_peek;
}

void tio_stream_close(void)
{
    if (!st_stdin && st_handle != 0)
        tio_close();
    st_handle = 0;
}
