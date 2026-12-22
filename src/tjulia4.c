/* tjulia4.c - Tiny Julia statements + dispatch */
#include "tjulia.h"

extern int lastident;
int parse_anon_block(int eval, int *params, int npar);

static int block_terminator(void)
{
    return tok == T_EOF || is_kw("end") ||
           is_kw("else") || is_kw("elseif") ||
           is_kw("catch") || is_kw("finally");
}
void parse_block(int eval)
{
    int base, save_nl;
    save_nl = nl_sep;
    nl_sep = 1;
    base = vsp;
    push_nothing();
    for (;;) {
        skip_sep();
        if (block_terminator()) break;
        parse_statement(eval);
        raise_pending();
        /* replace previous value */
        vst[base] = vst[vsp - 1];
        vsa[base] = vsa[vsp - 1];
        vsb[base] = vsb[vsp - 1];
        vsp = base + 1;
        if (flow || haltflag || err) {
            int saveflow;
            saveflow = flow;
            /* skip rest of block */
            for (;;) {
                skip_sep();
                if (block_terminator()) break;
                parse_statement(0);
                vsp = base + 1;
            }
            flow = saveflow;
            break;
        }
    }
    nl_sep = save_nl;
}
/* parse parameter list; '(' is current token.
   defpos/defsrc filled for defaults. */
void parse_params(int *params, int *ptypes,
                         int *defpos, char **defsrc,
                         int *npar, int *vararg)
{
    int i;
    *npar = 0;
    *vararg = 0;
    for (i = 0; i < MAXPAR; i++) {
        params[i] = -1;
        ptypes[i] = TY_ANY;
        defpos[i] = -1;
        defsrc[i] = src;
    }
    expect_tok('(', "(");
    skip_sep();
    if (tok == ')') { next_tok(); return; }
    for (;;) {
        skip_sep();
        if (tok == ')') { next_tok(); break; }
        if (tok == T_SEP) { next_tok(); continue; }
        if (*npar >= MAXPAR) {
            seterr("too many parameters");
            break;
        }
        if (tok == T_DCOLON) {
            /* anonymous typed parameter */
            params[*npar] = intern("##arg");
            next_tok();
            if (tok == T_ID) {
                ptypes[*npar] = type_id_by_name(tokname);
                next_tok();
            }
        } else if (tok == '(') {
            /* tuple parameter: bound whole */
            params[*npar] = intern("##tuple");
            {
                int nest;
                nest = 1;
                next_tok();
                while (nest > 0 && tok != T_EOF) {
                    if (tok == '(') nest++;
                    if (tok == ')') nest--;
                    next_tok();
                }
            }
        } else if (tok == T_ID) {
            params[*npar] = tokname;
            next_tok();
            if (tok == T_DCOLON) {
                next_tok();
                if (tok == T_ID) {
                    ptypes[*npar] =
                        type_id_by_name(tokname);
                    next_tok();
                    if (tok == '{') {
                        int nest;
                        nest = 1;
                        next_tok();
                        while (nest > 0 && tok != T_EOF) {
                            if (tok == '{') nest++;
                            if (tok == '}') nest--;
                            next_tok();
                        }
                    }
                }
            }
        } else {
            seterr("bad parameter");
            next_tok();
        }
        if (tok == T_ELLIPSIS) {
            *vararg = 1;
            next_tok();
        }
        if (tok == '=') {
            next_tok();
            skip_sep();
            defpos[*npar] = tokstart;
            defsrc[*npar] = src;
            parse_expr(0);
            vsp--;
        }
        (*npar)++;
        skip_sep();
        if (tok == ',') { next_tok(); continue; }
        if (tok == ')') { next_tok(); break; }
        if (tok == T_SEP) { next_tok(); continue; }
        break;
    }
}
void skip_where(void)
{
    if (!is_kw("where")) return;
    next_tok();
    if (tok == '{') {
        int nest;
        nest = 1;
        next_tok();
        while (nest > 0 && tok != T_EOF) {
            if (tok == '{') nest++;
            if (tok == '}') nest--;
            next_tok();
        }
    } else {
        /* where T, where T <: Real, where T<:Real */
        while (tok == T_ID || tok == T_SUBTYPE ||
               tok == ',')
            next_tok();
    }
}
void skip_return_type(void)
{
    if (tok == T_DCOLON) {
        next_tok();
        if (tok == T_ID) next_tok();
        if (tok == '{') {
            int nest;
            nest = 1;
            next_tok();
            while (nest > 0 && tok != T_EOF) {
                if (tok == '{') nest++;
                if (tok == '}') nest--;
                next_tok();
            }
        }
    }
}
void apply_defaults(int mid, int *defpos,
                           char **defsrc)
{
    int i;
    for (i = 0; i < MAXPAR; i++) {
        mdefpos[mid][i] = defpos[i];
        mdefsrc[mid][i] = defsrc[i];
    }
}
void parse_function_def(int eval, int short_ok)
{
    int params[MAXPAR], ptypes[MAXPAR];
    int defpos[MAXPAR];
    char *defsrc[MAXPAR];
    int npar, vararg, nameid, bodypos, mid, isexpr;
    char *bodysrc;
    (void)short_ok;
    next_tok(); /* function */
    skip_sep();
    nameid = -1;
    if (tok == T_ID && !is_reserved()) {
        nameid = tokname;
        next_tok();
    }
    if (tok == '(') {
        parse_params(params, ptypes, defpos, defsrc,
                      &npar, &vararg);
    } else {
        /* function f end : generic declaration */
        npar = 0;
        vararg = 0;
        skip_sep();
        if (is_kw("end")) next_tok();
        if (eval && nameid >= 0)
            push_val(V_FUNC, nameid, 0);
        else
            push_nothing();
        return;
    }
    skip_return_type();
    skip_where();
    skip_sep();
    bodypos = tokstart;
    bodysrc = src;
    isexpr = 0;
    parse_block(0);
    vsp--;
    if (is_kw("end")) next_tok();
    else seterr("expected end");
    if (!eval) { push_nothing(); return; }
    if (nameid < 0) {
        mid = register_method(intern("##anon"),
                              params, ptypes, npar,
                              vararg, bodypos, tokstart,
                              bodysrc, isexpr);
        apply_defaults(mid, defpos, defsrc);
        push_val(V_FUNC, mid, 1);
    } else {
        mid = register_method(nameid, params, ptypes,
                              npar, vararg, bodypos,
                              tokstart, bodysrc, isexpr);
        apply_defaults(mid, defpos, defsrc);
        push_val(V_FUNC, nameid, 0);
    }
    lvkind = 0;
}
/* speculative short function definition at
   statement start; returns 1 if consumed */
