/* tpjs2.c - Tiny PocketJS expressions */
#include "tpjs.h"

void skip_ws(void)
{
    for (;;) {
        while (*ep == ' ' || *ep == '\t' ||
               *ep == '\n' || *ep == '\r')
            ep++;
        if (ep[0] == '/' && ep[1] == '/') {
            while (*ep && *ep != '\n')
                ep++;
        } else if (ep[0] == '/' && ep[1] == '*') {
            ep += 2;
            while (*ep && !(ep[0] == '*' &&
                   ep[1] == '/'))
                ep++;
            if (*ep)
                ep += 2;
        } else
            return;
    }
}
int peek_tok(char *tok)
{
    int i;
    skip_ws();
    i = 0;
    while (tok[i]) {
        if (ep[i] != tok[i])
            return 0;
        i++;
    }
    if (is_name_char(tok[i - 1]) &&
        is_name_char(ep[i] & 255))
        return 0;
    return 1;
}
int eat(char *tok)
{
    int i;
    if (!peek_tok(tok))
        return 0;
    i = s_len(tok);
    ep += i;
    return 1;
}
void read_name(char *name)
{
    int i;
    skip_ws();
    i = 0;
    while (is_name_char(*ep & 255) &&
           i < NAMELEN - 1) {
        name[i] = *ep;
        i++;
        ep++;
    }
    while (is_name_char(*ep & 255))
        ep++;
    name[i] = 0;
}
static Val *parse_ternary(void);
Val *parse_unary(void);

