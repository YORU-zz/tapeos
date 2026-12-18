/* scanf.c - CC library scanf core (see stdio.h).
 * CLIB3.A member SCANF.OBJ: sscanf/vsscanf and the
 * shared core.  fscanf/scanf live in LOWIO.OBJ so
 * a sscanf-only program does not pull the stdio
 * file half; LOWIO registers fgetc through
 * __scanf_getc_fn.  One character of pushback. */
#include "stdio.h"
#include "ctype.h"
#include "string.h"
#include "stdlib.h"

static FILE *sc_file;
static char *sc_str;
static int sc_pos;
/* static, not stack: 128+64 byte locals inside
   the conversion loop overflow CC's frame */
static char sc_set[128];
static char sc_tmp[64];

int (*__scanf_getc_fn)(FILE *f);

static int sc_get(void)
{
    if (sc_file)
        return __scanf_getc_fn(sc_file);
    if (sc_str[sc_pos] == 0)
        return EOF;
    return sc_str[sc_pos++] & 255;
}

static void sc_unget(int c)
{
    if (c == EOF)
        return;
    if (sc_file) {
        /* own pushback: calling ungetc would make
           SCANF.OBJ depend on LOWIO.OBJ and break
           the archive order (CLIB4 before CLIB3) */
        if (sc_file->push < 0) {
            sc_file->push = c & 255;
            sc_file->eof = 0;
            if (sc_file->pos > 0)
                sc_file->pos--;
        }
    } else if (sc_pos > 0)
        sc_pos--;
}

/* skip whitespace; return first non-space or EOF
 * (consumed). */
static int sc_skip(void)
{
    int c;
    do {
        c = sc_get();
    } while (c != EOF && isspace(c));
    return c;
}

static int sc_digit(int c, int base)
{
    int d;
    if (c >= '0' && c <= '9')
        d = c - '0';
    else if (c >= 'a' && c <= 'z')
        d = c - 'a' + 10;
    else if (c >= 'A' && c <= 'Z')
        d = c - 'A' + 10;
    else
        return -1;
    return d < base ? d : -1;
}

/* Parse an integer field.  first is the already-read
 * first character.  Returns 1 ok, 0 matching failure,
 * -1 input failure.  *out gets the magnitude, *neg
 * the sign, *used the characters consumed. */
static int sc_int(int first, int base, int width,
                  unsigned long *out, int *neg,
                  int *used)
{
    int c;
    int any;
    unsigned long v;
    c = first;
    *neg = 0;
    *used = 0;
    if (c == '-' || c == '+') {
        *neg = c == '-';
        (*used)++;
        if (width > 0 && *used >= width)
            return 0;
        c = sc_get();
        if (c == EOF)
            return *used > 0 ? 0 : -1;
    }
    if (base == 0) {
        if (c == '0') {
            int c2;
            (*used)++;
            if (width > 0 && *used >= width) {
                *out = 0;
                return 1;
            }
            c2 = sc_get();
            if (c2 == 'x' || c2 == 'X') {
                base = 16;
                (*used)++;
                c = sc_get();
            } else {
                base = 8;
                c = c2;
                v = 0;
                any = 1;
                goto digits;
            }
        } else
            base = 10;
    } else if (base == 16 && c == '0') {
        int c2;
        c2 = sc_get();
        if (c2 == 'x' || c2 == 'X') {
            *used += 2;
            c = sc_get();
        } else {
            sc_unget(c2);
        }
    }
    v = 0;
    any = 0;
digits:
    while (c != EOF && sc_digit(c, base) >= 0) {
        if (width > 0 && *used >= width)
            break;
        v = v * (unsigned long)base +
            (unsigned long)sc_digit(c, base);
        any = 1;
        (*used)++;
        if (width > 0 && *used >= width)
            break;
        c = sc_get();
    }
    if (c != EOF && !(width > 0 && *used >= width &&
                      sc_digit(c, base) >= 0))
        sc_unget(c);
    if (!any)
        return c == EOF && *used == 0 ? -1 : 0;
    *out = v;
    return 1;
}

