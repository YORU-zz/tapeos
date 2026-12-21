/* thsp2.c - Tiny HSP expressions and functions */
#include "thsp.h"

static int parse_or(void);
static int parse_primary(void);

/* Parse optional array index after a variable
 * name: a.i, a(i), a(i,j).  Returns element
 * index.  Current token stream is positioned
 * just after the name. */
int parse_index_pub(int vi)
{
    int i;
    int j;
    i = 0;
    j = 0;
    if (lex_peek_sym() == '.') {
        lex_next();
        lex_next();
        if (toktype == T_NUM) {
            i = tokval;
            if (tokfrac >= 0) {
                /* a.2.1: the lexer read 2.1 as
                   one number; fraction is j */
                return var_index(vi, i, tokfrac);
            }
        } else if (toktype == T_ID) {
            /* a.idx form: variable index */
            int pos;
            int line;
            lex_save(&pos, &line);
            /* rewind to before ident: emulate
               by evaluating the variable */
            {
                int v2;
                v2 = get_var(toktext);
                i = var_get_int(v2, 0);
            }
            (void)pos;
            (void)line;
        } else {
            seterr("bad array index");
        }
        if (lex_peek_sym() == '.') {
            lex_next();
            lex_next();
            if (toktype == T_NUM) j = tokval;
            else if (toktype == T_ID)
                j = var_get_int(get_var(toktext), 0);
        }
        return var_index(vi, i, j);
    }
    if (lex_peek_sym() == '(') {
        lex_next();
        parse_expr();
        i = val_pop_int();
        if (lex_peek_sym() == ',') {
            lex_next();
            parse_expr();
            j = val_pop_int();
        }
        if (lex_peek_sym() == ')') lex_next();
        else seterr("missing )");
        return var_index(vi, i, j);
    }
    return 0;
}

/* Parse argument list values.  isvar/varidx
 * (when non-NULL) record arguments that are a
 * plain variable name, for var parameters.
 * Arguments are left on the value stack in
 * order; returns count.  Stops at EOL/:/}/EOF
 * or at ')' when paren form was used (the
 * closing paren is consumed here). */
int parse_args(int *isvar, int *varidx, int maxarg)
{
    int n;
    int paren;
    n = 0;
    paren = 0;
    if (lex_peek_sym() == '(') {
        lex_next();
        paren = 1;
        if (lex_peek_sym() == ')') {
            lex_next();
            return 0;
        }
    }
    if (!paren && is_sep()) return 0;
    if (!paren && lex_peek_sym() == '}') return 0;
    for (;;) {
        int pos;
        int line;
        int plainvar;
        plainvar = -1;
        lex_save(&pos, &line);
        lex_next();
        if (toktype == T_ID) {
            char nm[VARNAMELEN];
            int after;
            s_copy(nm, toktext, VARNAMELEN);
            after = lex_peek_type();
            if (find_func(nm) < 0 &&
                !is_builtin_func(nm) &&
                find_define(nm) < 0 &&
                (after == T_EOL || after == T_EOF ||
                 lex_peek_sym() == ',' ||
                 lex_peek_sym() == ':' ||
                 lex_peek_sym() == ')' ||
                 lex_peek_sym() == '}')) {
                plainvar = get_var(nm);
            }
        }
        lex_restore(pos, line);
        parse_expr();
        if (isvar && n < maxarg) {
            isvar[n] = plainvar >= 0;
            varidx[n] = plainvar;
        }
        n++;
        if (lex_peek_sym() == ',') {
            lex_next();
            continue;
        }
        break;
    }
    if (paren) {
        if (lex_peek_sym() == ')') lex_next();
        else seterr("missing )");
    }
    return n;
}