int try_short_def(int eval)
{
    int st[6];
    char ss[32];
    char *oldsrc;
    int params[MAXPAR], ptypes[MAXPAR];
    int defpos[MAXPAR];
    char *defsrc[MAXPAR];
    int npar, vararg, nameid, bodypos, mid;
    char *bodysrc;
    int saveerr;
    if (tok != T_ID || is_reserved()) return 0;
    oldsrc = src;
    state_save(st, ss);
    saveerr = err;
    err = 0;
    nameid = tokname;
    next_tok();
    if (tok != '(') {
        state_restore(oldsrc, st, ss);
        err = saveerr;
        return 0;
    }
    parse_params(params, ptypes, defpos, defsrc,
                  &npar, &vararg);
    skip_return_type();
    skip_where();
    if (tok != '=') {
        state_restore(oldsrc, st, ss);
        err = saveerr;
        return 0;
    }
    err = saveerr;
    next_tok();
    skip_sep();
    bodypos = tokstart;
    bodysrc = src;
    parse_expr(0);
    vsp--;
    if (eval) {
        mid = register_method(nameid, params, ptypes,
                              npar, vararg, bodypos,
                              tokstart, bodysrc, 1);
        apply_defaults(mid, defpos, defsrc);
        push_val(V_FUNC, nameid, 0);
    } else {
        push_nothing();
    }
    lvkind = 0;
    return 1;
}
