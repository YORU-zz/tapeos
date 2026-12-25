/* tgo9.c - Tiny Go compiler helpers. */
#include "tgo.h"
int find_local(char *name)
{
    int i;
    for (i = nloc - 1; i >= 0; i--)
        if (s_eq(locname[i], name)) return i;
    if (in_anon) {
        for (i = 0; i < ncap; i++)
            if (s_eq(capname[i], name)) return 28 + i;
        /* outer local? capture it (by value) */
        for (i = savenloc - 1; i >= 0; i--) {
            if (s_eq(saveloc[i], name) && ncap < 4) {
                int j;
                for (j = 0; j < NAMELEN; j++)
                    capname[ncap][j] = name[j];
                capslot[ncap] = i;
                ncap++;
                return 28 + ncap - 1;
            }
        }
    }
    return -1;
}
int alloc_local(char *name)
{
    int i;
    if (s_eq(name, "_")) name = "_tmp";
    for (i = nloc - 1; i >= 0; i--)
        if (locdepth[i] == curdepth && s_eq(locname[i], name))
            return i;
    if (nloc >= 28) { seterr("too many locals"); return 0; }
    copyname(locname[nloc], name);
    locdepth[nloc] = curdepth;
    return nloc++;
}
void push_scope(void)
{
    if (curdepth < 15) scope_wm[curdepth] = nloc;
    curdepth++;
}
void pop_scope(void)
{
    curdepth--;
    if (curdepth >= 0 && curdepth < 15) nloc = scope_wm[curdepth];
}
/* save/restore locals around func literals */
void save_locals(void)
{
    int i, j;
    savenloc = nloc; savecur = curdepth;
    for (i = 0; i < MAXLOC; i++) {
        savedepth[i] = locdepth[i];
        for (j = 0; j < NAMELEN; j++) saveloc[i][j] = locname[i][j];
    }
}
void restore_locals(void)
{
    int i, j;
    nloc = savenloc; curdepth = savecur;
    for (i = 0; i < MAXLOC; i++) {
        locdepth[i] = savedepth[i];
        for (j = 0; j < NAMELEN; j++) locname[i][j] = saveloc[i][j];
    }
}

/* skip a type; return zero-value kind:
 * 0 int, 1 string, 2 bool, 3 nil */
static int is_type_name(char *s)
{
    return s_eq(s, "int") || s_eq(s, "string") ||
        s_eq(s, "bool") || s_eq(s, "byte") ||
        s_eq(s, "rune") || s_eq(s, "float64") ||
        s_eq(s, "float32") || s_eq(s, "error") ||
        s_eq(s, "any") || s_eq(s, "uint") ||
        s_eq(s, "int64") || s_eq(s, "int32") ||
        s_eq(s, "chan") || s_eq(s, "map") ||
        s_eq(s, "struct") || s_eq(s, "interface");
}
int parse_type_zero(void)
{
    int z;
    z = 0;
    if (accept_sym("[")) {
        if (tok == T_NUM) next_tok();
        expect_sym("]");
        parse_type_zero();
        return 3;
    }
    if (accept_sym("*")) { parse_type_zero(); return 3; }
    if (accept_sym("<-")) { parse_type_zero(); return 3; }
    if (tok == T_ID) {
        if (is_id("string")) z = 1;
        else if (is_id("bool")) z = 2;
        else if (is_id("chan") || is_id("map") ||
                 is_id("error") || is_id("any") ||
                 is_id("interface")) z = 3;
        if (is_id("map")) {
            next_tok();
            if (accept_sym("[")) {
                parse_type_zero();
                expect_sym("]");
            }
            parse_type_zero();
            return 3;
        }
        if (is_id("chan")) {
            next_tok();
            parse_type_zero();
            return 3;
        }
        if (is_id("func")) {
            int d;
            next_tok();
            if (accept_sym("(")) {
                d = 1;
                while (d > 0 && tok != T_EOF) {
                    if (is_sym("(")) d++;
                    if (is_sym(")")) d--;
                    next_tok();
                }
            }
            if (!is_sym("{") && !is_sym(";") &&
                !is_sym(")") && !is_sym(",") && !toknl)
                parse_type_zero();
            return 3;
        }
        if (is_id("struct") || is_id("interface")) {
            int d;
            next_tok();
            if (accept_sym("{")) {
                d = 1;
                while (d > 0 && tok != T_EOF) {
                    if (is_sym("{")) d++;
                    if (is_sym("}")) d--;
                    next_tok();
                }
            }
            return 3;
        }
        next_tok();
        while (accept_sym(".")) { /* pkg.Type */
            if (tok == T_ID) next_tok();
        }
        return z;
    }
    if (accept_sym("(")) {
        parse_type_zero();
        expect_sym(")");
    }
    return z;
}
void emit_zero(int z)
{
    if (z == 1) emit(OP_PUSHS, intern_str("", 0));
    else if (z == 2) emit(OP_PUSHB, 0);
    else if (z == 3) emit(OP_PUSHNIL, 0);
    else emit(OP_PUSH, 0);
}

void parse_expr(void);
static void parse_unary(void);
int parse_func_literal(void); /* tgo3.c */
void parse_call_args(int *argc)
{
    *argc = 0;
    expect_sym("(");
    if (!is_sym(")")) {
        for (;;) {
            parse_expr();
            accept_sym("...");
            (*argc)++;
            if (!accept_sym(",")) break;
        }
    }
    expect_sym(")");
}

