/* fcore.c - CC floating point core (MATHLIB.A).
 *
 * CC float and double are both IEEE 754 single
 * precision (32 bit, passed/returned in DE:HL like
 * long).  The compiler lowers every float operation
 * and conversion to a call to one of the symbols in
 * this file, passing the operands as unsigned long
 * bit patterns; float literals call __fconst with
 * the literal's bit pattern.  Binary operators use
 * the compiler's stack order: it pushes the LEFT
 * operand first and the right operand second, so
 * in C parameter order a binary helper receives
 * (right, left) and computes left <op> right.
 * (Add/mul are symmetric; sub/div/comparisons
 * swap back inside.)  These symbols are compiler
 * ABI, not a C API: do not call them directly.
 *
 * This file deliberately uses NO float arithmetic
 * (that would recurse into itself): everything is
 * done with 32-bit integer operations, so CC itself
 * can compile it and a host C compiler can test it
 * against host float bit patterns.
 *
 * Semantics:
 *  - round to nearest, ties to even, for add/sub/
 *    mul/div and int->float conversions.
 *  - gradual underflow: subnormal results are
 *    produced (no flush to zero), and subnormal
 *    inputs are read at full value.
 *  - inf/nan propagate in the usual IEEE way;
 *    any operation on a nan yields a (quiet) nan,
 *    x/0 is a signed inf for x != 0, 0/0 is nan,
 *    inf-inf and inf*0 are nan.  Comparisons with
 *    nan are all false except __fne.
 *  - float->int conversions truncate toward zero
 *    and SATURATE out of range (CC int is 16 bit:
 *    __ftoi saturates to 32767/-32768, __ftou to
 *    65535, __ftol to the 32-bit long limits,
 *    __ftoul to 4294967295).  A negative value
 *    converts to 0 for the unsigned targets.
 *    Nan converts to 0.  (C leaves all of these
 *    undefined; saturation is the documented
 *    TapeOS choice.)
 *  - __ftoa formats for printf %f/%e/%g (and the
 *    uppercase %E/%G/%F): it expands the exact
 *    decimal value of the binary float, so the
 *    rounding at the requested precision is exact
 *    (ties to even).  prec < 0 means 6, prec is
 *    clamped to 30, and the result is truncated
 *    to 39 characters so a 40-byte caller buffer
 *    (plus NUL) is always enough.
 *
 * Internal representation: a finite nonzero value
 * is unpacked to sign, exponent e (value is
 * mantissa * 2^e with mantissa in [1,2)) and m, the
 * mantissa scaled by 2^26, i.e. m in [2^26, 2^27)
 * with the low 3 bits as guard bits.  Operations
 * produce (sign, e, m, sticky) where the true
 * magnitude is (m + delta) * 2^(e-26), 0 <= delta
 * < 1, and sticky says delta != 0.  That is enough
 * to round correctly: the only ambiguous case is
 * m mod 8 == 4, which sticky decides.  (When the
 * result needs shifting left by 3 or more in
 * fc_pack -- heavy cancellation -- the operands
 * were so close that no alignment bits were lost,
 * so sticky is 0 and the value is exact.)
 */

#define FC_SIGN (((unsigned long)0x8000) << 16)
#define FC_ABS ((((unsigned long)0x7fff) << 16) | (unsigned long)0xffff)
#define FC_INF  (((unsigned long)0x7f80) << 16)
#define FC_NAN  (((unsigned long)0x7fc0) << 16)
#define FC_UMAX ((((unsigned long)0xffff) << 16) | (unsigned long)0xffff)

/* m bounds: 2^26 and 2^27 */
#define FC_MLO 67108864L
#define FC_MHI 134217728L

static unsigned long fc_zero(int sign)
{
    return sign ? FC_SIGN : (unsigned long)0;
}

static unsigned long fc_inf(int sign)
{
    return (sign ? FC_SIGN : (unsigned long)0) | FC_INF;
}

/* Round (m + delta) * 2^(e-26) to a float pattern.
 * m is normally in [2^26, 2^27) but may be smaller
 * (cancellation, small integers) or larger (big
 * integers); sticky says 0 < delta < 1. */
