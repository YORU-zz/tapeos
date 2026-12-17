/* math3.c - CC math library, part 3 (see math.h).
 * exp/log/log10/pow/sinh/cosh/tanh and atof.
 *
 * exp reduces by ln2 (three-chunk split) and
 * scales by a power of two; log uses frexp plus
 * the atanh
 * series.  pow with a small integer exponent is
 * exact binary exponentiation (so pow(x,2),
 * pow(2,10), pow(-2,3) are exact); other cases go
 * through exp(y*log(x)).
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

double exp(double x)
{
    long k;
    double r, y;

    if (x != x)
        return x;
    if (x > 88.72283905206835)
        return m_inf();
    if (x < -104.0)
        return 0.0;
    k = (long)(x * 1.44269504088896340736 +
               (x >= 0.0 ? 0.5 : -0.5));
    /* ln2 in three 12-bit chunks, as in math2.c:
       k times each chunk is exact (or nearly) */
    r = x - (double)k * 0.693115234375;
    r = r - (double)k * 0.000031948089599609375;
    r = r - (double)k * (-1.9063008949160576e-09);
    /* Taylor, |r| <= ln2/2 */
    y = 1.0 + r * (1.0 + r * (0.5 +
        r * (0.166666666666666666 +
        r * (0.041666666666666664 +
        r * (0.008333333333333333 +
        r * (0.001388888888888889 +
        r * (0.0001984126984126984 +
        r * 0.000024801587301587302)))))));
    return ldexp(y, (int)k);
}

double log(double x)
{
    double m, z, z2, s;
    int e;

    if (x != x)
        return x;
    if (x < 0.0)
        return m_nan();
    if (x == 0.0)
        return -m_inf();
    if (m_isinf(x))
        return x;
    m = frexp(x, &e);   /* m in [0.5, 1) */
    m *= 2.0;           /* m in [1, 2) */
    e--;
    if (m > 1.41421356237309504880) {
        m *= 0.5;       /* m in [0.707, 1.414] */
        e++;
    }
    /* log(m) = 2 * atanh(z), z = (m-1)/(m+1),
       |z| <= 0.172 */
    z = (m - 1.0) / (m + 1.0);
    z2 = z * z;
    s = z * (1.0 + z2 * (0.333333333333333333 +
            z2 * (0.2 +
            z2 * (0.142857142857142857 +
            z2 * (0.111111111111111111 +
            z2 * 0.090909090909090909)))));
    return (double)e * 0.693115234375 +
           (2.0 * s + (double)e * 0.000031948089599609375 +
            (double)e * (-1.9063008949160576e-09));
}

double log10(double x)
{
    return log(x) * 0.43429448190325182765;
}

double pow(double x, double y)
{
    long iy, n;
    int isint, neg;
    double result, base;

    if (y == 0.0)
        return 1.0;
    if (x == 1.0)
        return 1.0;
    if (x != x || y != y)
        return m_nan();
    if (x == 0.0)
        return y > 0.0 ? 0.0 : m_inf();
    iy = 0;
    isint = 1;
    if (fabs(y) < 2147483648.0) {
        iy = (long)y;
        isint = ((double)iy == y);
    }
    /* |y| >= 2^31 as a float is an even integer */
    if (x < 0.0 && !isint)
        return m_nan();
    if (isint && fabs(y) <= 10000.0) {
        n = iy < 0 ? -iy : iy;
        result = 1.0;
        base = x;
        while (n > 0) {
            if (n & 1L)
                result *= base;
            n >>= 1;
            if (n > 0)
                base *= base;
        }
        if (iy < 0)
            result = 1.0 / result;
        return result;
    }
    neg = (x < 0.0 && isint && (iy % 2L) != 0);
    result = exp(y * log(x < 0.0 ? -x : x));
    return neg ? -result : result;
}

double sinh(double x)
{
    double ax, x2, r;

    if (x != x || m_isinf(x))
        return x;
    ax = fabs(x);
    if (ax < 0.5) {
        x2 = x * x;
        return x * (1.0 + x2 * (0.166666666666666666 +
               x2 * (0.008333333333333333 +
               x2 * (0.0001984126984126984 +
               x2 * 0.0000027557319223985893))));
    }
    if (ax > 10.0) {
        /* exp(ax)/2, the exp(-ax) half is below
           1e-8 relative; avoids exp overflow for
           ax up to the true sinh limit ~89.4 */
        r = exp(ax - 0.69314718055994530942);
        return x < 0.0 ? -r : r;
    }
    return (exp(x) - exp(-x)) * 0.5;
}

