/* math.c - CC math library, part 1 (see math.h).
 * fabs/floor/ceil/trunc/fmod/sqrt/hypot and the
 * exponent helpers frexp/ldexp/modf.
 *
 * Written in C and compiled by CC itself; float
 * arithmetic lowers to the fcore.c symbols.  A
 * union with unsigned long views the bit pattern
 * (float and unsigned long are both 4 bytes).
 */
#include "math.h"

union fbits {
    double d;
    unsigned long u;
};

static double m_nan(void)
{
    double z;
    z = 0.0;
    return z / z;
}

static double m_inf(void)
{
    double z;
    z = 0.0;
    return 1.0 / z;
}

static int m_isinf(double x)
{
    union fbits v;
    v.d = x;
    return ((v.u >> 23) & (unsigned long)255) == 255 &&
           (v.u & (unsigned long)8388607L) == 0;
}

double fabs(double x)
{
    union fbits v;
    v.d = x;
    v.u &= ((((unsigned long)0x7fff) << 16) |
            (unsigned long)0xffff);
    return v.d;
}

/* For |x| >= 2^31 the float spacing is already
 * > 1, so x is an integer and floor/ceil/trunc
 * are the identity.  Below that, (long)x
 * truncates toward zero exactly. */
double trunc(double x)
{
    if (x != x || fabs(x) >= 2147483648.0)
        return x;
    return (double)(long)x;
}

double floor(double x)
{
    double t;
    if (x != x || fabs(x) >= 2147483648.0)
        return x;
    t = (double)(long)x;
    if (x < 0.0 && t != x)
        t -= 1.0;
    return t;
}

double ceil(double x)
{
    double t;
    if (x != x || fabs(x) >= 2147483648.0)
        return x;
    t = (double)(long)x;
    if (x > 0.0 && t != x)
        t += 1.0;
    return t;
}

double frexp(double x, int *e)
{
    union fbits v;
    int ef;
    double r;

    v.d = x;
    ef = (int)((v.u >> 23) & (unsigned long)255);
    if (ef == 255 || x == 0.0) {
        *e = 0;
        return x;
    }
    if (ef == 0) {
        /* subnormal: scale into the normal range */
        r = frexp(x * 16777216.0, e);
        *e = *e - 24;
        return r;
    }
    *e = ef - 126;
    /* exponent field 126: mantissa in [0.5, 1) */
    v.u = v.u - (((unsigned long)ef) << 23) +
          (((unsigned long)126) << 23);
    return v.d;
}

double ldexp(double x, int n)
{
    /* Clamping is safe: 400 doublings overflow any
     * nonzero float to inf, 400 halvings underflow
     * any finite float to zero.  Scaling by powers
     * of two is exact until the final rounding. */
    if (n > 400)
        n = 400;
    if (n < -400)
        n = -400;
    while (n >= 16) {
        x *= 65536.0;
        n -= 16;
    }
    while (n > 0) {
        x *= 2.0;
        n--;
    }
    while (n <= -16) {
        x /= 65536.0;
        n += 16;
    }
    while (n < 0) {
        x *= 0.5;
        n++;
    }
    return x;
}

double modf(double x, double *ip)
{
    if (x != x) {
        *ip = x;
        return x;
    }
    if (m_isinf(x)) {
        *ip = x;
        return x < 0.0 ? -0.0 : 0.0;
    }
    *ip = trunc(x);
    return x - *ip;
}

/* Exact remainder: scale |y| up by a power of two
 * to |x|'s exponent, then subtract-and-halve.
 * Every subtraction is exact (the running value
 * stays below twice the scaled divisor), so the
 * result is the true fmod, sign of x. */
double fmod(double x, double y)
{
    double ax, ay, scaled;
    int ex, ey;

    if (x != x || y != y || y == 0.0 || m_isinf(x))
        return m_nan();
    if (m_isinf(y))
        return x;
    ax = fabs(x);
    ay = fabs(y);
    if (ax < ay)
        return x;
    frexp(ax, &ex);
    frexp(ay, &ey);
    scaled = ldexp(ay, ex - ey);
    while (scaled >= ay) {
        if (ax >= scaled)
            ax -= scaled;
        scaled *= 0.5;
    }
    return x < 0.0 ? -ax : ax;
}

/* Newton iteration on the frexp mantissa. */
double sqrt(double x)
{
    double m, y;
    int e, i;

    if (x < 0.0)
        return m_nan();
    if (x == 0.0 || m_isinf(x))
        return x;
    m = frexp(x, &e);   /* m in [0.5, 1) */
    if (e & 1) {
        m *= 2.0;       /* m in [0.5, 2), e even */
        e--;
    }
    y = (m + 1.0) * 0.5;
    for (i = 0; i < 6; i++)
        y = (y + m / y) * 0.5;
    return ldexp(y, e / 2);
}

double hypot(double x, double y)
{
    double a, b, t;

    if (m_isinf(x) || m_isinf(y))
        return m_inf();
    a = fabs(x);
    b = fabs(y);
    if (a < b) {
        t = a;
        a = b;
        b = t;
    }
    if (a == 0.0)
        return 0.0;
    t = b / a;
    return a * sqrt(1.0 + t * t);
}