static unsigned long fc_pack(int sign, int e,
                             unsigned long m, int sticky)
{
    unsigned long keep;
    unsigned long g;
    int shift;

    if (m == 0)
        return fc_zero(sign);
    while (m >= (unsigned long)FC_MHI) {
        if (m & (unsigned long)1)
            sticky = 1;
        m >>= 1;
        e++;
    }
    while (m < (unsigned long)FC_MLO) {
        m <<= 1;
        e--;
    }
    if (e > 127)
        return fc_inf(sign);
    if (e < -126) {
        /* subnormal (or zero) result: shift right
           into place, collecting sticky */
        shift = -126 - e;
        if (shift >= 32) {
            sticky = 1;
            m = 0;
        } else {
            if (shift > 0 &&
                (m & ((((unsigned long)1) << shift) -
                      (unsigned long)1)) != 0)
                sticky = 1;
            m >>= shift;
        }
        e = -126;
    }
    /* round to a multiple of 8 (drop the guard bits) */
    keep = m >> 3;
    g = m & (unsigned long)7;
    if (g > 4 ||
        (g == 4 && (sticky || (keep & (unsigned long)1))))
        keep++;
    m = keep << 3;
    if (m == 0)
        return fc_zero(sign);
    if (m >= (unsigned long)FC_MHI) {
        m >>= 1;
        e++;
    }
    if (e > 127)
        return fc_inf(sign);
    if (m < (unsigned long)FC_MLO) {
        /* subnormal: exponent field 0 */
        return (sign ? FC_SIGN : (unsigned long)0) |
               (m >> 3);
    }
    return (sign ? FC_SIGN : (unsigned long)0) |
           (((unsigned long)(e + 127)) << 23) |
           ((m >> 3) & (unsigned long)8388607L);
}

/* Unpack.  Returns 0 zero, 1 finite nonzero,
 * 2 inf, 3 nan.  *sign is always set; *e and *m
 * (see header) only for kind 1. */
static int fc_unpack(unsigned long b, int *sign,
                     int *e, unsigned long *m)
{
    int ef;
    unsigned long fr;

    *sign = (int)((b >> 31) & (unsigned long)1);
    ef = (int)((b >> 23) & (unsigned long)255);
    fr = b & (unsigned long)8388607L;
    if (ef == 255)
        return fr ? 3 : 2;
    if (ef == 0) {
        if (fr == 0)
            return 0;
        *e = -126;
        *m = fr << 3;
        while (*m < (unsigned long)FC_MLO) {
            *m <<= 1;
            *e = *e - 1;
        }
        return 1;
    }
    *e = ef - 127;
    *m = (fr | (unsigned long)8388608L) << 3;
    return 1;
}

/* ---- literal constructor ---- */

unsigned long __fconst(unsigned long bits)
{
    return bits;
}

/* ---- add / subtract ---- */

static unsigned long fc_addsub(unsigned long a,
                               unsigned long b, int sub)
{
    int ka, kb, sa, sb, sign;
    int ea, eb, diff;
    unsigned long ma, mb, m;
    unsigned long maga, magb, big, small;
    int sticky;

    ka = fc_unpack(a, &sa, &ea, &ma);
    kb = fc_unpack(b, &sb, &eb, &mb);
    sb = sb ^ sub;
    if (ka == 3 || kb == 3)
        return FC_NAN;
    if (ka == 2 || kb == 2) {
        if (ka == 2 && kb == 2 && sa != sb)
            return FC_NAN;
        return fc_inf(ka == 2 ? sa : sb);
    }
    if (ka == 0 && kb == 0)
        return fc_zero(sa == sb ? sa : 0);
    if (ka == 0)
        return (sb ? FC_SIGN : (unsigned long)0) |
               (b & FC_ABS);
    if (kb == 0)
        return a;
    /* both finite nonzero: order by magnitude */
    maga = a & FC_ABS;
    magb = b & FC_ABS;
    if (maga >= magb) {
        big = ma; ea = ea; sign = sa;
        small = mb; diff = ea - eb;
    } else {
        big = mb; sign = sb;
        small = ma; diff = eb - ea;
        ea = eb;
    }
    sticky = 0;
    if (diff >= 32) {
        sticky = 1;
        small = 0;
    } else if (diff > 0) {
        if ((small &
             ((((unsigned long)1) << diff) -
              (unsigned long)1)) != 0)
            sticky = 1;
        small >>= diff;
    }
    if (sa == sb) {
        m = big + small;
    } else {
        m = big - small;
        if (m == 0)
            return fc_zero(0);  /* exact cancellation */
        if (sticky) {
            /* true value is m - delta; rewrite as
               (m-1) + (1-delta) so sticky stays a
               positive fraction.  m >= 2 here:
               sticky needs diff >= 4 (m_small is a
               multiple of 8), and then big - small
               is far from 0. */
            m = m - 1;
        }
    }
    return fc_pack(sign, ea, m, sticky);
}

