/* cc11.c - CC: parse_params, const_primary, const_mul, const_add, ,
   const_shift, const_cmp, const_bit, const_expr */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
void error_id(char *msg, char *id);
int ptr_type(int base);
int find_sym(char *name);
void next_tok(void);
int accept(int t);
void expect(int t, char *msg);
int tok_is(char *s);
void str_copy(char *dst, char *src);
int is_type_start(void);
void save_decl_flags(int *save);
void restore_decl_flags(int *save);
int parse_type(int *unused);
int parse_declarator(int basetype, char *name, int abstract_ok);
void copy_param_name(char *dst, char *src);
int const_expr(void);

int parse_params(int *param_types, char *param_names,
    int *is_variadic)
{
    int n;
    int save[3];
    save_decl_flags(save);
    n = 0;
    *is_variadic = 0;
    if (tok == ')') {
        restore_decl_flags(save);
        return 0;
    }
    if (tok_is("void")) {
        int save_pos;
        save_pos = pp_pos;
        next_tok();
        if (tok == ')') {
            restore_decl_flags(save);
            return 0;
        }
        pp_pos = save_pos;
        tok = TK_ID;
        str_copy(tok_id, "void");
    }
    while (1) {
        int bt;
        int t;
        char name[64];
        if (tok == TK_ELLIPSIS) {
            *is_variadic = 1;
            next_tok();
            break;
        }
        bt = parse_type(0);
        if (bt < 0) {
            /* K&R style name only */
            if (tok == TK_ID) {
                if (n < 16) {
                    param_types[n] = 3;
                    copy_param_name(param_names + n * 16,
                        tok_id);
                    n++;
                }
                next_tok();
            } else {
                error("bad parameter");
                next_tok();
            }
        } else {
            name[0] = 0;
            t = parse_declarator(bt, name, 1);
            if (ty_kind[t] == TY_ARRAY)
                t = ptr_type(ty_base[t]);
            if (ty_kind[t] == TY_FUNC)
                t = ptr_type(t);
            if (n < 16) {
                param_types[n] = t;
                copy_param_name(param_names + n * 16, name);
                n++;
            }
        }
        if (!accept(','))
            break;
    }
    restore_decl_flags(save);
    return n;
}

/* constant expression (no code generation) */
int const_primary(void)
{
    int v;
    if (tok == TK_NUM) {
        v = tok_val;
        next_tok();
        return v;
    }
    if (tok == TK_ID) {
        int s;
        s = find_sym(tok_id);
        if (s >= 0 && sym_kind[s] == SY_ENUMC) {
            v = sym_val[s];
            next_tok();
            return v;
        }
        error_id("not constant: ", tok_id);
        next_tok();
        return 0;
    }
    if (accept('(')) {
        if (is_type_start()) {
            int bt;
            char name[64];
            int save[3];
            save_decl_flags(save);
            bt = parse_type(0);
            bt = parse_declarator(bt, name, 1);
            restore_decl_flags(save);
            expect(')', "expected ) in cast");
            return const_primary();
        }
        v = const_expr();
        expect(')', "expected )");
        return v;
    }
    if (accept('-'))
        return -const_primary();
    if (accept('+'))
        return const_primary();
    if (accept('!'))
        return !const_primary();
    if (accept('~'))
        return ~const_primary();
    if (tok_is("sizeof")) {
        int t;
        next_tok();
        expect('(', "sizeof needs (");
        if (is_type_start()) {
            char name[64];
            int save[3];
            save_decl_flags(save);
            t = parse_type(0);
            t = parse_declarator(t, name, 1);
            restore_decl_flags(save);
        } else {
            error("sizeof expr in constant");
            t = 3;
            while (tok != ')' && tok != TK_EOF)
                next_tok();
        }
        expect(')', "expected )");
        return ty_size[t];
    }
    error("expected constant");
    next_tok();
    return 0;
}

int const_mul(void)
{
    int v;
    int r;
    v = const_primary();
    while (tok == '*' || tok == '/' || tok == '%') {
        int op;
        op = tok;
        next_tok();
        r = const_primary();
        if (op == '*') v = v * r;
        else if (op == '/') v = r ? v / r : 0;
        else v = r ? v % r : 0;
    }
    return v;
}

int const_add(void)
{
    int v;
    int r;
    v = const_mul();
    while (tok == '+' || tok == '-') {
        int op;
        op = tok;
        next_tok();
        r = const_mul();
        v = op == '+' ? v + r : v - r;
    }
    return v;
}

int const_shift(void)
{
    int v;
    int r;
    v = const_add();
    while (tok == TK_SHL || tok == TK_SHR) {
        int op;
        op = tok;
        next_tok();
        r = const_add();
        v = op == TK_SHL ? v << r : v >> r;
    }
    return v;
}

int const_cmp(void)
{
    int v;
    int r;
    v = const_shift();
    while (tok == '<' || tok == '>' || tok == TK_LE ||
        tok == TK_GE || tok == TK_EQ || tok == TK_NE) {
        int op;
        op = tok;
        next_tok();
        r = const_shift();
        if (op == '<') v = v < r;
        else if (op == '>') v = v > r;
        else if (op == TK_LE) v = v <= r;
        else if (op == TK_GE) v = v >= r;
        else if (op == TK_EQ) v = v == r;
        else v = v != r;
    }
    return v;
}

int const_bit(void)
{
    int v;
    int r;
    v = const_cmp();
    while (tok == '&' || tok == '^' || tok == '|') {
        int op;
        op = tok;
        next_tok();
        r = const_cmp();
        if (op == '&') v = v & r;
        else if (op == '^') v = v ^ r;
        else v = v | r;
    }
    return v;
}

int const_expr(void)
{
    int v;
    int r;
    v = const_bit();
    while (tok == TK_AND || tok == TK_OR) {
        int op;
        op = tok;
        next_tok();
        r = const_bit();
        v = op == TK_AND ? (v && r) : (v || r);
    }
    if (accept('?')) {
        int a;
        int b;
        a = const_expr();
        expect(':', "expected :");
        b = const_expr();
        return v ? a : b;
    }
    return v;
}

