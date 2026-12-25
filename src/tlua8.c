/* tlua8.c - Tiny Lua arithmetic/args/exprlist */
#include "tlua.h"

Val *tl_arith(Val *a, Val *b, int op)
{
    Val r;
    int x;
    int y;
    int ok1;
    int ok2;
    int i;
    r.t = T_INT;
    r.s = "";
    r.n = 0;
    x = to_int(a, &ok1);
    y = to_int(b, &ok2);
    if (!ok1 || !ok2) {
        seterr("attempt to perform arithmetic on a non-number value");
        return mk(r.t, r.n, r.s);
    }
    if (op == '+') r.n = x + y;
    else if (op == '-') r.n = x - y;
    else if (op == '*') r.n = x * y;
    else if (op == '/') {
        if (y == 0) seterr("division by zero");
        else r.n = x / y;
    } else if (op == 'F') { /* floored // */
        if (y == 0) seterr("division by zero");
        else {
            r.n = x / y;
            if ((x % y != 0) && ((x < 0) != (y < 0)))
                r.n--;
        }
    } else if (op == '%') { /* floored mod */
        if (y == 0) seterr("division by zero");
        else {
            r.n = x % y;
            if (r.n != 0 && ((r.n < 0) != (y < 0)))
                r.n += y;
        }
    } else if (op == '^') {
        if (y < 0) {
            r.n = 0; /* no float: documented */
        } else {
            r.n = 1;
            for (i = 0; i < y; i++)
                r.n = r.n * x;
        }
    } else if (op == '&') r.n = x & y;
    else if (op == '|') r.n = x | y;
    else if (op == 'X') r.n = x ^ y;
    else if (op == 'L') r.n = y >= 16 ? 0 : x << y;
    else if (op == 'R') r.n = y >= 16 ? (x < 0 ? -1 : 0) : x >> y;
    return mk(r.t, r.n, r.s);
}
Val *tl_concat(Val *a, Val *b)
{
    char ba[96];
    char bb[96];
    char out[192];
    Val r;
    int i;
    int j;
    if ((a->t != T_STR && a->t != T_INT) ||
        (b->t != T_STR && b->t != T_INT)) {
        seterr("attempt to concatenate a non-string value");
        r.t = T_STR;
        r.n = 0;
        r.s = "";
        return mk(r.t, r.n, r.s);
    }
    val_str(a, ba, 96);
    val_str(b, bb, 96);
    j = 0;
    for (i = 0; ba[i] && j < 190; i++) {
        out[j] = ba[i];
        j++;
    }
    for (i = 0; bb[i] && j < 190; i++) {
        out[j] = bb[i];
        j++;
    }
    out[j] = 0;
    r.t = T_STR;
    r.n = 0;
    r.s = pool_str(out, j);
    return mk(r.t, r.n, r.s);
}
int parse_args(Val *args, int max)
{
    int n;
    skip_ws();
    if (*ep == '"' || *ep == '\'' ||
        (ep[0] == '[' && ep[1] == '[')) {
        args[0].t = T_STR;
        args[0].n = 0;
        args[0].s = tl_parse_string();
        return 1;
    }
    if (*ep == '{') {
        Val v;
        v = *parse_expr();
        args[0] = v;
        return 1;
    }
    if (!eat_ch('(')) {
        seterr("expected call arguments");
        return 0;
    }
    skip_ws();
    if (eat_ch(')'))
        return 0;
    n = parse_exprlist(args, max);
    if (!eat_ch(')'))
        seterr("expected ) in call");
    return n;
}
int parse_exprlist(Val *out, int max)
{
    int n;
    int i;
    n = 0;
    for (;;) {
        Val v;
        expr_call = 0;
        v = *parse_expr();
        skip_ws();
        if (*ep == ',') {
            ep++;
            if (n < max) {
                out[n] = v;
                n++;
            }
            continue;
        }
        /* last expression: expand call/vararg */
        if (expr_call && mn > 0) {
            for (i = 0; i < mn && n < max; i++) {
                out[n] = mvals[i];
                n++;
            }
        } else if (expr_call && mn == 0) {
            /* zero values: contributes none */
        } else if (n < max) {
            out[n] = v;
            n++;
        }
        return n;
    }
}
