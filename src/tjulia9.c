/* tjulia9.c - Tiny Julia postfix/precedence */
#include "tjulia.h"

extern int lastident;
extern int inindex;
extern int curlen;
extern int norange;
extern int gen_forbidden;
extern int lastwasnum;
void parse_primary(int eval);
int parse_anon(int eval, int *params, int npar);
int parse_anon_block(int eval, int *params, int npar);
int try_generator_arg(int eval);
/* call argument list; callee already popped.
   Returns nargs; args on stack from base. */
int parse_call_args(int eval, int base)
{
    int nargs, save_nl;
    nargs = 0;
    save_nl = nl_sep;
    nl_sep = 0;
    expect_tok('(', "(");
    skip_sep();
    if (tok == ')') {
        next_tok();
        nl_sep = save_nl;
        return 0;
    }
    for (;;) {
        int kwname;
        kwname = -1;
        skip_sep();
        /* keyword argument name=value */
        if (tok == T_ID && !is_reserved()) {
            int st[6];
            char ss[32];
            char *oldsrc;
            int id;
            oldsrc = src;
            state_save(st, ss);
            id = tokname;
            next_tok();
            if (tok == '=') {
                kwname = id;
                next_tok();
            } else {
                state_restore(oldsrc, st, ss);
            }
        }
        if (kwname < 0 && !gen_forbidden &&
            try_generator_arg(eval)) {
            nargs++;
        } else {
            int save_nr;
            save_nr = norange;
            norange = 0;
            parse_assign(eval, 0);
            norange = save_nr;
            if (tok == T_ELLIPSIS) {
                int t, a, b, i;
                next_tok();
                t = vst[vsp - 1]; a = vsa[vsp - 1];
                b = vsb[vsp - 1];
                vsp--;
                if (eval && (t == V_ARR || t == V_TUPLE ||
                             t == V_RANGE)) {
                    int n;
                    n = coll_len(t, a, b);
                    for (i = 1; i <= n; i++) {
                        index_value(t, a, b, V_INT, i,
                                    0, 1);
                        nargs++;
                    }
                } else if (eval) {
                    push_val(t, a, b);
                    nargs++;
                } else {
                    push_nothing();
                    nargs++;
                }
            } else {
                nargs++;
            }
        }
        if (kwname >= 0 && vsp > base)
            vsname[vsp - 1] = kwname;
        skip_sep();
        if (tok == ',') { next_tok(); continue; }
        break;
    }
    expect_tok(')', ")");
    nl_sep = save_nl;
    return nargs;
}