static int sc_core(char *fmt, int *ap)
{
    int i;
    int assigned;
    int c;
    i = 0;
    assigned = 0;
    while (fmt[i]) {
        int suppress;
        int width;
        int islong;
        int conv;
        c = fmt[i++] & 255;
        if (isspace(c)) {
            int d;
            d = sc_skip();
            sc_unget(d);
            continue;
        }
        if (c != '%') {
            int d;
            d = sc_get();
            if (d == EOF)
                return assigned ? assigned : EOF;
            if (d != c) {
                sc_unget(d);
                return assigned;
            }
            continue;
        }
        suppress = 0;
        width = 0;
        islong = 0;
        if (fmt[i] == '*') {
            suppress = 1;
            i++;
        }
        while (isdigit(fmt[i] & 255))
            width = width * 10 + (fmt[i++] - '0');
        if (fmt[i] == 'l' || fmt[i] == 'h') {
            islong = fmt[i] == 'l';
            i++;
        }
        conv = fmt[i++] & 255;
        if (conv == '%') {
            int d;
            d = sc_skip();
            if (d == EOF)
                return assigned ? assigned : EOF;
            if (d != '%') {
                sc_unget(d);
                return assigned;
            }
            continue;
        }
        if (conv == 'n') {
            if (!suppress) {
                int *p;
                p = (int *)*ap++;
                *p = assigned;
            }
            continue;
        }
        if (conv == 'c') {
            int want;
            int got;
            char *p;
            want = width > 0 ? width : 1;
            if (suppress)
                p = NULL;
            else {
                p = (char *)*ap;
                ap++;
            }
            got = 0;
            while (got < want) {
                int d;
                d = sc_get();
                if (d == EOF)
                    break;
                if (p)
                    p[got] = d;
                got++;
            }
            if (got == 0)
                return assigned ? assigned : EOF;
            if (!suppress)
                assigned++;
            continue;
        }
        if (conv == 's' || conv == '[') {
            char *set;
            int negate;
            int d;
            int got;
            char *p;
            set = sc_set;
            negate = 0;
            if (conv == '[') {
                int j;
                for (j = 0; j < 128; j++)
                    set[j] = 0;
                if (fmt[i] == '^') {
                    negate = 1;
                    i++;
                }
                if (fmt[i] == ']') {
                    set[']'] = 1;
                    i++;
                }
                while (fmt[i] && fmt[i] != ']') {
                    if (fmt[i + 1] == '-' &&
                        fmt[i + 2] && fmt[i + 2] != ']') {
                        int a;
                        int b;
                        a = fmt[i] & 255;
                        b = fmt[i + 2] & 255;
                        for (j = a; j <= b && j < 128; j++)
                            set[j] = 1;
                        i += 3;
                    } else {
                        set[fmt[i] & 255] = 1;
                        i++;
                    }
                }
                if (fmt[i] == ']')
                    i++;
            }
            if (conv == 's')
                d = sc_skip();
            else
                d = sc_get();
            if (d == EOF)
                return assigned ? assigned : EOF;
            if (suppress)
                p = NULL;
            else {
                p = (char *)*ap;
                ap++;
            }
            got = 0;
            while (d != EOF &&
                   (conv == 's' ? !isspace(d)
                                : (d < 128 &&
                                   (set[d] != negate))) &&
                   (width == 0 || got < width)) {
                if (p)
                    p[got] = d;
                got++;
                if (width > 0 && got >= width) {
                    d = EOF;    /* stored, no unget */
                    break;
                }
                d = sc_get();
            }
            if (d != EOF)
                sc_unget(d);
            if (got == 0)
                return assigned;
            if (p)
                p[got] = 0;
            if (!suppress)
                assigned++;
            continue;
        }
        if (conv == 'd' || conv == 'i' || conv == 'u' ||
            conv == 'o' || conv == 'x' || conv == 'X') {
            int base;
            int d;
            int neg;
            int used;
            int r;
            unsigned long v;
            if (conv == 'd' || conv == 'u')
                base = 10;
            else if (conv == 'i')
                base = 0;
            else if (conv == 'o')
                base = 8;
            else
                base = 16;
            d = sc_skip();
            if (d == EOF)
                return assigned ? assigned : EOF;
            r = sc_int(d, base, width, &v, &neg, &used);
            if (r <= 0)
                return assigned ? assigned :
                       (r < 0 ? EOF : 0);
            if (!suppress) {
                if (islong) {
                    long *p;
                    p = (long *)*ap++;
                    *p = neg ? -(long)v : (long)v;
                } else {
                    int *p;
                    p = (int *)*ap++;
                    *p = neg ? -(int)v : (int)v;
                }
                assigned++;
            }
            continue;
        }
        if (conv == 'f' || conv == 'e' || conv == 'g' ||
            conv == 'E' || conv == 'G') {
            char *tmp;
            int d;
            int n;
            int any;
            double v;
            tmp = sc_tmp;
            d = sc_skip();
            if (d == EOF)
                return assigned ? assigned : EOF;
            n = 0;
            any = 0;
            if (d == '-' || d == '+') {
                tmp[n++] = d;
                d = sc_get();
            }
            while (d != EOF && isdigit(d) &&
                   (width == 0 || n < width)) {
                tmp[n++] = d;
                any = 1;
                if (n >= 60)
                    break;
                d = sc_get();
            }
            if (d == '.' && (width == 0 || n < width)) {
                tmp[n++] = d;
                d = sc_get();
                while (d != EOF && isdigit(d) &&
                       (width == 0 || n < width)) {
                    tmp[n++] = d;
                    any = 1;
                    if (n >= 60)
                        break;
                    d = sc_get();
                }
            }
            if (any && (d == 'e' || d == 'E') &&
                (width == 0 || n < width)) {
                int d2;
                tmp[n++] = d;
                d2 = sc_get();
                if (d2 == '-' || d2 == '+') {
                    tmp[n++] = d2;
                    d2 = sc_get();
                }
                if (isdigit(d2)) {
                    while (isdigit(d2) && n < 60) {
                        tmp[n++] = d2;
                        d2 = sc_get();
                    }
                }
                d = d2;
            }
            sc_unget(d);
            if (!any)
                return assigned;
            tmp[n] = 0;
            v = strtod(tmp, NULL);
            if (!suppress) {
                float *p;
                p = (float *)*ap++;
                *p = (float)v;
                assigned++;
            }
            continue;
        }
        return assigned;        /* unknown conversion */
    }
    return assigned;
}


int __scanf_core(char *fmt, int *ap, FILE *file,
                 char *str)
{
    sc_file = file;
    sc_str = str;
    sc_pos = 0;
    return sc_core(fmt, ap);
}

int vsscanf(char *buf, char *fmt, va_list ap)
{
    return __scanf_core(fmt, ap, NULL, buf);
}

int sscanf(char *buf, char *fmt, ...)
{
    return vsscanf(buf, fmt, (int *)(&fmt + 1));
}

