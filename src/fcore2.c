/* fcore2.c - __ftoa, the exact decimal formatter
 * behind printf %f/%e/%g (MATHLIB.A member
 * FCORE2.OBJ; split from fcore.c because one TU
 * would exceed CC's relocation table).  See
 * fcore.c for the float representation and the
 * rounding semantics.  Integer operations only,
 * no float arithmetic, no external references. */

#define FC_SIGN (((unsigned long)0x8000) << 16)
#define FC_ABS ((((unsigned long)0x7fff) << 16) | (unsigned long)0xffff)
#define FC_INF  (((unsigned long)0x7f80) << 16)
#define FC_NAN  (((unsigned long)0x7fc0) << 16)
#define FC_UMAX ((((unsigned long)0xffff) << 16) | (unsigned long)0xffff)
#define FC_MLO 67108864L
#define FC_MHI 134217728L
static void fc_emit(char *tmp, int *pos, int c)
{
    if (*pos < 62)
        tmp[(*pos)++] = (char)c;
}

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


/* ---- __ftoa: exact decimal formatting ---- */

/* Exact decimal digits of the value being
 * formatted, most significant first, values 0..9.
 * Static: __ftoa is not reentrant (printf does
 * not nest it).  128 digits cover the smallest
 * subnormal's exact expansion (about 111). */
static char fc_dig[128];


/* Round the digit string to keep significant
 * digits (keep >= 1), ties to even.  Returns the
 * new digit count; *dec_exp is adjusted if the
 * rounding carries out of the top digit. */
static int fc_round(int nd, int keep, int *dec_exp)
{
    int i, rest, up;

    if (keep >= nd)
        return nd;
    rest = 0;
    for (i = keep + 1; i < nd; i++)
        if (fc_dig[i] != 0)
            rest = 1;
    up = 0;
    if (fc_dig[keep] > 5)
        up = 1;
    else if (fc_dig[keep] == 5 &&
             (rest || (fc_dig[keep - 1] & 1)))
        up = 1;
    if (up) {
        i = keep - 1;
        for (;;) {
            fc_dig[i] = (char)(fc_dig[i] + 1);
            if (fc_dig[i] < 10)
                break;
            fc_dig[i] = 0;
            if (i == 0) {
                fc_dig[0] = 1;
                *dec_exp = *dec_exp + 1;
                break;
            }
            i--;
        }
    }
    return keep;
}

/* Append %f-style body (no sign): digits with
 * dec_exp digits before the point (dec_exp <= 0
 * means 0.00ddd), prec digits after it.  If trim,
 * drop trailing fraction zeros and a bare dot. */
static int fc_fmt_f(char *tmp, int pos, int nd,
                    int dec_exp, int prec, int trim)
{
    int i, dotpos;

    if (dec_exp <= 0) {
        fc_emit(tmp, &pos, '0');
    } else {
        for (i = 0; i < dec_exp; i++)
            fc_emit(tmp, &pos, '0' + (i < nd ? fc_dig[i] : 0));
    }
    dotpos = -1;
    if (prec > 0) {
        dotpos = pos;
        fc_emit(tmp, &pos, '.');
        for (i = 0; i < prec; i++) {
            int idx;
            idx = dec_exp + i;
            fc_emit(tmp, &pos, '0' + ((idx >= 0 && idx < nd) ? fc_dig[idx] : 0));
        }
    }
    if (trim && dotpos >= 0) {
        while (pos > dotpos + 1 && tmp[pos - 1] == '0')
            pos--;
        if (pos == dotpos + 1)
            pos = dotpos;
    }
    return pos;
}

/* Append %e-style body (no sign). */
static int fc_fmt_e(char *tmp, int pos, int nd,
                    int dec_exp, int prec, int upper,
                    int trim)
{
    int i, exp, dotpos;

    fc_emit(tmp, &pos, '0' + fc_dig[0]);
    dotpos = -1;
    if (prec > 0) {
        dotpos = pos;
        fc_emit(tmp, &pos, '.');
        for (i = 1; i <= prec; i++)
            fc_emit(tmp, &pos, '0' + (i < nd ? fc_dig[i] : 0));
    }
    if (trim && dotpos >= 0) {
        while (pos > dotpos + 1 && tmp[pos - 1] == '0')
            pos--;
        if (pos == dotpos + 1)
            pos = dotpos;
    }
    fc_emit(tmp, &pos, upper ? 'E' : 'e');
    exp = dec_exp - 1;
    if (exp < 0) {
        fc_emit(tmp, &pos, '-');
        exp = -exp;
    } else {
        fc_emit(tmp, &pos, '+');
    }
    fc_emit(tmp, &pos, '0' + exp / 10);
    fc_emit(tmp, &pos, '0' + exp % 10);
    return pos;
}