double cosh(double x)
{
    double ax, x2;

    if (x != x)
        return x;
    if (m_isinf(x))
        return m_inf();
    ax = fabs(x);
    if (ax < 0.5) {
        x2 = x * x;
        return 1.0 + x2 * (0.5 +
               x2 * (0.041666666666666664 +
               x2 * (0.001388888888888889 +
               x2 * 0.000024801587301587302)));
    }
    if (ax > 10.0)
        return exp(ax - 0.69314718055994530942);
    return (exp(x) + exp(-x)) * 0.5;
}

double tanh(double x)
{
    double ax, x2, t, r;

    if (x != x)
        return x;
    if (m_isinf(x))
        return x > 0.0 ? 1.0 : -1.0;
    ax = fabs(x);
    if (ax > 10.0)
        return x < 0.0 ? -1.0 : 1.0;
    if (ax < 0.5) {
        x2 = x * x;
        return x * (1.0 + x2 * (-0.333333333333333333 +
               x2 * (0.133333333333333333 +
               x2 * (-0.053968253968253968 +
               x2 * 0.021869488536155203))));
    }
    t = exp(-2.0 * ax);
    r = (1.0 - t) / (1.0 + t);
    return x < 0.0 ? -r : r;
}

/* Decimal string to float: optional sign, digits
 * with optional point, optional e/E exponent;
 * also "inf"/"infinity"/"nan" (any case).  No
 * digits at all gives 0.  Up to 9 significant
 * digits are accumulated; the rest only adjust
 * the exponent, which is ample for single
 * precision.  Overflow gives a signed inf,
 * underflow a signed zero. */
double atof(char *s)
{
    int i, j, sign, sig, seen, esign, d;
    long exp10, eval;
    double val;

    i = 0;
    while (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' ||
           s[i] == '\r')
        i++;
    sign = 1;
    if (s[i] == '-') {
        sign = -1;
        i++;
    } else if (s[i] == '+') {
        i++;
    }
    if ((s[i] == 'i' || s[i] == 'I') &&
        (s[i + 1] == 'n' || s[i + 1] == 'N') &&
        (s[i + 2] == 'f' || s[i + 2] == 'F'))
        return sign < 0 ? -m_inf() : m_inf();
    if ((s[i] == 'n' || s[i] == 'N') &&
        (s[i + 1] == 'a' || s[i + 1] == 'A') &&
        (s[i + 2] == 'n' || s[i + 2] == 'N'))
        return m_nan();
    val = 0.0;
    exp10 = 0;
    sig = 0;
    seen = 0;
    while (s[i] >= '0' && s[i] <= '9') {
        seen = 1;
        d = s[i] - '0';
        if (sig < 9) {
            val = val * 10.0 + (double)d;
            if (val != 0.0)
                sig++;
        } else {
            exp10++;
        }
        i++;
    }
    if (s[i] == '.') {
        i++;
        while (s[i] >= '0' && s[i] <= '9') {
            seen = 1;
            d = s[i] - '0';
            if (sig < 9) {
                val = val * 10.0 + (double)d;
                exp10--;
                if (val != 0.0)
                    sig++;
            }
            i++;
        }
    }
    if (!seen)
        return 0.0;
    if (s[i] == 'e' || s[i] == 'E') {
        j = i + 1;
        esign = 1;
        if (s[j] == '-') {
            esign = -1;
            j++;
        } else if (s[j] == '+') {
            j++;
        }
        if (s[j] >= '0' && s[j] <= '9') {
            eval = 0;
            while (s[j] >= '0' && s[j] <= '9') {
                if (eval < 100000L)
                    eval = eval * 10L + (s[j] - '0');
                j++;
            }
            exp10 += esign * eval;
        }
    }
    if (val == 0.0)
        return sign < 0 ? -0.0 : 0.0;
    if (exp10 > 60L)
        return sign < 0 ? -m_inf() : m_inf();
    if (exp10 < -60L)
        return sign < 0 ? -0.0 : 0.0;
    /* Scale by tens.  Chunked powers of ten would
       round fewer times but can push a value just
       below the overflow threshold (the decimal
       for the largest float) over it; one decade
       at a time stays within about 1e-6 relative
       and lands that boundary case correctly. */
    while (exp10 > 0L) {
        val *= 10.0;
        exp10--;
    }
    while (exp10 < 0L) {
        val /= 10.0;
        exp10++;
    }
    return sign < 0 ? -val : val;
}
