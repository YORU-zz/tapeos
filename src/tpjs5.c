/* tpjs5.c - Tiny PocketJS expressions 2 */
#include "tpjs.h"
static Val *parse_rel(void)
{
    Val *a;
    Val *b;
    int r;
    a = parse_add();
    for (;;) {
        if (eat("<=")) {
            b = parse_add();
            r = to_int(a) <= to_int(b);
        } else if (eat(">=")) {
            b = parse_add();
            r = to_int(a) >= to_int(b);
        } else if (eat("<")) {
            b = parse_add();
            if (a->t == T_STR && b->t == T_STR)
                r = strcmp_(a->s, b->s) < 0;
            else
                r = to_int(a) < to_int(b);
        } else if (eat(">")) {
            b = parse_add();
            if (a->t == T_STR && b->t == T_STR)
                r = strcmp_(a->s, b->s) > 0;
            else
                r = to_int(a) > to_int(b);
        } else
            return a;
        a = mk(T_BOOL, r, "");
    }
}
static Val *parse_eq(void)
{
    Val *a;
    Val *b;
    int r;
    a = parse_rel();
    for (;;) {
        if (eat("===")) {
            b = parse_rel();
            r = val_eq(a, b, 1);
        } else if (eat("!==")) {
            b = parse_rel();
            r = !val_eq(a, b, 1);
        } else if (eat("==")) {
            b = parse_rel();
            r = val_eq(a, b, 0);
        } else if (eat("!=")) {
            b = parse_rel();
            r = !val_eq(a, b, 0);
        } else
            return a;
        a = mk(T_BOOL, r, "");
    }
}
static Val *parse_and(void)
{
    Val *a;
    Val *b;
    a = parse_eq();
    while (eat("&&")) {
        b = parse_eq();
        a = truthy(a) ? mk(b->t, b->n, b->s)
                      : mk(a->t, a->n, a->s);
    }
    return a;
}
static Val *parse_or(void)
{
    Val *a;
    Val *b;
    a = parse_and();
    while (eat("||")) {
        b = parse_and();
        a = truthy(a) ? mk(a->t, a->n, a->s)
                      : mk(b->t, b->n, b->s);
    }
    return a;
}
static Val *parse_ternary(void)
{
    Val *c;
    Val *a;
    Val *b;
    c = parse_or();
    if (eat("?")) {
        a = parse_assign();
        eat(":");
        b = parse_assign();
        return truthy(c) ? mk(a->t, a->n, a->s)
                         : mk(b->t, b->n, b->s);
    }
    return c;
}
Val *parse_assign(void)
{
    char name[NAMELEN];
    char *save;
    Val *v;
    Val *idx;
    Val *cur;
    int op;
    skip_ws();
    save = ep;
    if (is_name_start(*ep & 255)) {
        read_name(name);
        skip_ws();
        /* array element assignment */
        if (*ep == '[') {
            char *save2;
            save2 = ep;
            ep++;
            idx = parse_assign();
            if (eat("]")) {
                skip_ws();
                if ((*ep == '=' && ep[1] != '=') ||
                    peek_tok("+=") ||
                    peek_tok("-=")) {
                    op = 0;
                    if (eat("+="))
                        op = '+';
                    else if (eat("-="))
                        op = '-';
                    else
                        eat("=");
                    cur = get_var(name);
                    v = parse_assign();
                    if (cur->t == T_ARR) {
                        int i;
                        i = to_int(idx);
                        if (i >= 0 &&
                            i < MAXITEM) {
                            if (op)
                                v = arith(
                                  &aitems[cur->n][i],
                                  v, op);
                            aitems[cur->n][i] = *v;
                            if (i >= alen[cur->n])
                                alen[cur->n] = i + 1;
                        }
                    }
                    return mk(v->t, v->n, v->s);
                }
            }
            ep = save;
        } else if ((*ep == '=' && ep[1] != '=') ||
                   peek_tok("+=") || peek_tok("-=") ||
                   peek_tok("*=") || peek_tok("/=") ||
                   peek_tok("%=")) {
            op = 0;
            if (eat("+="))
                op = '+';
            else if (eat("-="))
                op = '-';
            else if (eat("*="))
                op = '*';
            else if (eat("/="))
                op = '/';
            else if (eat("%="))
                op = '%';
            else
                eat("=");
            v = parse_assign();
            if (op) {
                cur = get_var(name);
                v = arith(cur, v, op);
            }
            set_var(name, v);
            return mk(v->t, v->n, v->s);
        } else
            ep = save;
    }
    return parse_ternary();
}
Val *parse_expr(void)
{
    return parse_assign();
}
