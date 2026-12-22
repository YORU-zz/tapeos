/* tjulia31.c - Tiny Julia statement */
#include "tjulia.h"

extern int lastident;
int parse_anon_block(int eval, int *params, int npar);
void parse_params(int *params, int *ptypes, int *defpos,
                  char **defsrc, int *npar, int *vararg);
void apply_defaults(int mid, int *defpos, char **defsrc);
void parse_function_def(int eval, int short_ok);
int try_short_def(int eval);
void parse_struct_def(int eval, int mutable);
void parse_if(int eval);
void parse_for(int eval);
void parse_while(int eval);
void parse_try(int eval);
void parse_statement_inner(int eval)
{
    if (is_kw("function")) {
        parse_function_def(eval, 0);
        return;
    }
    if (is_kw("mutable")) {
        next_tok();
        if (is_kw("struct")) {
            parse_struct_def(eval, 1);
            return;
        }
        seterr("expected struct");
        push_nothing();
        return;
    }
    if (is_kw("struct")) {
        parse_struct_def(eval, 0);
        return;
    }
    if (is_kw("if")) { parse_if(eval); return; }
    if (is_kw("for")) { parse_for(eval); return; }
    if (is_kw("while")) { parse_while(eval); return; }
    if (is_kw("try")) { parse_try(eval); return; }
    if (is_kw("begin")) {
        next_tok();
        parse_block(eval);
        if (is_kw("end")) next_tok();
        else seterr("expected end");
        lvkind = 0;
        return;
    }
    if (is_kw("let")) {
        next_tok();
        if (eval) push_scope();
        if (tok != T_SEP && !is_kw("end")) {
            for (;;) {
                assignmode = 1;
                parse_assign(eval, 0);
                vsp--;
                assignmode = 0;
                if (tok == ',') {
                    next_tok();
                    skip_sep();
                    continue;
                }
                break;
            }
        }
        parse_block(eval);
        if (is_kw("end")) next_tok();
        else seterr("expected end");
        if (eval) pop_scope();
        lvkind = 0;
        return;
    }
    if (is_kw("return")) {
        next_tok();
        if (tok == T_SEP || tok == T_EOF ||
            is_kw("end") || is_kw("else") ||
            is_kw("elseif") || is_kw("catch") ||
            is_kw("finally")) {
            push_nothing();
        } else {
            parse_assign(eval, 1);
        }
        if (eval) flow = FLOW_RETURN;
        lvkind = 0;
        return;
    }
    if (is_kw("break")) {
        next_tok();
        if (eval) flow = FLOW_BREAK;
        push_nothing();
        return;
    }
    if (is_kw("continue")) {
        next_tok();
        if (eval) flow = FLOW_CONTINUE;
        push_nothing();
        return;
    }
    if (is_kw("local") || is_kw("global") ||
        is_kw("const")) {
        int mode;
        mode = is_kw("local") ? 1 :
               is_kw("global") ? 2 : 3;
        next_tok();
        if (is_kw("function")) {
            parse_function_def(eval, 0);
            return;
        }
        if (try_short_def(eval)) return;
        assignmode = mode;
        parse_assign(eval, 1);
        assignmode = 0;
        return;
    }
    if (is_kw("module") || is_kw("baremodule")) {
        next_tok();
        if (tok == T_ID) next_tok();
        parse_block(eval);
        vsp--;
        if (is_kw("end")) next_tok();
        push_nothing();
        lvkind = 0;
        return;
    }
    if (is_kw("import") || is_kw("using") ||
        is_kw("export")) {
        while (tok != T_SEP && tok != T_EOF &&
               !is_kw("end"))
            next_tok();
        push_nothing();
        return;
    }
    if (is_kw("abstract") || is_kw("primitive")) {
        while (!is_kw("end") && tok != T_EOF)
            next_tok();
        if (is_kw("end")) next_tok();
        push_nothing();
        return;
    }
    if (is_kw("macro")) {
        /* register like a function; @name expr
           evaluates the method on the value */
        next_tok();
        /* fall through to function-shaped parse */
        {
            int params[MAXPAR], ptypes[MAXPAR];
            int defpos[MAXPAR];
            char *defsrc[MAXPAR];
            int npar, vararg, nameid, bodypos, mid;
            char *bodysrc;
            nameid = tokname;
            if (tok == T_ID) next_tok();
            parse_params(params, ptypes, defpos,
                         defsrc, &npar, &vararg);
            skip_sep();
            bodypos = tokstart;
            bodysrc = src;
            parse_block(0);
            vsp--;
            if (is_kw("end")) next_tok();
            if (eval) {
                mid = register_method(nameid, params,
                                      ptypes, npar,
                                      vararg, bodypos,
                                      tokstart,
                                      bodysrc, 0);
                apply_defaults(mid, defpos, defsrc);
                push_val(V_FUNC, nameid, 0);
            } else {
                push_nothing();
            }
        }
        return;
    }
    if (is_kw("quote")) {
        int start, i;
        char text[32];
        next_tok();
        start = tokstart;
        parse_block(0);
        vsp--;
        i = 0;
        while (start + i < tokstart && i < 190 &&
               src[start + i]) {
            text[i] = src[start + i];
            i++;
        }
        text[i] = 0;
        if (is_kw("end")) next_tok();
        if (eval) push_str(text);
        else push_nothing();
        return;
    }
    if (try_short_def(eval)) return;
    parse_assign(eval, 1);
}

void parse_statement(int eval)
{
    int save_nl;
    save_nl = nl_sep;
    if (is_block_kw() || is_kw("mutable"))
        nl_sep = 1;
    parse_statement_inner(eval);
    nl_sep = save_nl;
}