static int parse_primary(void)
{
    char name[VARNAMELEN];
    lex_next();
    if (toktype == T_NUM) {
        val_push_int(tokval);
        return 0;
    }
    if (toktype == T_STR) {
        val_push_str(tokstr);
        return 0;
    }
    if (toktype == T_SYM && tokval == '(') {
        parse_expr();
        if (lex_peek_sym() == ')') lex_next();
        else seterr("missing )");
        return 0;
    }
    if (toktype == T_ID) {
        int di;
        int fi;
        s_copy(name, toktext, VARNAMELEN);
        di = find_define(name);
        if (di >= 0) {
            char *oldsrc;
            int pos;
            int line;
            oldsrc = lexsrc;
            lex_save(&pos, &line);
            lexsrc = deftext[di];
            lexpos = 0;
            parse_expr();
            lexsrc = oldsrc;
            lex_restore(pos, line);
            return 0;
        }
        if (s_eq(name, "stat")) {
            val_push_int(sys_stat);
            return 0;
        }
        if (s_eq(name, "strsize")) {
            val_push_int(sys_strsize);
            return 0;
        }
        if (s_eq(name, "refstr")) {
            val_push_str(sys_refstr);
            return 0;
        }
        if (s_eq(name, "notemax")) {
            /* function form notemax() also works
               through builtin table */
            if (lex_peek_sym() != '(') {
                val_push_int(note_count());
                return 0;
            }
        }
        fi = find_func(name);
        if (fi >= 0 && funcisvalue[fi]) {
            call_func(fi, 1);
            return 0;
        }
        if (is_builtin_func(name)) {
            builtin_func(name);
            return 0;
        }
        {
            int vi;
            int idx;
            vi = get_var(name);
            idx = parse_index_pub(vi);
            if (vartype[vi] == 1)
                val_push_str(var_get_str(vi, idx));
            else
                val_push_int(var_get_int(vi, idx));
            return 0;
        }
    }
    seterr("bad expression");
    val_push_int(0);
    return -1;
}
static int parse_unary(void)
{
    int s;
    s = lex_peek_sym();
    if (s == '-') {
        lex_next();
        parse_unary();
        if (valtype[nval - 1] == 0)
            valint[nval - 1] =
                norm16(-valint[nval - 1]);
        else {
            int v;
            v = val_pop_int();
            val_push_int(-v);
        }
        return 0;
    }
    if (s == '+') {
        lex_next();
        return parse_unary();
    }
    if (s == '!') {
        int v;
        lex_next();
        parse_unary();
        v = val_pop_int();
        val_push_int(v == 0 ? 1 : 0);
        return 0;
    }
    return parse_primary();
}
static int apply_bin(int op)
{
    /* stack: left right -> result */
    int lt;
    int rt;
    lt = valtype[nval - 2];
    rt = valtype[nval - 1];
    if (lt == 1 || rt == 1) {
        char a[VALSTRSZ];
        char b[VALSTRSZ];
        val_to_str(nval - 2, a, VALSTRSZ);
        val_to_str(nval - 1, b, VALSTRSZ);
        nval -= 2;
        if (op == '+') {
            s_cat(a, b, VALSTRSZ);
            val_push_str(a);
        } else if (op == SY_EQ || op == '=') {
            val_push_int(s_eq(a, b) ? 1 : 0);
        } else if (op == SY_NE) {
            val_push_int(s_eq(a, b) ? 0 : 1);
        } else if (op == '<') {
            val_push_int(s_cmp(a, b) < 0 ? 1 : 0);
        } else if (op == '>') {
            val_push_int(s_cmp(a, b) > 0 ? 1 : 0);
        } else if (op == SY_LE) {
            val_push_int(s_cmp(a, b) <= 0 ? 1 : 0);
        } else if (op == SY_GE) {
            val_push_int(s_cmp(a, b) >= 0 ? 1 : 0);
        } else {
            seterr("bad string operation");
            val_push_int(0);
        }
        return 0;
    }
    {
        int a;
        int b;
        int r;
        b = valint[nval - 1];
        a = valint[nval - 2];
        nval -= 2;
        r = 0;
        if (op == '+') r = a + b;
        else if (op == '-') r = a - b;
        else if (op == '*') r = a * b;
        else if (op == '/') {
            if (b == 0) { seterr("divide by zero"); r = 0; }
            else r = a / b;
        } else if (op == '\\') {
            if (b == 0) { seterr("divide by zero"); r = 0; }
            else r = a % b;
        } else if (op == SY_SHL) r = a << (b & 15);
        else if (op == SY_SHR) r = a >> (b & 15);
        else if (op == '&') r = a & b;
        else if (op == '|') r = a | b;
        else if (op == '^') r = a ^ b;
        else if (op == SY_EQ || op == '=')
            r = (a == b) ? 1 : 0;
        else if (op == SY_NE) r = (a != b) ? 1 : 0;
        else if (op == '<') r = (a < b) ? 1 : 0;
        else if (op == '>') r = (a > b) ? 1 : 0;
        else if (op == SY_LE) r = (a <= b) ? 1 : 0;
        else if (op == SY_GE) r = (a >= b) ? 1 : 0;
        else if (op == SY_AND) r = (a && b) ? 1 : 0;
        else if (op == SY_OR) r = (a || b) ? 1 : 0;
        val_push_int(norm16(r));
    }
    return 0;
}
static int parse_mul(void)
{
    int s;
    parse_unary();
    for (;;) {
        s = lex_peek_sym();
        if (s == '*' || s == '/' || s == '\\') {
            lex_next();
            parse_unary();
            apply_bin(s);
        } else break;
    }
    return 0;
}
static int parse_add(void)
{
    int s;
    parse_mul();
    for (;;) {
        s = lex_peek_sym();
        if (s == '+' || s == '-') {
            /* a++ / a-- are statements, handled
               before expression parsing; a lone
               + here is binary */
            lex_next();
            parse_mul();
            apply_bin(s);
        } else break;
    }
    return 0;
}
static int parse_shift(void)
{
    int s;
    parse_add();
    for (;;) {
        s = lex_peek_sym();
        if (s == SY_SHL || s == SY_SHR) {
            lex_next();
            parse_add();
            apply_bin(s);
        } else break;
    }
    return 0;
}
static int parse_rel(void)
{
    int s;
    parse_shift();
    for (;;) {
        s = lex_peek_sym();
        if (s == '<' || s == '>' ||
            s == SY_LE || s == SY_GE) {
            lex_next();
            parse_shift();
            apply_bin(s);
        } else break;
    }
    return 0;
}
static int parse_eq(void)
{
    int s;
    parse_rel();
    for (;;) {
        s = lex_peek_sym();
        if (s == SY_EQ || s == SY_NE || s == '=') {
            lex_next();
            parse_rel();
            apply_bin(s);
        } else break;
    }
    return 0;
}
static int parse_bitand(void)
{
    parse_eq();
    while (lex_peek_sym() == '&') {
        lex_next();
        parse_eq();
        apply_bin('&');
    }
    return 0;
}
static int parse_bitxor(void)
{
    parse_bitand();
    while (lex_peek_sym() == '^') {
        lex_next();
        parse_bitand();
        apply_bin('^');
    }
    return 0;
}
static int parse_bitor(void)
{
    parse_bitxor();
    while (lex_peek_sym() == '|') {
        lex_next();
        parse_bitxor();
        apply_bin('|');
    }
    return 0;
}
static int parse_and(void)
{
    parse_bitor();
    while (lex_peek_sym() == SY_AND) {
        lex_next();
        parse_bitor();
        apply_bin(SY_AND);
    }
    return 0;
}
static int parse_or(void)
{
    parse_and();
    while (lex_peek_sym() == SY_OR) {
        lex_next();
        parse_and();
        apply_bin(SY_OR);
    }
    return 0;
}
int parse_expr(void)
{
    return parse_or();
}
