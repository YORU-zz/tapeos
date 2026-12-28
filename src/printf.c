/* printf.c - CC library printf family (stdio.h).
 * Split from stdio.c: one TU would exceed the
 * compiler relocation table (MAXRELOC).
 * fprintf/vfprintf live in LOWIO.OBJ (CLIB4.A):
 * they are the only members that need fputc, and
 * keeping them out of this module means a
 * printf-only program does not pull the stdio
 * file half (STDIOF.OBJ, with its 8.3 KB CFIO
 * workspace).  LOWIO registers fputc through
 * pf_putc_fn and drives pf_core.
 * %f/%e/%g (and %E/%G/%F) format the 4-byte float
 * argument through __ftoa (FCORE2.OBJ in
 * MATHLIB.A, so a printf program links MATHLIB.A
 * as LINK.LST does).  An "l" before f/e/g is
 * accepted and ignored: double is float here. */
#include "stdio.h"

int __ftoa(unsigned long bits, char *buf, int prec,
           int mode);

/* ---- printf family ---- */
/* sink: mode 0 = FILE, 1 = string buffer */
static int pf_mode;
static FILE *pf_file;
static char *pf_buf;
static int pf_count;    /* <0: write failure (B35) */

int (*pf_putc_fn)(int c, FILE *f);

static void pf_out(int c)
{
    if (pf_count < 0)
        return;         /* stop at the first failure */
    if (pf_mode == 1)
        pf_buf[pf_count] = c;
    else if (pf_putc_fn != NULL &&
             pf_file != stdout && pf_file != stderr) {
        /* A file write failure must not look like
           success: record it so pf_core returns -1
           (B35; before, fprintf returned the full
           character count on a full disk).  The
           stream error indicator is set by the
           file half, so ferror() agrees. */
        if (pf_putc_fn(c, pf_file) < 0) {
            pf_count = -1;
            return;
        }
    } else
        putchar(c);
    pf_count++;
}

void pf_begin(FILE *f)
{
    pf_mode = 0;
    pf_file = f;
}

static void pf_pad(int n, int c)
{
    while (n > 0) {
        pf_out(c);
        n--;
    }
}

/* unsigned magnitude in base, with sign/prefix */
static void pf_num(unsigned long v, int base,
                   int upper, int sign, int width,
                   int prec, int left, int zero,
                   int alt)
{
    char tmp[12];
    int n;
    int len;
    int zeros;
    n = 0;
    if (v == 0)
        alt = 0;
    if (v == 0 && prec != 0)
        tmp[n++] = '0';
    while (v != 0) {
        int d;
        d = (int)(v % (unsigned long)base);
        tmp[n++] = d < 10 ? '0' + d :
            (upper ? 'A' : 'a') + d - 10;
        v = v / (unsigned long)base;
    }
    zeros = prec > n ? prec - n : 0;
    len = n + zeros + (sign != 0) +
        (alt && base == 16 ? 2 : 0);
    if (!left && !zero)
        pf_pad(width - len, ' ');
    if (sign)
        pf_out(sign);
    if (alt && base == 16) {
        pf_out('0');
        pf_out(upper ? 'X' : 'x');
    }
    if (!left && zero && prec < 0)
        pf_pad(width - len, '0');
    pf_pad(zeros, '0');
    while (n > 0)
        pf_out(tmp[--n]);
    if (left)
        pf_pad(width - len, ' ');
}