unsigned long __fadd(unsigned long a, unsigned long b)
{
    return fc_addsub(a, b, 0);
}

unsigned long __fsub(unsigned long r, unsigned long l)
{
    return fc_addsub(l, r, 1);
}

/* ---- multiply ---- */

unsigned long __fmul(unsigned long a, unsigned long b)
{
    int ka, kb, sa, sb, ea, eb, e;
    unsigned long ma, mb, m;
    unsigned long a0, a1, b0, b1;
    unsigned long c0, c1, c2, c3, carry;
    int sticky;

    ka = fc_unpack(a, &sa, &ea, &ma);
    kb = fc_unpack(b, &sb, &eb, &mb);
    if (ka == 3 || kb == 3)
        return FC_NAN;
    if (ka == 2 || kb == 2) {
        if (ka == 0 || kb == 0)
            return FC_NAN;
        return fc_inf(sa ^ sb);
    }
    if (ka == 0 || kb == 0)
        return fc_zero(sa ^ sb);
    /* 24-bit mantissas (m is a multiple of 8);
       exact 48-bit product in base-4096 limbs so
       no 64-bit type and no 32-bit overflow */
    ma >>= 3;
    mb >>= 3;
    a0 = ma & (unsigned long)4095;
    a1 = ma >> 12;
    b0 = mb & (unsigned long)4095;
    b1 = mb >> 12;
    c0 = a0 * b0;
    c1 = a0 * b1 + a1 * b0;
    c2 = a1 * b1;
    c3 = 0;
    carry = c0 >> 12; c0 &= (unsigned long)4095;
    c1 += carry;
    carry = c1 >> 12; c1 &= (unsigned long)4095;
    c2 += carry;
    carry = c2 >> 12; c2 &= (unsigned long)4095;
    c3 += carry;
    /* product P = c3 c2 c1 c0 (12 bits each), in
       [2^46, 2^48); value = P * 2^(ea+eb-46) */
    e = ea + eb;
    if (c3 >= 2048) {
        /* P >= 2^47: m = P >> 21, exponent up 1 */
        m = (c3 << 15) | (c2 << 3) | (c1 >> 9);
        sticky = ((c1 & (unsigned long)511) != 0) ||
                 (c0 != 0);
        e++;
    } else {
        m = (c3 << 16) | (c2 << 4) | (c1 >> 8);
        sticky = ((c1 & (unsigned long)255) != 0) ||
                 (c0 != 0);
    }
    return fc_pack(sa ^ sb, e, m, sticky);
}

/* ---- divide ---- */

unsigned long __fdiv(unsigned long b, unsigned long a)
{
    int ka, kb, sa, sb, ea, eb, e, i, bit;
    unsigned long ma, mb, q, r, m;
    int sticky;

    ka = fc_unpack(a, &sa, &ea, &ma);
    kb = fc_unpack(b, &sb, &eb, &mb);
    if (ka == 3 || kb == 3)
        return FC_NAN;
    if (ka == 2 && kb == 2)
        return FC_NAN;
    if (ka == 2)
        return fc_inf(sa ^ sb);
    if (kb == 2)
        return fc_zero(sa ^ sb);
    if (ka == 0 && kb == 0)
        return FC_NAN;
    if (ka == 0)
        return fc_zero(sa ^ sb);
    if (kb == 0)
        return fc_inf(sa ^ sb);
    ma >>= 3;
    mb >>= 3;
    /* q = floor(ma * 2^27 / mb) by long division;
       numerator bits are ma's 24 bits then 27
       zeros.  q is in (2^26, 2^28). */
    q = 0;
    r = 0;
    for (i = 50; i >= 0; i--) {
        bit = 0;
        if (i >= 27)
            bit = (int)((ma >> (i - 27)) &
                        (unsigned long)1);
        r = (r << 1) | (unsigned long)bit;
        q <<= 1;
        if (r >= mb) {
            r -= mb;
            q |= (unsigned long)1;
        }
    }
    sticky = (r != 0);
    if (q >= (unsigned long)FC_MHI) {
        if (q & (unsigned long)1)
            sticky = 1;
        m = q >> 1;
        e = ea - eb;
    } else {
        m = q;
        e = ea - eb - 1;
    }
    return fc_pack(sa ^ sb, e, m, sticky);
}

/* ---- comparisons ---- */

