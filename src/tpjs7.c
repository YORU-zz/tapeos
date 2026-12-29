/* tpjs7.c - Tiny PocketJS arithmetic and
 * additive parsing, split from tpjs2.c for
 * CC's per-file relocation cap (B37). */
#include "tpjs.h"
static char catbuf[120];
Val *arith(Val *a, Val *b, int op)
{
    int x;
    int y;
    static char ba[64];
    static char bb[64];
    x = to_int(a);
    y = to_int(b);
    if (op == '+' &&
        (a->t == T_STR || b->t == T_STR)) {
        val_str(a, ba, 64);
        val_str(b, bb, 64);
        s_cpy(catbuf, ba);
        s_ncpy(&catbuf[s_len(catbuf)], bb,
               120 - s_len(catbuf));
        return mk(T_STR, 0,
                  pool_str(catbuf, s_len(catbuf)));
    }
    if (a->t == T_FLOAT || b->t == T_FLOAT ||
        op == '/') {
        int xm;
        int ym;
        xm = to_milli(a);
        ym = to_milli(b);
        if (op == '+')
            return mkfloat(xm + ym);
        if (op == '-')
            return mkfloat(xm - ym);
        if (op == '*')
            return mkfloat(xm * ym / 1000);
        if (op == '/') {
            if (ym == 0) {
                seterr("division by zero");
                return mkint(0);
            }
            return mkfloat(xm * 1000 / ym);
        }
        if (op == '%') {
            if (ym == 0) {
                seterr("division by zero");
                return mkint(0);
            }
            return mkfloat(xm % ym);
        }
    }
    if (op == '+')
        return mkint(x + y);
    if (op == '-')
        return mkint(x - y);
    if (op == '*')
        return mkint(x * y);
    if (op == '%') {
        if (y == 0) {
            seterr("division by zero");
            return mkint(0);
        }
        return mkint(x % y);
    }
    return mkint(0);
}
static Val *parse_mul(void)
{
    Val *a;
    Val *b;
    int op;
    a = parse_unary();
    for (;;) {
        skip_ws();
        if ((ep[0] == '/' && ep[1] == '*') ||
            (ep[0] == '/' && ep[1] == '/'))
            return a;
        if (*ep == '*' || *ep == '/' ||
            *ep == '%') {
            op = *ep;
            ep++;
            {
                Val ac;
                ac = *a;
                b = parse_unary();
                a = arith(&ac, b, op);
            }
        } else
            return a;
    }
}
Val *parse_add(void)
{
    Val *a;
    Val *b;
    int op;
    a = parse_mul();
    for (;;) {
        skip_ws();
        if ((*ep == '+' && ep[1] != '+' &&
             ep[1] != '=') ||
            (*ep == '-' && ep[1] != '-' &&
             ep[1] != '=')) {
            op = *ep;
            ep++;
            {
                Val ac;
                ac = *a;
                b = parse_mul();
                a = arith(&ac, b, op);
            }
        } else
            return a;
    }
}
int val_eq(Val *a, Val *b, int strict)
{
    if (strict && a->t != b->t) {
        if ((a->t == T_INT && b->t == T_BOOL) ||
            (a->t == T_BOOL && b->t == T_INT))
            return to_int(a) == to_int(b);
        return 0;
    }
    if (a->t == T_STR && b->t == T_STR)
        return s_eq(a->s, b->s);
    if (a->t == T_ARR && b->t == T_ARR)
        return a->n == b->n;
    if (a->t == T_OBJ && b->t == T_OBJ)
        return a->n == b->n;
    if ((a->t == T_INT || a->t == T_FLOAT ||
         a->t == T_BOOL) &&
        (b->t == T_INT || b->t == T_FLOAT ||
         b->t == T_BOOL))
        return to_milli(a) == to_milli(b);
    if ((a->t == T_UNDEF || a->t == T_NULL) &&
        (b->t == T_UNDEF || b->t == T_NULL))
        return strict ? a->t == b->t : 1;
    return to_int(a) == to_int(b);
}
