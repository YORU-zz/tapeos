/* tjulia60.c - Tiny Julia struct/if */
#include "tjulia.h"

extern int lastident;
void parse_struct_def(int eval, int mutable)
{
    int nameid, idx, i;
    next_tok(); /* struct */
    skip_sep();
    nameid = tokname;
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
    if (tok == T_SUBTYPE) {
        next_tok();
        if (tok == T_ID) next_tok();
    }
    idx = eval ? find_struct(nameid) : -1;
    if (eval && idx < 0) {
        if (nstruct >= MAXSTRUCT) {
            seterr("too many struct types");
            idx = 0;
        } else {
            idx = nstruct;
            nstruct++;
        }
    }
    if (eval && idx >= 0) {
        stname[idx] = nameid;
        stnfield[idx] = 0;
        stmutable[idx] = mutable;
    }
    for (;;) {
        skip_sep();
        if (is_kw("end") || tok == T_EOF) break;
        if (is_kw("function")) {
            parse_statement(0);
            vsp--;
            continue;
        }
        if (tok == T_ID && !is_reserved()) {
            int fname;
            fname = tokname;
            next_tok();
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
            if (tok == '=') {
                next_tok();
                parse_expr(0);
                vsp--;
            }
            if (eval && idx >= 0 &&
                stnfield[idx] < MAXFIELD) {
                stfield[idx][stnfield[idx]] = fname;
                stnfield[idx]++;
            }
        } else {
            next_tok();
        }
    }
    if (is_kw("end")) next_tok();
    (void)i;
    if (eval) push_val(V_FUNC, nameid, 0);
    else push_nothing();
    lvkind = 0;
}
void parse_if(int eval)
{
    int taken, have, rt, ra, rb;
    taken = 0;
    have = 0;
    rt = V_NOTHING; ra = 0; rb = 0;
    next_tok(); /* if */
    for (;;) {
        int cond, branch_eval;
        skip_sep();
        parse_expr(eval && !taken);
        cond = eval && !taken &&
               truthy(vst[vsp - 1], vsa[vsp - 1],
                      vsb[vsp - 1]);
        vsp--;
        branch_eval = eval && cond;
        parse_block(branch_eval);
        if (branch_eval) {
            rt = vst[vsp - 1]; ra = vsa[vsp - 1];
            rb = vsb[vsp - 1];
            have = 1;
            taken = 1;
        }
        vsp--;
        if (is_kw("elseif")) {
            next_tok();
            continue;
        }
        break;
    }
    if (is_kw("else")) {
        int branch_eval;
        next_tok();
        branch_eval = eval && !taken;
        parse_block(branch_eval);
        if (branch_eval) {
            rt = vst[vsp - 1]; ra = vsa[vsp - 1];
            rb = vsb[vsp - 1];
            have = 1;
        }
        vsp--;
    }
    if (is_kw("end")) next_tok();
    else seterr("expected end");
    (void)have;
    push_val(rt, ra, rb);
    lvkind = 0;
}
