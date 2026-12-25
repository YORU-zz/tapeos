/* tlua6.c - Tiny Lua primary/suffix/precedence */
#include "tlua.h"

static Val *parse_primary(void)
{
    Val r;
    char name[NAMELEN];
    skip_ws();
    lv.kind = 0;
    expr_call = 0;
    if (eat_kw("nil"))
        return mknil();
    if (eat_kw("true"))
        return mkbool(1);
    if (eat_kw("false"))
        return mkbool(0);
    if (eat_kw("function")) {
        Val f;
        f = *parse_function_tail();
        expr_call = 0;
        return mk(f.t, f.n, f.s);
    }
    if (ep[0] == '.' && ep[1] == '.' && ep[2] == '.') {
        int i;
        ep += 3;
        mn = van;
        for (i = 0; i < van && i < MAXARGS; i++)
            mvals[i] = vastack[vabase + i];
        expr_call = 1;
        if (van > 0)
            return mk(mvals[0].t, mvals[0].n, mvals[0].s);
        return mknil();
    }
    if (*ep == '"' || *ep == '\'' ||
        (ep[0] == '[' && ep[1] == '[')) {
        r.t = T_STR;
        r.n = 0;
        r.s = tl_parse_string();
        return mk(r.t, r.n, r.s);
    }
    if (*ep >= '0' && *ep <= '9') {
        r.t = T_INT;
        r.n = tl_parse_number();
        r.s = "";
        return mk(r.t, r.n, r.s);
    }
    if (*ep == '{') {
        Val t;
        t = *tl_table_ctor();
        expr_call = 0;
        return mk(t.t, t.n, t.s);
    }
    if (*ep == '(') {
        ep++;
        r = *parse_expr();
        if (!eat_ch(')'))
            seterr("expected )");
        lv.kind = 0;
        expr_call = 0;
        return mk(r.t, r.n, r.s);
    }
    if (is_name_start(*ep & 255)) {
        read_name(name);
        if (is_keyword(name)) {
            seterr("unexpected keyword in expression");
            return mknil();
        }
        lv.kind = 1;
        s_ncpy(lv.name, name, NAMELEN);
        return get_var(name);
    }
    seterr("unexpected character in expression");
    if (*ep)
        ep++;
    return mknil();
}
Val *parse_suffixed(void)
{
    Val v;
    v = *parse_primary();
    for (;;) {
        skip_ws();
        if (*ep == '.' && ep[1] != '.') {
            char name[NAMELEN];
            Val k;
            Val obj;
            ep++;
            read_name(name);
            obj = v;
            k.t = T_STR;
            k.n = 0;
            k.s = pool_cstr(name);
            v = *table_get(&obj, &k);
            lv.kind = 2;
            lv.tab = obj;
            lv.key = k;
            expr_call = 0;
            continue;
        }
        if (*ep == '[' && ep[1] != '[') {
            Val k;
            Val obj;
            ep++;
            k = *parse_expr();
            if (!eat_ch(']'))
                seterr("expected ]");
            obj = v;
            v = *table_get(&obj, &k);
            lv.kind = 2;
            lv.tab = obj;
            lv.key = k;
            expr_call = 0;
            continue;
        }
        if (*ep == ':') {
            char name[NAMELEN];
            Val k;
            Val obj;
            Val f;
            Val args[MAXARGS];
            int n;
            ep++;
            read_name(name);
            obj = v;
            k.t = T_STR;
            k.n = 0;
            k.s = pool_cstr(name);
            f = *table_get(&obj, &k);
            args[0] = obj;
            n = parse_args(&args[1], MAXARGS - 1);
            v = *call_value(&f, args, n + 1);
            lv.kind = 0;
            expr_call = 1;
            continue;
        }
        if (*ep == '(' || *ep == '"' || *ep == '\'' ||
            *ep == '{' ||
            (ep[0] == '[' && ep[1] == '[')) {
            Val f;
            Val args[MAXARGS];
            int n;
            f = v;
            n = parse_args(args, MAXARGS);
            v = *call_value(&f, args, n);
            lv.kind = 0;
            expr_call = 1;
            continue;
        }
        break;
    }
    return mk(v.t, v.n, v.s);
}
static Val *parse_unary(void)
{
    Val v;
    skip_ws();
    if (eat_kw("not")) {
        v = *parse_unary();
        expr_call = 0;
        return mkbool(!truthy(&v));
    }
    if (*ep == '-' && ep[1] != '-') {
        int ok;
        ep++;
        v = *parse_unary();
        expr_call = 0;
        return mkint(-to_int(&v, &ok));
    }
    if (*ep == '#') {
        ep++;
        v = *parse_unary();
        expr_call = 0;
        if (v.t == T_STR)
            return mkint(s_len(v.s));
        if (v.t == T_TABLE)
            return mkint(table_border(v.n));
        seterr("attempt to get length of a non-table value");
        return mkint(0);
    }
    if (*ep == '~' && ep[1] != '=') {
        int ok;
        ep++;
        v = *parse_unary();
        expr_call = 0;
        return mkint(~to_int(&v, &ok));
    }
    {
        Val a;
        Val b;
        a = *parse_suffixed();
        skip_ws();
        if (*ep == '^') {
            ep++;
            b = *parse_unary();
            a = *tl_arith(&a, &b, '^');
            expr_call = 0;
        }
        return mk(a.t, a.n, a.s);
    }
}
static int str_cmp(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return (a[i] & 255) - (b[i] & 255);
}
/* Pratt parser: one frame per precedence
 * climb instead of one frame per level, so
 * Lua recursion fits the overlay stack.
 * Precedence: or1 and2 cmp3 |4 ~5 &6
 * shift7 concat8 add9 mul10, unary and pow are
 * handled in parse_unary. */
