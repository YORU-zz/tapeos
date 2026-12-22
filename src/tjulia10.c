/* tjulia10.c - Tiny Julia primary/assign */
#include "tjulia.h"

extern int lastident;
extern int inindex;
extern int curlen;
extern int norange;
extern int gen_forbidden;
extern int lastwasnum;
void parse_postfix(int eval);
void parse_pow(int eval);
void parse_macro(int eval);
void parse_array_literal(int eval);
static int is_type_name(int nameid)
{
    char *s;
    s = name_str(nameid);
    return s_eq(s, "Int") || s_eq(s, "Int64") ||
           s_eq(s, "Float64") || s_eq(s, "String") ||
           s_eq(s, "Bool") || s_eq(s, "Char") ||
           s_eq(s, "Any") || s_eq(s, "Array") ||
           s_eq(s, "Vector") || s_eq(s, "Dict") ||
           s_eq(s, "Tuple") || s_eq(s, "Symbol") ||
           s_eq(s, "Nothing") || s_eq(s, "Integer") ||
           s_eq(s, "Number") || s_eq(s, "Real");
}
void parse_primary(int eval)
{
    lastident = -1;
    lvkind = 0;
    lastwasnum = 0;
    if (tok == T_INT) {
        lastwasnum = 1;
        int v;
        v = tokval;
        next_tok();
        if (eval) push_int(v);
        else push_nothing();
        return;
    }
    if (tok == T_STR) {
        extern void eval_string_literal(int);
        eval_string_literal(eval);
        return;
    }
    if (tok == T_SYMLIT) {
        int id;
        id = tokname;
        next_tok();
        if (eval) push_val(V_SYM, id, 0);
        else push_nothing();
        return;
    }
    if (tok == '@') {
        parse_macro(eval);
        return;
    }
    if (is_block_kw() || is_kw("mutable") ||
        is_kw("return") || is_kw("break") ||
        is_kw("continue") || is_kw("local") ||
        is_kw("global") || is_kw("const") ||
        is_kw("import") || is_kw("using") ||
        is_kw("export") || is_kw("abstract") ||
        is_kw("primitive")) {
        parse_statement(eval);
        lastident = -1;
        return;
    }
    if (tok == '(') {
        int st[6];
        char ss[32];
        char *oldsrc;
        oldsrc = src;
        state_save(st, ss);
        /* anon (x, y) -> expr ? */
        next_tok();
        skip_sep();
        {
            int params[MAXPAR];
            int npar, ok;
            npar = 0;
            ok = 1;
            if (tok == ')') {
                next_tok();
            } else {
                for (;;) {
                    if (tok == T_ID && !is_reserved()) {
                        if (npar < MAXPAR)
                            params[npar++] = tokname;
                        next_tok();
                        if (tok == T_DCOLON) {
                            next_tok();
                            if (tok == T_ID) next_tok();
                        }
                        if (tok == T_ELLIPSIS)
                            next_tok();
                    } else {
                        ok = 0;
                        break;
                    }
                    if (tok == ',') {
                        next_tok();
                        skip_sep();
                        continue;
                    }
                    break;
                }
                if (ok && tok == ')') next_tok();
                else ok = 0;
            }
            if (ok && tok == T_ARROW) {
                next_tok();
                skip_sep();
                parse_anon(eval, params, npar);
                if (tok == ')') next_tok();
                return;
            }
        }
        state_restore(oldsrc, st, ss);
        next_tok(); /* ( */
        skip_sep();
        if (tok == ')') {
            next_tok();
            if (eval) push_val(V_TUPLE, new_array(1), 0);
            else push_nothing();
            return;
        }
        /* generator (expr for x in xs) ? */
        if (!gen_forbidden) {
            int st2[6];
            char ss2[32];
            state_save(st2, ss2);
            {
                int saveerr;
                saveerr = err;
                err = 0;
                gen_forbidden = 0;
                parse_expr(0);
                vsp--;
                gen_forbidden = 0;
                err = saveerr;
            }
            if (is_kw("for")) {
                parse_comprehension(eval, st2, ss2,
                                    oldsrc);
                expect_tok(')', ")");
                return;
            }
            state_restore(oldsrc, st2, ss2);
        }
        {
            int base, n, arr, i;
            base = vsp;
            n = 0;
            for (;;) {
                /* named tuple field name=value */
                if (tok == T_ID && !is_reserved()) {
                    int st3[6];
                    char ss3[32];
                    state_save(st3, ss3);
                    next_tok();
                    if (tok == '=') {
                        next_tok();
                    } else {
                        state_restore(oldsrc, st3, ss3);
                    }
                }
                {
                    int save_nr;
                    save_nr = norange;
                    norange = 0;
                    parse_assign(eval, 0);
                    norange = save_nr;
                }
                n++;
                skip_sep();
                if (tok == ',') {
                    next_tok();
                    skip_sep();
                    if (tok == ')') break;
                    continue;
                }
                break;
            }
            expect_tok(')', ")");
            if (n == 1) {
                /* parenthesised value stays */
            } else if (eval) {
                arr = new_array(1);
                for (i = 0; i < n; i++)
                    arr_push(arr, vst[base + i],
                             vsa[base + i],
                             vsb[base + i]);
                vsp = base;
                push_val(V_TUPLE, arr, 0);
            } else {
                vsp = base;
                push_nothing();
            }
            lvkind = 0;
        }
        return;
    }
    if (tok == '[') {
        parse_array_literal(eval);
        return;
    }
    if (tok == T_ID) {
        int id, vi;
        char *s;
        id = tokname;
        s = name_str(id);
        if (s_eq(s, "true")) {
            next_tok();
            if (eval) push_bool(1);
            else push_nothing();
            return;
        }
        if (s_eq(s, "false")) {
            next_tok();
            if (eval) push_bool(0);
            else push_nothing();
            return;
        }
        if (s_eq(s, "nothing") || s_eq(s, "missing")) {
            next_tok();
            push_nothing();
            return;
        }
        if (s_eq(s, "end") && inindex > 0) {
            next_tok();
            if (eval) push_int(curlen);
            else push_nothing();
            return;
        }
        if (s_eq(s, "pi") || s_eq(s, "Inf") ||
            s_eq(s, "NaN")) {
            next_tok();
            /* no Float cell: pi truncates to 3 */
            if (eval) push_int(s_eq(s, "pi") ? 3 : 0);
            else push_nothing();
            return;
        }
        vi = find_var(id);
        next_tok();
        lastident = id;
        if (vi >= 0) {
            if (eval)
                push_val(vart[vi], vara[vi], varb[vi]);
            else
                push_nothing();
            lvkind = 1;
            lvname = id;
            return;
        }
        if (is_type_name(id) && tok == '[') {
            /* typed array Int[1,2] */
            parse_primary(eval);
            lastident = -1;
            return;
        }
        if (method_exists(id) || builtin_exists(id) ||
            find_struct(id) >= 0 || is_type_name(id)) {
            if (eval) push_val(V_FUNC, id, 0);
            else push_nothing();
            lvkind = 1;
            lvname = id;
            return;
        }
        if (eval && tok != '=' && tok != ',' &&
            tok != T_PLUSEQ && tok != T_MINUSEQ &&
            tok != T_MULEQ && tok != T_DIVEQ &&
            tok != T_MODEQ && tok != T_POWEQ)
            seterr2("UndefVarError: ", s);
        push_nothing();
        lvkind = 1;
        lvname = id;
        return;
    }
    if (tok == ':') {
        /* quoted expression :( ... ) */
        next_tok();
        parse_primary(eval);
        vsp--;
        push_nothing();
        return;
    }
    seterr("syntax error");
    if (tok != T_EOF && tok != T_SEP) next_tok();
    push_nothing();
}