int parse_args(Val *args, int maxa)
{
    int n;
    Val *v;
    n = 0;
    eat("(");
    skip_ws();
    if (eat(")"))
        return 0;
    for (;;) {
        v = parse_assign();
        if (n < maxa) {
            args[n] = *v;
            n++;
            if (argsp < 56)
                argsp++;
        }
        if (eat(","))
            continue;
        eat(")");
        return n;
    }
}
static Val *do_call(char *name)
{
    Val *args;
    int base;
    int n;
    int fi;
    int handled;
    Val *r;
    base = argsp;
    args = &argstack[base];
    n = parse_args(args, 16);
    argsp = base + n;
    handled = 0;
    r = builtin(name, args, n, &handled);
    if (!handled) {
        fi = find_func(name);
        if (fi < 0) {
            seterr("undefined function");
            r = mkundef();
        } else
            r = call_user(fi, args, n);
    }
    argsp = base;
    return r;
}
static Val *parse_atom(void)
{
    char name[NAMELEN];
    char buf[120];
    int i;
    int n;
    int ai;
    Val *v;
    skip_ws();
    if ((*ep >= '0' && *ep <= '9') ||
        (*ep == '.' && ep[1] >= '0' &&
         ep[1] <= '9')) {
        int frac;
        int digits;
        n = 0;
        while (*ep >= '0' && *ep <= '9') {
            n = n * 10 + *ep - '0';
            ep++;
        }
        if (*ep == '.' && ep[1] >= '0' &&
            ep[1] <= '9') {
            ep++;
            frac = 0;
            digits = 0;
            while (*ep >= '0' && *ep <= '9' &&
                   digits < 3) {
                frac = frac * 10 + *ep - '0';
                digits++;
                ep++;
            }
            while (*ep >= '0' && *ep <= '9')
                ep++;
            while (digits < 3) {
                frac = frac * 10;
                digits++;
            }
            return mkfloat(n * 1000 + frac);
        }
        return mkint(n);
    }
    if (*ep == '{') {
        int oi;
        ep++;
        oi = new_obj();
        skip_ws();
        if (!eat("}")) {
            for (;;) {
                char key[NAMELEN];
                skip_ws();
                if (*ep == '"' || *ep == '\'') {
                    char kb[32];
                    int q;
                    int j;
                    q = *ep;
                    ep++;
                    j = 0;
                    while (*ep && *ep != q &&
                           j < NAMELEN - 1) {
                        kb[j] = *ep;
                        j++;
                        ep++;
                    }
                    kb[j] = 0;
                    if (*ep == q)
                        ep++;
                    s_ncpy(key, kb, NAMELEN);
                } else
                    read_name(key);
                skip_ws();
                if (eat(":")) {
                    v = parse_assign();
                    obj_set(oi, key, v);
                } else {
                    /* shorthand {x} */
                    v = get_var(key);
                    obj_set(oi, key, v);
                }
                if (eat(","))
                    continue;
                eat("}");
                break;
            }
        }
        return mk(T_OBJ, oi, "");
    }
    if (peek_tok("new")) {
        int ci;
        int oi;
        Val *args;
        int base;
        int nn;
        eat("new");
        read_name(name);
        ci = find_class(name);
        if (ci < 0) {
            seterr("unknown class");
            return mkundef();
        }
        oi = new_obj();
        oclass[oi] = ci;
        base = argsp;
        args = &argstack[base];
        nn = 0;
        skip_ws();
        if (*ep == '(') {
            nn = parse_args(args, 16);
            argsp = base + nn;
        }
        {
            int cc;
            cc = ci;
            while (cc >= 0 && !cbody[cc])
                cc = cparent[cc];
            if (cc >= 0) {
                Val thisv;
                thisv = *mk(T_OBJ, oi, "");
                call_body(cparams[cc],
                          cbody[cc], args, nn,
                          &thisv);
            }
        }
        argsp = base;
        return mk(T_OBJ, oi, "");
    }
    if (*ep == '"' || *ep == '\'') {
        int q;
        q = *ep;
        ep++;
        i = 0;
        while (*ep && *ep != q && i < 118) {
            if (*ep == '\\' && ep[1]) {
                ep++;
                if (*ep == 'n')
                    buf[i] = '\n';
                else if (*ep == 't')
                    buf[i] = '\t';
                else if (*ep == 'r')
                    buf[i] = '\r';
                else
                    buf[i] = *ep;
                i++;
                ep++;
            } else {
                buf[i] = *ep;
                i++;
                ep++;
            }
        }
        buf[i] = 0;
        if (*ep == q)
            ep++;
        return mk(T_STR, 0, pool_str(buf, i));
    }
    if (eat("(")) {
        v = parse_assign();
        eat(")");
        return mk(v->t, v->n, v->s);
    }
    if (eat("[")) {
        ai = new_arr();
        skip_ws();
        if (!eat("]")) {
            for (;;) {
                v = parse_assign();
                if (alen[ai] < MAXITEM) {
                    aitems[ai][alen[ai]] = *v;
                    alen[ai]++;
                }
                if (eat(","))
                    continue;
                eat("]");
                break;
            }
        }
        return mk(T_ARR, ai, "");
    }
    if (is_name_start(*ep & 255)) {
        read_name(name);
        if (s_eq(name, "true"))
            return mk(T_BOOL, 1, "");
        if (s_eq(name, "false"))
            return mk(T_BOOL, 0, "");
        if (s_eq(name, "null"))
            return mk(T_NULL, 0, "");
        if (s_eq(name, "undefined"))
            return mkundef();
        skip_ws();
        if (*ep == '(')
            return do_call(name);
        if (s_eq(name, "console"))
            return mk(T_STR, 0, "\1console");
        if (s_eq(name, "Math"))
            return mk(T_STR, 0, "\1Math");
        if (s_eq(name, "Object"))
            return mk(T_STR, 0, "\1Object");
        if (s_eq(name, "JSON"))
            return mk(T_STR, 0, "\1JSON");
        return get_var(name);
    }
    seterr("bad expression");
    if (*ep)
        ep++;
    return mkundef();
}
static Val *parse_postfix(void)
{
    Val *v;
    Val *idx;
    Val *args;
    Val *r;
    char name[NAMELEN];
    int base;
    int n;
    int handled;
    int delta;
    v = parse_atom();
    for (;;) {
        skip_ws();
        if (eat("[")) {
            idx = parse_assign();
            eat("]");
            if (v->t == T_ARR) {
                int i;
                i = to_int(idx);
                if (i >= 0 && i < alen[v->n])
                    v = mk(aitems[v->n][i].t,
                           aitems[v->n][i].n,
                           aitems[v->n][i].s);
                else
                    v = mkundef();
            } else if (v->t == T_OBJ) {
                if (idx->t == T_STR)
                    v = obj_get(v->n, idx->s);
                else {
                    char kb[16];
                    val_str(idx, kb, 16);
                    v = obj_get(v->n, kb);
                }
            } else if (v->t == T_STR) {
                int i;
                char b[2];
                i = to_int(idx);
                if (i >= 0 && i < s_len(v->s)) {
                    b[0] = v->s[i];
                    b[1] = 0;
                    v = mk(T_STR, 0, pool_str(b, 1));
                } else
                    v = mkundef();
            } else
                v = mkundef();
        } else if (eat(".")) {
            read_name(name);
            skip_ws();
            if (*ep == '(') {
                {
                    Val oc;
                    oc = *v;
                    base = argsp;
                    args = &argstack[base];
                    n = parse_args(args, 16);
                    argsp = base + n;
                    handled = 0;
                    r = member_call(&oc, name,
                                    args, n,
                                &handled);
                }
                argsp = base;
                if (!handled) {
                    seterr("unknown method");
                    r = mkundef();
                }
                v = r;
            } else if (v->t == T_OBJ) {
                v = obj_get(v->n, name);
            } else if (s_eq(name, "length")) {
                if (v->t == T_ARR)
                    v = mkint(alen[v->n]);
                else if (v->t == T_STR)
                    v = mkint(s_len(v->s));
                else
                    v = mkundef();
            } else {
                seterr("unknown property");
                v = mkundef();
            }
        } else if (peek_tok("++") || peek_tok("--")) {
            /* postfix on plain values: value only;
               variable form handled in assign */
            delta = eat("++") ? 1 : -1;
            if (delta < 0)
                eat("--");
            v = mkint(to_int(v));
        } else
            return v;
    }
}
Val *parse_unary(void)
{
    Val *v;
    char name[NAMELEN];
    char *save;
    int delta;
    skip_ws();
    if (eat("!")) {
        v = parse_unary();
        return mk(T_BOOL, truthy(v) ? 0 : 1, "");
    }
    if (eat("-")) {
        v = parse_unary();
        return mkint(-to_int(v));
    }
    if (eat("+")) {
        v = parse_unary();
        return mkint(to_int(v));
    }
    if (peek_tok("typeof")) {
        eat("typeof");
        v = parse_unary();
        if (v->t == T_INT || v->t == T_FLOAT)
            return mk(T_STR, 0, "number");
        if (v->t == T_STR)
            return mk(T_STR, 0, "string");
        if (v->t == T_BOOL)
            return mk(T_STR, 0, "boolean");
        if (v->t == T_UNDEF)
            return mk(T_STR, 0, "undefined");
        return mk(T_STR, 0, "object");
    }
    if (peek_tok("++") || peek_tok("--")) {
        delta = eat("++") ? 1 : -1;
        if (delta < 0)
            eat("--");
        read_name(name);
        v = get_var(name);
        v = mkint(to_int(v) + delta);
        set_var(name, v);
        return mkint(v->n);
    }
    /* variable postfix ++/-- */
    save = ep;
    if (is_name_start(*ep & 255)) {
        read_name(name);
        skip_ws();
        if ((peek_tok("++") || peek_tok("--")) &&
            find_func(name) < 0) {
            int old;
            delta = eat("++") ? 1 : -1;
            if (delta < 0)
                eat("--");
            v = get_var(name);
            old = to_int(v);
            v = mkint(old + delta);
            set_var(name, v);
            return mkint(old);
        }
        ep = save;
    }
    return parse_postfix();
}