static int peek_op(int *prec)
{
    skip_ws();
    if (peek_kw("or")) { *prec = 1; return 'o'; }
    if (peek_kw("and")) { *prec = 2; return 'a'; }
    if (ep[0] == '=' && ep[1] == '=') {
        *prec = 3; return 1;
    }
    if (ep[0] == '~' && ep[1] == '=') {
        *prec = 3; return 2;
    }
    if (ep[0] == '<' && ep[1] == '=') {
        *prec = 3; return 3;
    }
    if (ep[0] == '>' && ep[1] == '=') {
        *prec = 3; return 4;
    }
    if (ep[0] == '<' && ep[1] == '<') {
        *prec = 7; return 'L';
    }
    if (ep[0] == '>' && ep[1] == '>') {
        *prec = 7; return 'R';
    }
    if (*ep == '<') { *prec = 3; return 5; }
    if (*ep == '>') { *prec = 3; return 6; }
    if (*ep == '|') { *prec = 4; return '|'; }
    if (*ep == '~') { *prec = 5; return 'X'; }
    if (*ep == '&') { *prec = 6; return '&'; }
    if (ep[0] == '.' && ep[1] == '.' &&
        ep[2] != '.') {
        *prec = 8; return 'C';
    }
    if (*ep == '+') { *prec = 9; return '+'; }
    if (*ep == '-' && ep[1] != '-') {
        *prec = 9; return '-';
    }
    if (ep[0] == '/' && ep[1] == '/') {
        *prec = 10; return 'F';
    }
    if (*ep == '*' || *ep == '/' || *ep == '%') {
        *prec = 10; return *ep;
    }
    *prec = 0;
    return 0;
}
static Val *parse_binary(int minp)
{
    Val a;
    a = *parse_unary();
    for (;;) {
        int prec;
        int op;
        Val b;
        op = peek_op(&prec);
        if (!op || prec < minp)
            break;
        if (op == 'o' || op == 'a') {
            eat_kw(op == 'o' ? "or" : "and");
            if ((op == 'o') == truthy(&a)) {
                skip_expr();
            } else {
                a = *parse_binary(prec + 1);
            }
            expr_call = 0;
            continue;
        }
        if (op >= 1 && op <= 6) {
            int r;
            ep += (op == 5 || op == 6) ? 1 : 2;
            b = *parse_binary(prec + 1);
            r = 0;
            if (op == 1)
                r = val_eq(&a, &b);
            else if (op == 2)
                r = !val_eq(&a, &b);
            else if (a.t == T_INT && b.t == T_INT) {
                if (op == 3) r = a.n <= b.n;
                else if (op == 4) r = a.n >= b.n;
                else if (op == 5) r = a.n < b.n;
                else r = a.n > b.n;
            } else if (a.t == T_STR && b.t == T_STR) {
                int c;
                c = str_cmp(a.s, b.s);
                if (op == 3) r = c <= 0;
                else if (op == 4) r = c >= 0;
                else if (op == 5) r = c < 0;
                else r = c > 0;
            } else {
                seterr("attempt to compare incompatible values");
            }
            a = *mkbool(r);
            expr_call = 0;
            continue;
        }
        ep += (op == 'L' || op == 'R' ||
               op == 'C' || op == 'F') ? 2 : 1;
        b = *parse_binary(op == 'C' ? prec : prec + 1);
        if (op == 'C')
            a = *tl_concat(&a, &b);
        else
            a = *tl_arith(&a, &b, op);
        expr_call = 0;
    }
    return mk(a.t, a.n, a.s);
}
Val *parse_expr(void)
{
    return parse_binary(1);
}
