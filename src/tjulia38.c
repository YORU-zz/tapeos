/* tjulia38.c - Tiny Julia macro */
#include "tjulia.h"

extern int lastident;
extern int inindex;
extern int curlen;
extern int norange;
extern int gen_forbidden;
extern int lastwasnum;
void parse_postfix(int eval);
void parse_pow(int eval);
void parse_macro(int eval)
{
    int nameid;
    char *mname_s;
    next_tok(); /* @ */
    nameid = tokname;
    mname_s = name_str(nameid);
    if (tok == T_ID) next_tok();
    if (s_eq(mname_s, "show")) {
        int start, i;
        char text[80];
        start = tokstart;
        if (tok == '(') {
            next_tok();
            start = tokstart;
            parse_expr(eval);
            expect_tok(')', ")");
        } else {
            parse_expr(eval);
        }
        if (eval) {
            i = 0;
            while (start + i < tokstart && i < 78 &&
                   src[start + i] &&
                   src[start + i] != '\n') {
                text[i] = src[start + i];
                i++;
            }
            while (i > 0 && (text[i - 1] == ' ' ||
                             text[i - 1] == ')'))
                i--;
            text[i] = 0;
            out_s(text);
            out_s(" = ");
            print_val(vst[vsp - 1], vsa[vsp - 1],
                      vsb[vsp - 1], 1);
            out_s("\r\n");
        }
        lvkind = 0;
        return;
    }
    if (s_eq(mname_s, "assert")) {
        if (tok == '(') {
            next_tok();
            parse_expr(eval);
            if (tok == ',') {
                next_tok();
                parse_expr(0);
                vsp--;
            }
            expect_tok(')', ")");
        } else {
            parse_expr(eval);
        }
        if (eval && !truthy(vst[vsp - 1],
                            vsa[vsp - 1],
                            vsb[vsp - 1]))
            seterr("AssertionError");
        vsp--;
        push_nothing();
        lvkind = 0;
        return;
    }
    if (s_eq(mname_s, "time") ||
        s_eq(mname_s, "inbounds") ||
        s_eq(mname_s, "simd") ||
        s_eq(mname_s, "threads") ||
        s_eq(mname_s, "views") ||
        s_eq(mname_s, "fastmath")) {
        parse_expr(eval);
        if (eval && s_eq(mname_s, "time"))
            out_s("  0.000000 seconds (no timer)\r\n");
        lvkind = 0;
        return;
    }
    if (s_eq(mname_s, "info") ||
        s_eq(mname_s, "warn") ||
        s_eq(mname_s, "error") ||
        s_eq(mname_s, "debug")) {
        parse_expr(eval);
        if (eval) {
            out_s(s_eq(mname_s, "info") ? "[ Info: " :
                  s_eq(mname_s, "warn") ? "Warning: " :
                  s_eq(mname_s, "error") ? "Error: " :
                  "[ Debug: ");
            print_val(vst[vsp - 1], vsa[vsp - 1],
                      vsb[vsp - 1], 0);
            out_s("\r\n");
        }
        vsp--;
        push_nothing();
        lvkind = 0;
        return;
    }
    /* unknown macro: evaluate following expr */
    if (tok != T_SEP && tok != T_EOF && !is_kw("end"))
        parse_expr(eval);
    else
        push_nothing();
    lvkind = 0;
}
