#include "tperl.h"
Val *num_binop(int op, Val *a, Val *b)
{
    /* op: + - * / % ** << >> & | ^ */
    int milli = (a && (a->flg & 1)) ||
                (b && (b->flg & 1));
    long x = a ? a->num : 0;
    long y = b ? b->num : 0;
    long r = 0;
    if (op == '+' || op == '-') {
        if (milli) {
            x = v_milli(a); y = v_milli(b);
            return vmilli(op == '+' ? x + y : x - y);
        }
        return vnum(op == '+' ? x + y : x - y);
    }
    if (op == '*') {
        if (milli) {
            long xm = v_milli(a), ym = v_milli(b);
            /* (xm/1000)*(ym/1000) in milli:
             * split to avoid overflow */
            long xh = xm / 1000, xl = xm % 1000;
            long yh = ym / 1000, yl = ym % 1000;
            r = xh * yh * 1000 + xh * yl +
                xl * yh + (xl * yl) / 1000;
            return vmilli(r);
        }
        return vnum(x * y);
    }
    if (op == '/') {
        long xm = v_milli(a), ym = v_milli(b);
        if (ym == 0) {
            die_msg("Illegal division by zero");
            return vnum(0);
        }
        /* result milli = xm*1000/ym; split */
        {
            long q = xm / ym;
            long rem = xm % ym;
            r = q * 1000 + (rem * 1000) / ym;
        }
        return vmilli(r);
    }
    if (op == '%') {
        if (y == 0) {
            die_msg("Illegal modulus zero");
            return vnum(0);
        }
        if (milli) { x = v_milli(a) / 1000;
                     y = v_milli(b) / 1000; }
        r = x % y;
        if (r != 0 && ((r < 0) != (y < 0))) r += y;
        return vnum(r);
    }
    if (op == 'P') { /* ** */
        long e = milli ? v_milli(b) / 1000 : y;
        long base = x;
        r = 1;
        if (e < 0) {
            /* fractional result via milli */
            long d = 1;
            while (e++ < 0) d *= base;
            if (d == 0) return vnum(0);
            return vmilli(1000 / d);
        }
        while (e-- > 0) r *= base;
        if (a && (a->flg & 1)) {
            /* milli base: recompute */
            long xm = v_milli(a);
            long acc = 1000;
            long ee = milli ? v_milli(b) / 1000 : y;
            while (ee-- > 0) {
                long xh = acc / 1000, xl = acc % 1000;
                long yh = xm / 1000, yl = xm % 1000;
                acc = xh * yh * 1000 + xh * yl +
                      xl * yh + (xl * yl) / 1000;
            }
            return vmilli(acc);
        }
        return vnum(r);
    }
    if (milli) { x = v_milli(a) / 1000;
                 y = v_milli(b) / 1000; }
    switch (op) {
    case 'L': r = x << y; break;
    case 'R': r = x >> y; break;
    case '&': r = x & y; break;
    case '|': r = x | y; break;
    case '^': r = x ^ y; break;
    }
    return vnum(r);
}

int str_cmp_val(Val *a, Val *b)
{
    int i, n;
    char *x = a ? a->s : "";
    char *y = b ? b->s : "";
    int xl = a ? a->len : 0;
    int yl = b ? b->len : 0;
    n = xl < yl ? xl : yl;
    for (i = 0; i < n; i++) {
        if (x[i] != y[i])
            return (unsigned char)x[i] <
                   (unsigned char)y[i] ? -1 : 1;
    }
    if (xl == yl) return 0;
    return xl < yl ? -1 : 1;
}

void skip_expr(void)
{
    int depth = 0;
    skip();
    for (;;) {
        int c = (unsigned char)*p;
        if (!c) return;
        if (depth == 0 &&
            (c == ';' || c == ',' || c == ')' ||
             c == ']' || c == '}'))
            return;
        if (c == '\'' || c == '"' || c == '`') {
            int len;
            char *s;
            p++;
            s = read_delimited(c, &len);
            hfree(s);
            continue;
        }
        if (c == '(' || c == '[' || c == '{') {
            depth++;
            p++;
            continue;
        }
        if (c == ')' || c == ']' || c == '}') {
            depth--;
            p++;
            continue;
        }
        if (c == '#') {
            while (*p && *p != '\n') p++;
            continue;
        }
        /* regex literal after =~ etc: if we see
         * /.../ at depth 0 following an operator
         * it is hard to tell from division;
         * treat / as regex when previous token
         * was an operator-ish char */
        p++;
    }
}

