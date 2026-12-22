/* tjulia59.c - Tiny Julia try */
#include "tjulia.h"

extern int lastident;
void parse_try(int eval)
{
    int body_st[6], catch_st[6], fin_st[6],
        end_st[6];
    char body_ss[32], catch_ss[32], fin_ss[32],
        end_ss[32];
    char *body_src, *catch_src, *fin_src, *end_src;
    int catchvar, have_catch, have_fin;
    int rt, ra, rb;
    next_tok(); /* try */
    body_src = src;
    state_save(body_st, body_ss);
    parse_block(0);
    vsp--;
    have_catch = 0;
    have_fin = 0;
    catchvar = -1;
    catch_src = src;
    fin_src = src;
    if (is_kw("catch")) {
        have_catch = 1;
        next_tok();
        if (tok == T_ID && !is_reserved()) {
            catchvar = tokname;
            next_tok();
        }
        catch_src = src;
        state_save(catch_st, catch_ss);
        parse_block(0);
        vsp--;
    }
    if (is_kw("finally")) {
        have_fin = 1;
        next_tok();
        fin_src = src;
        state_save(fin_st, fin_ss);
        parse_block(0);
        vsp--;
    }
    end_src = src;
    state_save(end_st, end_ss);
    if (is_kw("end")) next_tok();
    else seterr("expected end");
    rt = V_NOTHING; ra = 0; rb = 0;
    if (eval) {
        int saveflow;
        state_restore(body_src, body_st, body_ss);
        parse_block(1);
        rt = vst[vsp - 1]; ra = vsa[vsp - 1];
        rb = vsb[vsp - 1];
        vsp--;
        if (err && have_catch && !haltflag) {
            char msg[128];
            s_copy(msg, errmsg, 128);
            err = 0;
            errmsg[0] = 0;
            push_scope();
            if (catchvar >= 0)
                bind_var(catchvar, V_STR,
                         spool_add(msg, s_len(msg)), 0);
            state_restore(catch_src, catch_st,
                          catch_ss);
            parse_block(1);
            rt = vst[vsp - 1]; ra = vsa[vsp - 1];
            rb = vsb[vsp - 1];
            vsp--;
            pop_scope();
        }
        if (have_fin) {
            saveflow = flow;
            flow = FLOW_NONE;
            state_restore(fin_src, fin_st, fin_ss);
            parse_block(1);
            vsp--;
            if (!flow) flow = saveflow;
        }
    }
    state_restore(end_src, end_st, end_ss);
    if (is_kw("end")) next_tok();
    push_val(rt, ra, rb);
    lvkind = 0;
}