int pf_core(char *fmt, int *ap)
{
    int i;
    int c;
    pf_count = 0;
    i = 0;
    while (fmt[i]) {
        int left;
        int zero;
        int plus;
        int space;
        int alt;
        int width;
        int prec;
        int islong;
        c = fmt[i++] & 255;
        if (c != '%') {
            pf_out(c);
            continue;
        }
        left = zero = plus = space = alt = 0;
        width = 0;
        prec = -1;
        islong = 0;
        while (fmt[i] == '-' || fmt[i] == '0' ||
               fmt[i] == '+' || fmt[i] == ' ' ||
               fmt[i] == '#') {
            if (fmt[i] == '-') left = 1;
            if (fmt[i] == '0') zero = 1;
            if (fmt[i] == '+') plus = 1;
            if (fmt[i] == ' ') space = 1;
            if (fmt[i] == '#') alt = 1;
            i++;
        }
        while (fmt[i] >= '0' && fmt[i] <= '9')
            width = width * 10 + (fmt[i++] - '0');
        if (fmt[i] == '.') {
            i++;
            prec = 0;
            while (fmt[i] >= '0' && fmt[i] <= '9')
                prec = prec * 10 + (fmt[i++] - '0');
        }
        if (fmt[i] == 'l') {
            islong = 1;
            i++;
        }
        c = fmt[i] ? fmt[i++] & 255 : 0;
        if (c == 'd' || c == 'i') {
            long v;
            int sign;
            unsigned long mag;
            if (islong) {
                v = *(long *)ap;
                ap += 2;
            } else {
                v = *ap++;
            }
            sign = 0;
            if (v < 0) {
                sign = '-';
                mag = (unsigned long)(-(v + 1)) + 1;
            } else {
                mag = (unsigned long)v;
                if (plus) sign = '+';
                else if (space) sign = ' ';
            }
            pf_num(mag, 10, 0, sign, width, prec,
                   left, zero, 0);
        } else if (c == 'u' || c == 'x' || c == 'X') {
            unsigned long v;
            if (islong) {
                v = *(unsigned long *)ap;
                ap += 2;
            } else {
                v = (unsigned int)*ap++;
            }
            pf_num(v, c == 'u' ? 10 : 16, c == 'X',
                   0, width, prec, left, zero, alt);
        } else if (c == 'f' || c == 'F' || c == 'e' ||
                   c == 'E' || c == 'g' || c == 'G') {
            char fbuf[48];
            unsigned long bits;
            int len;
            int sign;
            int j;
            int extra;
            bits = *(unsigned long *)ap;
            ap += 2;
            len = __ftoa(bits, fbuf, prec, c);
            sign = 0;
            j = 0;
            if (fbuf[0] == '-') {
                sign = '-';
                j = 1;
            } else if (plus)
                sign = '+';
            else if (space)
                sign = ' ';
            extra = (sign != 0 && j == 0) ? 1 : 0;
            /* inf/nan are not zero-padded */
            if (fbuf[j] < '0' || fbuf[j] > '9')
                zero = 0;
            if (!left && !zero)
                pf_pad(width - len - extra, ' ');
            if (sign)
                pf_out(sign);
            if (!left && zero)
                pf_pad(width - len - extra, '0');
            while (j < len)
                pf_out(fbuf[j++] & 255);
            if (left)
                pf_pad(width - len - extra, ' ');
        } else if (c == 'c') {
            int ch;
            ch = *ap++;
            if (!left)
                pf_pad(width - 1, ' ');
            pf_out(ch & 255);
            if (left)
                pf_pad(width - 1, ' ');
        } else if (c == 's') {
            char *s;
            int len;
            int j;
            s = (char *)*ap++;
            if (s == NULL)
                s = "(null)";
            len = 0;
            while (s[len] &&
                   (prec < 0 || len < prec))
                len++;
            if (!left)
                pf_pad(width - len, ' ');
            for (j = 0; j < len; j++)
                pf_out(s[j] & 255);
            if (left)
                pf_pad(width - len, ' ');
        } else if (c == '%') {
            pf_out('%');
        } else if (c == 0) {
            break;
        } else {
            pf_out('%');
            pf_out(c);
        }
    }
    return pf_count;
}

int printf(char *fmt, ...)
{
    pf_mode = 0;
    pf_file = stdout;
    return pf_core(fmt, (int *)(&fmt + 1));
}

int sprintf(char *buf, char *fmt, ...)
{
    int n;
    pf_mode = 1;
    pf_buf = buf;
    n = pf_core(fmt, (int *)(&fmt + 1));
    buf[n] = 0;
    return n;
}

int vprintf(char *fmt, va_list ap)
{
    pf_mode = 0;
    pf_file = stdout;
    return pf_core(fmt, ap);
}

int vsprintf(char *buf, char *fmt, va_list ap)
{
    int n;
    pf_mode = 1;
    pf_buf = buf;
    n = pf_core(fmt, ap);
    buf[n] = 0;
    return n;
}
