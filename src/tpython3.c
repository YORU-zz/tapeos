/* tpython3.c - Tiny Python operators */
#include "tpython.h"
Val *parse_power(void)
{
    Val v;
    v = *parse_postfix();
    skip_ws();
    if (ep[0] == '*' && ep[1] == '*') {
        int e;
        int r;
        int i;
        ep += 2;
        { Val tv; tv = *parse_power(); e = to_int(&tv); }
        r = 1;
        for (i = 0; i < e; i++)
            r *= to_int(&v);
        if (e < 0)
            r = 0;
        return mkint(r);
    }
    return vcopy(&v);
}
Val *parse_unary(void)
{
    skip_ws();
    if (*ep == '-') {
        ep++;
        { Val tv; tv = *parse_unary(); return mkint(-to_int(&tv)); }
    }
    if (*ep == '+') {
        ep++;
        { Val tv; tv = *parse_unary(); return mkint(to_int(&tv)); }
    }
    return parse_power();
}
int floor_div(int a, int b)
{
    int q;
    q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0)))
        q--;
    return q;
}
Val *arith(Val *a, Val *b, int op)
{
    int i;
    int li;
    static char buf[120];
    if (op == '+' && a->t == T_STR &&
        b->t == T_STR) {
        s_ncpy(buf, a->s, 120);
        s_ncpy(&buf[s_len(buf)], b->s,
               120 - s_len(buf));
        return mk(T_STR, 0,
                  pool_str(buf, s_len(buf)));
    }
    if (op == '+' && a->t == T_LIST &&
        b->t == T_LIST) {
        li = new_list();
        for (i = 0; i < llen[a->n] &&
             llen[li] < MAXITEM; i++)
            litems[li][llen[li]++] = litems[a->n][i];
        for (i = 0; i < llen[b->n] &&
             llen[li] < MAXITEM; i++)
            litems[li][llen[li]++] = litems[b->n][i];
        return mk(T_LIST, li, NULL);
    }
    if (op == '*' &&
        ((a->t == T_STR && b->t != T_STR) ||
         (b->t == T_STR && a->t != T_STR))) {
        char *s;
        int cnt;
        s = a->t == T_STR ? a->s : b->s;
        cnt = a->t == T_STR ? to_int(b) : to_int(a);
        buf[0] = 0;
        for (i = 0; i < cnt; i++)
            s_ncpy(&buf[s_len(buf)], s,
                   120 - s_len(buf));
        return mk(T_STR, 0,
                  pool_str(buf, s_len(buf)));
    }
    if (op == '*' && a->t == T_LIST) {
        int cnt;
        int j;
        cnt = to_int(b);
        li = new_list();
        for (j = 0; j < cnt; j++)
            for (i = 0; i < llen[a->n] &&
                 llen[li] < MAXITEM; i++)
                litems[li][llen[li]++] =
                    litems[a->n][i];
        return mk(T_LIST, li, NULL);
    }
    if (op == '+')
        return mkint(to_int(a) + to_int(b));
    if (op == '-')
        return mkint(to_int(a) - to_int(b));
    if (op == '*')
        return mkint(to_int(a) * to_int(b));
    if (op == '/') {
        if (to_int(b) == 0) {
            seterr("division by zero");
            return mkint(0);
        }
        return mkint(floor_div(to_int(a),
                               to_int(b)));
    }
    if (op == '%') {
        int x;
        int y;
        x = to_int(a);
        y = to_int(b);
        if (y == 0) {
            seterr("modulo by zero");
            return mkint(0);
        }
        x = x - floor_div(x, y) * y;
        return mkint(x);
    }
    seterr("bad operator");
    return mknone();
}
Val *parse_term(void)
{
    Val v;
    v = *parse_unary();
    for (;;) {
        int op;
        skip_ws();
        if (ep[0] == '/' && ep[1] == '/') {
            ep += 2;
            { Val r; r = *parse_unary(); v = *arith(&v, &r, '/'); }
            continue;
        }
        op = *ep;
        if (op != '*' && op != '/' && op != '%')
            return vcopy(&v);
        if (op == '*' && ep[1] == '*')
            return vcopy(&v);
        ep++;
        { Val r; r = *parse_unary(); v = *arith(&v, &r, op); }
    }
}
Val *parse_add(void)
{
    Val v;
    v = *parse_term();
    for (;;) {
        int op;
        skip_ws();
        op = *ep;
        if (op != '+' && op != '-')
            return vcopy(&v);
        ep++;
        { Val r; r = *parse_term(); v = *arith(&v, &r, op); }
    }
}
int val_eq(Val *a, Val *b)
{
    int i;
    if (a->t == T_BOOL)
        
    if (b->t == T_BOOL)
        
    if (a->t != b->t &&
        !((a->t == T_BOOL || a->t == T_INT) &&
          (b->t == T_BOOL || b->t == T_INT)))
        return 0;
    if (a->t == T_STR)
        return s_eq(a->s, b->s);
    if (a->t == T_LIST) {
        if (llen[a->n] != llen[b->n])
            return 0;
        for (i = 0; i < llen[a->n]; i++)
            if (!val_eq(&litems[a->n][i], &litems[b->n][i]))
                return 0;
        return 1;
    }
    if (a->t == T_NONE)
        return 1;
    return a->n == b->n;
}
Val *parse_cmp(void)
{
    Val v;
    v = *parse_add();
    for (;;) {
        Val r;
        int res;
        skip_ws();
        if (ep[0] == '=' && ep[1] == '=') {
            ep += 2;
            r = *parse_add();
            res = val_eq(&v, &r);
        } else if (ep[0] == '!' && ep[1] == '=') {
            ep += 2;
            r = *parse_add();
            res = !val_eq(&v, &r);
        } else if (ep[0] == '<' && ep[1] == '=') {
            ep += 2;
            r = *parse_add();
            res = v.t == T_STR ?
                strcmp_(v.s, r.s) <= 0 :
                to_int(&v) <= to_int(&r);
        } else if (ep[0] == '>' && ep[1] == '=') {
            ep += 2;
            r = *parse_add();
            res = v.t == T_STR ?
                strcmp_(v.s, r.s) >= 0 :
                to_int(&v) >= to_int(&r);
        } else if (*ep == '<') {
            ep++;
            r = *parse_add();
            res = v.t == T_STR ?
                strcmp_(v.s, r.s) < 0 :
                to_int(&v) < to_int(&r);
        } else if (*ep == '>') {
            ep++;
            r = *parse_add();
            res = v.t == T_STR ?
                strcmp_(v.s, r.s) > 0 :
                to_int(&v) > to_int(&r);
        } else if (peek_kw("not")) {
            char *save;
            save = ep;
            match("not");
            if (match("in")) {
                r = *parse_add();
                res = !contains(&r, &v);
            } else {
                ep = save;
                return vcopy(&v);
            }
        } else if (match("in")) {
            r = *parse_add();
            res = contains(&r, &v);
        } else
            return vcopy(&v);
        v = *mk(T_BOOL, res, NULL);
    }
}
Val *parse_not(void)
{
    if (match("not")) {
        Val v;
        v = *parse_not();
        return mk(T_BOOL, !truthy(&v), NULL);
    }
    return parse_cmp();
}
Val *parse_and(void)
{
    Val v;
    v = *parse_not();
    while (match("and")) {
        Val r;
        r = *parse_not();
        v = truthy(&v) ? r : v;
    }
    return vcopy(&v);
}
Val *parse_expr(void)
{
    Val v;
    v = *parse_and();
    while (match("or")) {
        Val r;
        r = *parse_and();
        v = truthy(&v) ? v : r;
    }
    return vcopy(&v);
}

/* ---- statements ---- */
