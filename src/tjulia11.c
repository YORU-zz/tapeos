/* tjulia11.c - Tiny Julia for/while/try/statement/dispatch */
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
/* iterate value, binding vars, executing body
   span (state) each time */
static void for_iterate(int eval, int *vars, int nvars,
                        int it, int ia, int ib,
                        int *body_st, char *body_ss,
                        char *body_src)
{
    int i, n;
    if (!eval) return;
    n = coll_len(it, ia, ib);
    if (n < 0) {
        seterr("not iterable");
        return;
    }
    push_scope();
    for (i = 1; i <= n && !err && !haltflag; i++) {
        index_value(it, ia, ib, V_INT, i, 0, 1);
        if (nvars == 2 &&
            (vst[vsp - 1] == V_TUPLE ||
             vst[vsp - 1] == V_ARR)) {
            int at, aa, ab;
            at = vst[vsp - 1]; aa = vsa[vsp - 1];
            ab = vsb[vsp - 1];
            vsp--;
            index_value(at, aa, ab, V_INT, 1, 0, 1);
            bind_var(vars[0], vst[vsp - 1],
                     vsa[vsp - 1], vsb[vsp - 1]);
            vsp--;
            index_value(at, aa, ab, V_INT, 2, 0, 1);
            bind_var(vars[1], vst[vsp - 1],
                     vsa[vsp - 1], vsb[vsp - 1]);
            vsp--;
        } else if (nvars >= 1) {
            bind_var(vars[0], vst[vsp - 1],
                     vsa[vsp - 1], vsb[vsp - 1]);
            vsp--;
        } else {
            vsp--;
        }
        state_restore(body_src, body_st, body_ss);
        parse_block(1);
        vsp--;
        if (flow == FLOW_BREAK) {
            flow = FLOW_NONE;
            break;
        }
        if (flow == FLOW_CONTINUE)
            flow = FLOW_NONE;
        if (flow == FLOW_RETURN) break;
    }
    pop_scope();
}
void parse_for(int eval)
{
    int vars[2], nvars;
    int it, ia, ib;
    int body_st[6], end_st[6];
    char body_ss[32], end_ss[32];
    char *body_src, *end_src;
    next_tok(); /* for */
    skip_sep();
    nvars = 0;
    if (tok == '(') {
        next_tok();
        while (tok == T_ID && nvars < 2) {
            vars[nvars++] = tokname;
            next_tok();
            if (tok == ',') next_tok();
            else break;
        }
        expect_tok(')', ")");
    } else if (tok == T_ID) {
        vars[nvars++] = tokname;
        next_tok();
    }
    if (is_kw("in") || tok == '=') next_tok();
    else seterr("expected in");
    skip_sep();
    parse_expr(eval);
    it = vst[vsp - 1]; ia = vsa[vsp - 1];
    ib = vsb[vsp - 1];
    vsp--;
    /* second iterator: for i in xs, j in ys
       (nested; ys evaluated per outer item is
       not supported: evaluated once here with
       outer var unbound, documented) */
    if (tok == ',') {
        /* treat as nested for by rewriting: parse
           rest as a for statement inside body is
           complex; support by recursion on the
           remaining spec as body prefix */
        int vars2[2], nvars2, it2, ia2, ib2;
        next_tok();
        skip_sep();
        nvars2 = 0;
        if (tok == T_ID) {
            vars2[nvars2++] = tokname;
            next_tok();
        }
        if (is_kw("in") || tok == '=') next_tok();
        parse_expr(eval);
        it2 = vst[vsp - 1]; ia2 = vsa[vsp - 1];
        ib2 = vsb[vsp - 1];
        vsp--;
        body_src = src;
        state_save(body_st, body_ss);
        parse_block(0);
        vsp--;
        end_src = src;
        state_save(end_st, end_ss);
        if (is_kw("end")) next_tok();
        if (eval && !err) {
            int i, n;
            n = coll_len(it, ia, ib);
            push_scope();
            for (i = 1; i <= n && !err && !haltflag;
                 i++) {
                index_value(it, ia, ib, V_INT, i, 0, 1);
                if (nvars >= 1)
                    bind_var(vars[0], vst[vsp - 1],
                             vsa[vsp - 1],
                             vsb[vsp - 1]);
                vsp--;
                for_iterate(1, vars2, nvars2, it2, ia2,
                            ib2, body_st, body_ss,
                            body_src);
                if (flow) break;
            }
            pop_scope();
        }
        state_restore(end_src, end_st, end_ss);
        if (is_kw("end")) next_tok();
        push_nothing();
        lvkind = 0;
        return;
    }
    body_src = src;
    state_save(body_st, body_ss);
    parse_block(0);
    vsp--;
    end_src = src;
    state_save(end_st, end_ss);
    if (is_kw("end")) next_tok();
    else seterr("expected end");
    for_iterate(eval, vars, nvars, it, ia, ib,
                body_st, body_ss, body_src);
    state_restore(end_src, end_st, end_ss);
    if (is_kw("end")) next_tok();
    push_nothing();
    lvkind = 0;
}
void parse_while(int eval)
{
    int cond_st[6], body_st[6], end_st[6];
    char cond_ss[32], body_ss[32], end_ss[32];
    char *cond_src, *body_src, *end_src;
    int guard;
    next_tok(); /* while */
    skip_sep();
    cond_src = src;
    state_save(cond_st, cond_ss);
    parse_expr(0);
    vsp--;
    body_src = src;
    state_save(body_st, body_ss);
    parse_block(0);
    vsp--;
    end_src = src;
    state_save(end_st, end_ss);
    if (is_kw("end")) next_tok();
    else seterr("expected end");
    guard = 0;
    while (eval && !err && !haltflag) {
        int cond;
        if (++guard > 100000) {
            seterr("loop limit");
            break;
        }
        state_restore(cond_src, cond_st, cond_ss);
        parse_expr(1);
        cond = truthy(vst[vsp - 1], vsa[vsp - 1],
                      vsb[vsp - 1]);
        vsp--;
        if (!cond) break;
        state_restore(body_src, body_st, body_ss);
        parse_block(1);
        vsp--;
        if (flow == FLOW_BREAK) {
            flow = FLOW_NONE;
            break;
        }
        if (flow == FLOW_CONTINUE)
            flow = FLOW_NONE;
        if (flow == FLOW_RETURN) break;
    }
    state_restore(end_src, end_st, end_ss);
    if (is_kw("end")) next_tok();
    push_nothing();
    lvkind = 0;
}
