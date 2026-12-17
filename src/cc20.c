/* cc20.c - CC: fold_const, seek_tok, emit_sbc_hl_de, binop_uns, ,
   binop_tail, fbig_zero, fbig_from32, fbig_mul10add, ,
   fbig_div10, fbig_bitlen, fbig_bit, fbits_round, dec_to_float */
#include "cc.h"

/* defined in other TUs (or below) */
int is_ptr(int t);
int is_intkind(int t);
int is_unsigned(int t);
void emit(int b);
void emit_call_name(char *name);
void next_tok(void);
void set_result(int type);
void emit_ld_de_imm(int v);
int const_truncate(int v, int t);
void emit_binop_int(int op, int uns);
int is_compare(int op);

int fold_const(int op, int lt, int rt, int a, int b,
    int *result, int *rtype)
{
    int uns;
    int v;
    uns = is_unsigned(lt) || is_unsigned(rt);
    if (is_ptr(lt) && is_intkind(rt) &&
        (op == '+' || op == '-')) {
        v = op == '+' ?
            a + b * ty_size[ty_base[lt]] :
            a - b * ty_size[ty_base[lt]];
        *rtype = lt;
        *result = const_truncate(v, 3);
        return 1;
    }
    if (is_intkind(lt) && is_ptr(rt) && op == '+') {
        *rtype = rt;
        *result = const_truncate(
            a * ty_size[ty_base[rt]] + b, 3);
        return 1;
    }
    if (!is_intkind(lt) || !is_intkind(rt))
        return 0;
    a = const_truncate(a, uns ? 7 : 3);
    b = const_truncate(b, uns ? 7 : 3);
    if (op == '+') v = a + b;
    else if (op == '-') v = a - b;
    else if (op == '*') v = a * b;
    else if (op == '/') {
        if (b == 0) return 0;
        v = a / b;
    } else if (op == '%') {
        if (b == 0) return 0;
        v = a % b;
    } else if (op == TK_SHL) v = a << (b & 15);
    else if (op == TK_SHR) v = a >> (b & 15);
    else if (op == '&') v = a & b;
    else if (op == '|') v = a | b;
    else if (op == '^') v = a ^ b;
    else if (op == TK_EQ) v = a == b;
    else if (op == TK_NE) v = a != b;
    else if (op == '<') v = a < b;
    else if (op == TK_LE) v = a <= b;
    else if (op == '>') v = a > b;
    else if (op == TK_GE) v = a >= b;
    else return 0;
    *rtype = is_compare(op) ? 3 : (uns ? 7 : 3);
    *result = const_truncate(v, *rtype);
    return 1;
}

void seek_tok(int pos, int line)
{
    pp_pos = pos;
    cur_line = line;
    next_tok();
}

void emit_sbc_hl_de(void)
{
    emit(0xB7);
    emit(0xED);
    emit(0x52);
}

int binop_uns(int lt, int rt)
{
    return is_unsigned(lt) || is_unsigned(rt) ||
        is_ptr(lt) || is_ptr(rt);
}

/* HL = left, DE = right (already scaled for pointer
   arithmetic); emit the operation and set result */
int binop_tail(int op, int lt, int rt, int uns)
{
    if (is_ptr(lt) && is_intkind(rt) &&
        (op == '+' || op == '-')) {
        if (op == '+')
            emit(0x19);
        else
            emit_sbc_hl_de();
        set_result(lt);
        return e_type;
    }
    if (is_intkind(lt) && is_ptr(rt) && op == '+') {
        emit(0x19);
        set_result(rt);
        return e_type;
    }
    if (is_ptr(lt) && is_ptr(rt) && op == '-') {
        emit_sbc_hl_de();
        if (ty_size[ty_base[lt]] > 1) {
            emit_ld_de_imm(ty_size[ty_base[lt]]);
            emit_call_name("__div");
        }
        set_result(3);
        return e_type;
    }
    emit_binop_int(op, uns);
    set_result(is_compare(op) ? 3 :
        (is_ptr(lt) ? lt : (uns ? 7 : 3)));
    return e_type;
}

/* ---- numeric literals, including float ----
   Decimal float literal conversion, called by
   scan_number in cc11.c; bits land in
   num_lo/num_hi.
   The conversion is integer-only with 16-bit limbs
   so the host and on-machine compilers agree bit
   for bit.  Up to 25 significant digits are kept
   exactly (further digits only feed a sticky bit),
   so literals of at most 25 significant digits are
   correctly rounded; overflow
   gives the inf pattern, underflow rounds through
   the subnormals to zero. */


void fbig_zero(int *b)
{
    int i;
    i = 0;
    while (i < 40) {
        b[i] = 0;
        i++;
    }
}

void fbig_from32(int *b, int lo, int hi)
{
    fbig_zero(b);
    b[0] = lo & 255;
    b[1] = (lo >> 8) & 255;
    b[2] = hi & 255;
    b[3] = (hi >> 8) & 255;
}

/* b = b * 10 + d */
void fbig_mul10add(int *b, int d)
{
    int i;
    int t;
    int carry;
    carry = d;
    i = 0;
    while (i < 40) {
        t = b[i] * 10 + carry;
        b[i] = t & 255;
        carry = t / 256;
        i++;
    }
}