int __ftoa(unsigned long bits, char *buf, int prec,
           int mode)
{
    char tmp[64];
    int pos, i, nd, dec_exp, sign, kind, e, upper;
    int keep, x;
    unsigned long m, mant;
    long k;
    int carry, v, reps;

    if (prec < 0)
        prec = 6;
    if (prec > 30)
        prec = 30;
    upper = (mode == 'E' || mode == 'G' || mode == 'F');
    kind = fc_unpack(bits, &sign, &e, &m);
    pos = 0;
    if (kind == 3 || kind == 2) {
        if (sign)
            fc_emit(tmp, &pos, '-');
        if (kind == 3) {
            fc_emit(tmp, &pos, upper ? 'N' : 'n');
            fc_emit(tmp, &pos, upper ? 'A' : 'a');
            fc_emit(tmp, &pos, upper ? 'N' : 'n');
        } else {
            fc_emit(tmp, &pos, upper ? 'I' : 'i');
            fc_emit(tmp, &pos, upper ? 'N' : 'n');
            fc_emit(tmp, &pos, upper ? 'F' : 'f');
        }
    } else {
        if (kind == 0) {
            fc_dig[0] = 0;
            nd = 1;
            dec_exp = 1;
        } else {
            /* value = mant * 2^k exactly */
            if (((bits >> 23) & (unsigned long)255) == 0) {
                mant = bits & (unsigned long)8388607L;
                k = -149L;
            } else {
                mant = (bits & (unsigned long)8388607L) |
                       (unsigned long)8388608L;
                k = (long)e - 23L;
            }
            /* decimal digits of mant, little-endian */
            nd = 0;
            while (mant > 0) {
                fc_dig[nd++] =
                    (char)(mant % (unsigned long)10);
                mant /= (unsigned long)10;
            }
            if (k > 0) {
                /* integer mant * 2^k */
                reps = (int)k;
                while (reps-- > 0) {
                    carry = 0;
                    for (i = 0; i < nd; i++) {
                        v = fc_dig[i] * 2 + carry;
                        fc_dig[i] = (char)(v % 10);
                        carry = v / 10;
                    }
                    if (carry)
                        fc_dig[nd++] = (char)carry;
                }
                dec_exp = nd;
            } else {
                /* mant * 5^(-k), point shifted by k:
                   value = digits * 10^k */
                reps = (int)(-k);
                while (reps-- > 0) {
                    carry = 0;
                    for (i = 0; i < nd; i++) {
                        v = fc_dig[i] * 5 + carry;
                        fc_dig[i] = (char)(v % 10);
                        carry = v / 10;
                    }
                    if (carry)
                        fc_dig[nd++] = (char)carry;
                }
                dec_exp = nd + (int)k;
            }
            /* reverse to most-significant first */
            for (i = 0; i < nd / 2; i++) {
                char t;
                t = fc_dig[i];
                fc_dig[i] = fc_dig[nd - 1 - i];
                fc_dig[nd - 1 - i] = t;
            }
            while (nd > 1 && fc_dig[nd - 1] == 0)
                nd--;
        }
        if (sign)
            fc_emit(tmp, &pos, '-');
        if (mode == 'e' || mode == 'E') {
            nd = fc_round(nd, prec + 1, &dec_exp);
            pos = fc_fmt_e(tmp, pos, nd, dec_exp, prec,
                           upper, 0);
        } else if (mode == 'g' || mode == 'G') {
            if (prec == 0)
                prec = 1;
            nd = fc_round(nd, prec, &dec_exp);
            x = dec_exp - 1;
            if (prec > x && x >= -4)
                pos = fc_fmt_f(tmp, pos, nd, dec_exp,
                               prec - 1 - x, 1);
            else
                pos = fc_fmt_e(tmp, pos, nd, dec_exp,
                               prec - 1, upper, 1);
        } else {
            /* 'f'/'F', and anything else */
            keep = dec_exp + prec;
            if (keep < 0) {
                fc_dig[0] = 0;
                nd = 1;
                dec_exp = 1;
            } else if (keep == 0) {
                /* value in [0.1, 1) of the last
                   place: rounds to 1 ulp or to 0
                   (tie goes to 0, the even choice) */
                int rest;
                rest = 0;
                for (i = 1; i < nd; i++)
                    if (fc_dig[i] != 0)
                        rest = 1;
                if (fc_dig[0] > 5 ||
                    (fc_dig[0] == 5 && rest)) {
                    fc_dig[0] = 1;
                    nd = 1;
                    dec_exp = 1 - prec;
                } else {
                    fc_dig[0] = 0;
                    nd = 1;
                    dec_exp = 1;
                }
            } else {
                nd = fc_round(nd, keep, &dec_exp);
            }
            pos = fc_fmt_f(tmp, pos, nd, dec_exp, prec, 0);
        }
    }
    if (pos > 39)
        pos = 39;
    for (i = 0; i < pos; i++)
        buf[i] = tmp[i];
    buf[pos] = 0;
    return pos;
}
