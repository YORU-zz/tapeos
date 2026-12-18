/* util.c - CC library stdlib, second half
 * (see stdlib.h).  CLIB3.A member UTIL.OBJ. */
#include "stdlib.h"
#include "string.h"
#include "ctype.h"
#include "stdio.h"

extern int errno;

/* ---- number to string ---- */
char *utoa(unsigned int value, char *buf, int radix)
{
    char tmp[18];
    int n;
    int i;
    if (radix < 2 || radix > 36) {
        buf[0] = 0;
        return buf;
    }
    n = 0;
    if (value == 0)
        tmp[n++] = '0';
    while (value != 0) {
        int d;
        d = value % radix;
        tmp[n++] = d < 10 ? '0' + d : 'a' + d - 10;
        value = value / radix;
    }
    i = 0;
    while (n > 0)
        buf[i++] = tmp[--n];
    buf[i] = 0;
    return buf;
}

char *ltoa(long value, char *buf, int radix)
{
    char tmp[34];
    int n;
    int i;
    unsigned long v;
    int neg;
    if (radix < 2 || radix > 36) {
        buf[0] = 0;
        return buf;
    }
    neg = 0;
    if (value < 0 && radix == 10) {
        neg = 1;
        v = (unsigned long)(-(value + 1)) + 1;
    } else
        v = (unsigned long)value;
    n = 0;
    if (v == 0)
        tmp[n++] = '0';
    while (v != 0) {
        int d;
        d = (int)(v % (unsigned long)radix);
        tmp[n++] = d < 10 ? '0' + d : 'a' + d - 10;
        v = v / (unsigned long)radix;
    }
    i = 0;
    if (neg)
        buf[i++] = '-';
    while (n > 0)
        buf[i++] = tmp[--n];
    buf[i] = 0;
    return buf;
}

char *itoa(int value, char *buf, int radix)
{
    return ltoa((long)value, buf, radix);
}

/* ---- string to number ---- */
static int digitval(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z')
        return c - 'A' + 10;
    return 99;
}

unsigned long strtoul(char *s, char **end, int base)
{
    char *p;
    int neg;
    int any;
    int overflow;
    unsigned long v;
    unsigned long limit;
    p = s;
    while (isspace(*p & 255))
        p++;
    neg = 0;
    if (*p == '-' || *p == '+') {
        neg = *p == '-';
        p++;
    }
    if ((base == 0 || base == 16) &&
        p[0] == '0' && (p[1] == 'x' || p[1] == 'X') &&
        digitval(p[2] & 255) < 16) {
        p += 2;
        base = 16;
    } else if (base == 0)
        base = p[0] == '0' ? 8 : 10;
    if (base < 2 || base > 36) {
        if (end)
            *end = s;
        errno = 4;              /* EINVAL */
        return 0;
    }
    v = 0;
    any = 0;
    overflow = 0;
    limit = 0xFFFFFFFFUL / (unsigned long)base;
    while (digitval(*p & 255) < base) {
        int d;
        d = digitval(*p & 255);
        if (v > limit ||
            (v == limit &&
             (unsigned long)d >
                 0xFFFFFFFFUL % (unsigned long)base))
            overflow = 1;
        else
            v = v * (unsigned long)base +
                (unsigned long)d;
        any = 1;
        p++;
    }
    if (!any) {
        if (end)
            *end = s;
        return 0;
    }
    if (end)
        *end = p;
    if (overflow) {
        errno = 9;              /* ERANGE */
        return 0xFFFFFFFFUL;
    }
    return neg ? (unsigned long)(0 - v) : v;
}

long strtol(char *s, char **end, int base)
{
    char *p;
    char *q;
    int neg;
    unsigned long v;
    p = s;
    while (isspace(*p & 255))
        p++;
    neg = *p == '-';
    if (*p == '-' || *p == '+')
        p++;
    /* magnitude only: strtoul would negate */
    v = strtoul(p, &q, base);
    if (end)
        *end = q == p ? s : q;
    if (q == p)
        return 0;
    if (neg) {
        if (v > 2147483648UL) {
            errno = 9;
            return -2147483647L - 1L;
        }
        return -(long)v;
    }
    if (v > 2147483647UL) {
        errno = 9;
        return 2147483647L;
    }
    return (long)v;
}

long atol(char *s)
{
    return strtol(s, NULL, 10);
}

/* ---- div ---- */
div_t div(int num, int den)
{
    div_t r;
    r.quot = num / den;
    r.rem = num % den;
    return r;
}

ldiv_t ldiv(long num, long den)
{
    ldiv_t r;
    r.quot = num / den;
    r.rem = num % den;
    return r;
}

/* ---- rand ---- */
static unsigned long rand_state = 1;

void srand(unsigned int seed)
{
    rand_state = seed;
}

int rand(void)
{
    rand_state = rand_state * 1103515245UL + 12345UL;
    return (int)((rand_state >> 16) & 32767UL);
}