/* -1 a<b, 0 equal, 1 a>b, 2 unordered (nan) */
static int fc_cmp(unsigned long a, unsigned long b)
{
    int ka, kb, sa, sb, ea, eb;
    unsigned long ma, mb, maga, magb;

    ka = fc_unpack(a, &sa, &ea, &ma);
    kb = fc_unpack(b, &sb, &eb, &mb);
    if (ka == 3 || kb == 3)
        return 2;
    if (ka == 0 && kb == 0)
        return 0;       /* +0 == -0 */
    if (sa != sb)
        return sa ? -1 : 1;
    maga = a & FC_ABS;
    magb = b & FC_ABS;
    if (maga == magb)
        return 0;
    if (sa)
        return maga > magb ? -1 : 1;
    return maga > magb ? 1 : -1;
}

int __feq(unsigned long a, unsigned long b)
{
    return fc_cmp(a, b) == 0;
}

int __fne(unsigned long a, unsigned long b)
{
    return fc_cmp(a, b) != 0;
}

int __flt(unsigned long r, unsigned long l)
{
    return fc_cmp(l, r) == -1;
}

int __fle(unsigned long r, unsigned long l)
{
    int c;
    c = fc_cmp(l, r);
    return c == -1 || c == 0;
}

int __fgt(unsigned long r, unsigned long l)
{
    return fc_cmp(l, r) == 1;
}

int __fge(unsigned long r, unsigned long l)
{
    int c;
    c = fc_cmp(l, r);
    return c == 1 || c == 0;
}

/* ---- int -> float ---- */

static unsigned long fc_from_mag(int sign,
                                 unsigned long mag)
{
    if (mag == 0)
        return fc_zero(0);
    /* value = mag = mag * 2^(26-26) */
    return fc_pack(sign, 26, mag, 0);
}

unsigned long __itof(int v)
{
    if (v < 0)
        return fc_from_mag(1, (unsigned long)(-(long)v));
    return fc_from_mag(0, (unsigned long)v);
}

unsigned long __utof(unsigned int v)
{
    return fc_from_mag(0, (unsigned long)v);
}

unsigned long __ltof(long v)
{
    if (v < 0)
        return fc_from_mag(1,
            (unsigned long)(-(v + 1)) + (unsigned long)1);
    return fc_from_mag(0, (unsigned long)v);
}

unsigned long __ultof(unsigned long v)
{
    return fc_from_mag(0, v);
}

/* ---- float -> int (truncate, saturate) ---- */

/* Magnitude truncated toward zero.  *huge is set
 * (and FC_UMAX returned) when the magnitude does
 * not fit in unsigned long, including inf.  Nan
 * gives sign 0, magnitude 0. */
static unsigned long fc_to_mag(unsigned long b,
                               int *sign, int *huge)
{
    int kind, e;
    unsigned long m;

    *huge = 0;
    kind = fc_unpack(b, sign, &e, &m);
    if (kind == 3) {
        *sign = 0;
        return 0;
    }
    if (kind == 2) {
        *huge = 1;
        return FC_UMAX;
    }
    if (kind == 0 || e < 0)
        return 0;
    if (e >= 32) {
        *huge = 1;
        return FC_UMAX;
    }
    if (e <= 26)
        return m >> (26 - e);
    /* e in 27..31, m < 2^27: shift <= 5, fits */
    return m << (e - 26);
}

int __ftoi(unsigned long b)
{
    int sign, huge;
    unsigned long mag;

    mag = fc_to_mag(b, &sign, &huge);
    if (!sign) {
        if (huge || mag > (unsigned long)32767L)
            return 32767;
        return (int)mag;
    }
    if (huge || mag > (unsigned long)32768L)
        return (int)(-32768L);
    return (int)(-(long)mag);
}

unsigned int __ftou(unsigned long b)
{
    int sign, huge;
    unsigned long mag;

    mag = fc_to_mag(b, &sign, &huge);
    if (sign)
        return 0;
    if (huge || mag > (unsigned long)65535L)
        return (unsigned int)65535L;
    return (unsigned int)mag;
}

long __ftol(unsigned long b)
{
    int sign, huge;
    unsigned long mag;

    mag = fc_to_mag(b, &sign, &huge);
    if (!sign) {
        if (huge || mag > (unsigned long)2147483647L)
            return 2147483647L;
        return (long)mag;
    }
    if (huge ||
        mag > (unsigned long)2147483647L + (unsigned long)1)
        return -2147483647L - 1L;
    if (mag > (unsigned long)2147483647L)
        return -2147483647L - 1L;
    return -(long)mag;
}

unsigned long __ftoul(unsigned long b)
{
    int sign, huge;
    unsigned long mag;

    mag = fc_to_mag(b, &sign, &huge);
    if (sign)
        return 0;
    return mag;
}

