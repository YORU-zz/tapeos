/* math2.c - CC math library, part 2 (see math.h).
 * sin/cos/tan/asin/acos/atan/atan2.
 *
 * Trig arguments are reduced modulo pi/2 (with a
 * three-chunk split of pi/2) to [-pi/4, pi/4]
 * plus a quadrant, then a Taylor polynomial
 * finishes.
 * For |x| > 10000 an exact fmod by the float
 * nearest 2*pi runs first; the phase error then
 * grows with |x| (the argument itself has long
 * stopped pinning the phase down), but the
 * result stays in range.  asin/acos go through
 * atan/atan2 and sqrt from math.c.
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

static int m_isinf(double x)
{
    union fbits v;
    v.d = x;
    return ((v.u >> 23) & (unsigned long)255) == 255 &&
           (v.u & (unsigned long)8388607L) == 0;
}

/* Taylor, |r| <= pi/4 after reduction (the
 * polynomials are in fact good to pi/2). */
static double sin_poly(double r)
{
    double r2;
    r2 = r * r;
    return r * (1.0 + r2 * (-0.16666666666666666 +
               r2 * (0.008333333333333333 +
               r2 * (-0.0001984126984126984 +
               r2 * (0.0000027557319223985893 +
               r2 * (-0.000000025052108385441718))))));
}

static double cos_poly(double r)
{
    double r2;
    r2 = r * r;
    return 1.0 + r2 * (-0.5 +
           r2 * (0.041666666666666664 +
           r2 * (-0.001388888888888889 +
           r2 * (0.000024801587301587302 +
           r2 * (-0.0000002755731922398589 +
           r2 * 0.00000000208767569878681)))));
}

/* x = k*(pi/2) + r, r in [-pi/4, pi/4];
 * *quad = k mod 4.  Caller has excluded nan/inf
 * and reduced |x| to at most about 10000. */
static void reduce_pio2(double x, double *r, int *quad)
{
    long k;
    int q;

    k = (long)(x * 0.63661977236758134308 +
               (x >= 0.0 ? 0.5 : -0.5));
    /* pi/2 in three 12-bit chunks: k times each
       chunk is exact (or nearly), so the phase
       error stays around 1e-8 even for x in the
       thousands, where a single k*(pi/2) product
       would round at the spacing of x itself */
    *r = x - (double)k * 1.57080078125;
    *r = *r - (double)k * (-0.00000441074371337890625);
    *r = *r - (double)k * (-4.371395334601402e-08);
    q = (int)(k % 4L);
    if (q < 0)
        q += 4;
    *quad = q;
}

static double trig_arg(double x)
{
    if (fabs(x) > 10000.0)
        x = fmod(x, 6.28318530717958647692);
    return x;
}

double sin(double x)
{
    double r;
    int q;

    if (x != x || m_isinf(x))
        return m_nan();
    reduce_pio2(trig_arg(x), &r, &q);
    if (q == 0)
        return sin_poly(r);
    if (q == 1)
        return cos_poly(r);
    if (q == 2)
        return -sin_poly(r);
    return -cos_poly(r);
}

double cos(double x)
{
    double r;
    int q;

    if (x != x || m_isinf(x))
        return m_nan();
    reduce_pio2(trig_arg(x), &r, &q);
    if (q == 0)
        return cos_poly(r);
    if (q == 1)
        return -sin_poly(r);
    if (q == 2)
        return -cos_poly(r);
    return sin_poly(r);
}

double tan(double x)
{
    double r, s, c;
    int q;

    if (x != x || m_isinf(x))
        return m_nan();
    reduce_pio2(trig_arg(x), &r, &q);
    if (q == 0) {
        s = sin_poly(r);
        c = cos_poly(r);
    } else if (q == 1) {
        s = cos_poly(r);
        c = -sin_poly(r);
    } else if (q == 2) {
        s = -sin_poly(r);
        c = -cos_poly(r);
    } else {
        s = -cos_poly(r);
        c = sin_poly(r);
    }
    return s / c;
}

double atan(double x)
{
    double x2;

    if (x != x)
        return x;
    if (x < 0.0)
        return -atan(-x);
    if (x > 1.0)
        return 1.57079632679489661923 - atan(1.0 / x);
    if (x > 0.5) {
        /* shift by pi/6: argument drops to
           at most tan(pi/12) = 0.268 in magnitude.
           (The threshold must stay well above
           0.268, or atan(1) would transform to
           exactly the threshold and recurse
           forever.) */
        return 0.52359877559829887308 +
               atan((x - 0.57735026918962576451) /
                    (1.0 + 0.57735026918962576451 * x));
    }
    x2 = x * x;
    return x * (1.0 + x2 * (-0.333333333333333333 +
               x2 * (0.2 +
               x2 * (-0.142857142857142857 +
               x2 * (0.111111111111111111 +
               x2 * (-0.090909090909090909 +
               x2 * (0.076923076923076923 +
               x2 * (-0.066666666666666666))))))));
}

double atan2(double y, double x)
{
    if (x != x || y != y)
        return m_nan();
    if (m_isinf(y) && m_isinf(x)) {
        if (x > 0.0)
            return y > 0.0 ? 0.78539816339744830962
                           : -0.78539816339744830962;
        return y > 0.0 ? 2.35619449019234492885
                       : -2.35619449019234492885;
    }
    if (m_isinf(y))
        return y > 0.0 ? 1.57079632679489661923
                       : -1.57079632679489661923;
    if (m_isinf(x)) {
        if (x > 0.0)
            return y < 0.0 ? -0.0 : 0.0;
        return y < 0.0 ? -3.14159265358979323846
                       : 3.14159265358979323846;
    }
    if (y == 0.0)
        return x < 0.0 ? 3.14159265358979323846 : 0.0;
    if (x == 0.0)
        return y > 0.0 ? 1.57079632679489661923
                       : -1.57079632679489661923;
    if (x > 0.0)
        return atan(y / x);
    if (y > 0.0)
        return atan(y / x) + 3.14159265358979323846;
    return atan(y / x) - 3.14159265358979323846;
}

double asin(double x)
{
    if (x != x || x > 1.0 || x < -1.0)
        return m_nan();
    if (x == 1.0)
        return 1.57079632679489661923;
    if (x == -1.0)
        return -1.57079632679489661923;
    return atan(x / sqrt(1.0 - x * x));
}

double acos(double x)
{
    if (x != x || x > 1.0 || x < -1.0)
        return m_nan();
    return atan2(sqrt(1.0 - x * x), x);
}