/* b = b / 10, returns the remainder */
int fbig_div10(int *b)
{
    int i;
    int t;
    int rem;
    rem = 0;
    i = 39;
    while (i >= 0) {
        t = rem * 256 + b[i];
        b[i] = t / 10;
        rem = t % 10;
        i--;
    }
    return rem;
}

int fbig_bitlen(int *b)
{
    int i;
    int v;
    int n;
    i = 39;
    while (i >= 0 && b[i] == 0)
        i--;
    if (i < 0)
        return 0;
    v = b[i];
    n = i * 8;
    while (v > 0) {
        n++;
        v = v / 2;
    }
    return n;
}

int fbig_bit(int *b, int i)
{
    if (i < 0 || i >= 320)
        return 0;
    return (b[i / 8] >> (i % 8)) & 1;
}

/* Round the positive value b * 2^k (plus an
   infinitesimal sticky tail when sticky is set) to
   IEEE754 single bits in num_lo/num_hi.  The sign
   bit is the caller's business. */
void fbits_round(int *b, int k, int sticky)
{
    int bl;
    int e;
    int shift;
    int siglo;
    int sighi;
    int guard;
    int st;
    int i;
    bl = fbig_bitlen(b);
    if (bl == 0) {
        num_lo = 0;
        num_hi = 0;
        return;
    }
    e = bl - 1 + k;
    if (e > 127) {
        num_lo = 0;
        num_hi = 32640;        /* inf, 0x7f80 */
        return;
    }
    /* significand bits to keep: 24 for normals,
       fewer for subnormals (down to 0 or below at
       the round-to-zero boundary) */
    if (e >= -126)
        shift = bl - 24;
    else
        shift = bl - (e + 150);
    siglo = 0;
    sighi = 0;
    i = 0;
    while (i < 24) {
        if (fbig_bit(b, shift + i)) {
            if (i < 16)
                siglo = siglo | (1 << i);
            else
                sighi = sighi | (1 << (i - 16));
        }
        i++;
    }
    guard = fbig_bit(b, shift - 1);
    st = sticky;
    i = 0;
    while (i < shift - 1) {
        if (fbig_bit(b, i))
            st = 1;
        i++;
    }
    if (guard && (st || (siglo & 1))) {
        siglo = (siglo + 1) & 65535;
        if (siglo == 0)
            sighi++;
    }
    if (e >= -126) {
        if (sighi >= 256) {
            sighi = 128;
            siglo = 0;
            e++;
            if (e > 127) {
                num_lo = 0;
                num_hi = 32640;
                return;
            }
        }
        num_hi = ((e + 127) << 7) + sighi - 128;
    } else {
        /* sighi is 0..128; 128 is the smallest
           normal, reached by rounding up */
        num_hi = sighi;
    }
    num_lo = siglo;
}

/* decimal literal text (no sign) to float bits */
void dec_to_float(char *s)
{
    int b[40];
    int i;
    int c;
    int seen_dot;
    int nfrac;
    int started;
    int m;
    int nkept;
    int sticky;
    int exp10;
    int expsign;
    int e10;
    int e_approx;
    i = 0;
    seen_dot = 0;
    nfrac = 0;
    started = 0;
    m = 0;
    nkept = 0;
    sticky = 0;
    exp10 = 0;
    fbig_zero(b);
    while (s[i]) {
        c = s[i] & 255;
        if (c == '.') {
            seen_dot = 1;
        } else if (c == 'e' || c == 'E') {
            expsign = 1;
            i++;
            if (s[i] == '+' || s[i] == '-') {
                if (s[i] == '-')
                    expsign = -1;
                i++;
            }
            while (s[i] >= '0' && s[i] <= '9') {
                if (exp10 <= 900)
                    exp10 = exp10 * 10 + s[i] - '0';
                i++;
            }
            exp10 = exp10 * expsign;
            break;
        } else if (c >= '0' && c <= '9') {
            if (seen_dot)
                nfrac++;
            if (started || c != '0') {
                started = 1;
                m++;
                if (nkept < 25) {
                    fbig_mul10add(b, c - '0');
                    nkept++;
                } else if (c != '0') {
                    sticky = 1;
                }
            }
        }
        i++;
    }
    if (m == 0) {
        num_lo = 0;
        num_hi = 0;
        return;
    }
    /* value = D * 10^e10, D the kept digits */
    e10 = exp10 - nfrac + (m - nkept);
    e_approx = e10 + nkept - 1;
    if (e_approx > 38) {
        num_lo = 0;
        num_hi = 32640;
        return;
    }
    if (e_approx < -46) {
        num_lo = 0;
        num_hi = 0;
        return;
    }
    if (e10 >= 0) {
        while (e10 > 0) {
            fbig_mul10add(b, 0);
            e10--;
        }
        fbits_round(b, 0, sticky);
    } else {
        /* scale up by 2^192, then divide out the
           decimal exponent; remainders are sticky */
        i = 39;
        while (i >= 24) {
            b[i] = b[i - 24];
            i--;
        }
        while (i >= 0) {
            b[i] = 0;
            i--;
        }
        while (e10 < 0) {
            if (fbig_div10(b))
                sticky = 1;
            e10++;
        }
        fbits_round(b, -192, sticky);
    }
}

