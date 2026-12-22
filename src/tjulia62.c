/* tjulia62.c - Tiny Julia array literal */
#include "tjulia.h"

extern int lastident;
extern int inindex;
extern int curlen;
extern int norange;
extern int gen_forbidden;
extern int lastwasnum;
void parse_array_literal(int eval)
{
    int st[6];
    char ss[32];
    char *oldsrc;
    next_tok();
    skip_sep();
    if (tok == ']') {
        next_tok();
        if (eval) push_val(V_ARR, new_array(0), 0);
        else push_nothing();
        return;
    }
    oldsrc = src;
    state_save(st, ss);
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
        parse_comprehension(eval, st, ss, oldsrc);
        expect_tok(']', "]");
        return;
    }
    state_restore(oldsrc, st, ss);
    {
        int base, n, arr, i, saw_semi;
        base = vsp;
        n = 0;
        saw_semi = 0;
        for (;;) {
            skip_sep();
            if (tok == ']') break;
            {
                int save_nr;
                save_nr = norange;
                norange = 0;
                parse_assign(eval, 0);
                norange = save_nr;
            }
            if (tok == T_ELLIPSIS) {
                next_tok();
                /* mark splat by wrapping: expand
                   now onto stack */
                {
                    int t, a, b, m, k;
                    t = vst[vsp - 1];
                    a = vsa[vsp - 1];
                    b = vsb[vsp - 1];
                    vsp--;
                    if (eval && coll_len(t, a, b) >= 0) {
                        m = coll_len(t, a, b);
                        for (k = 1; k <= m; k++) {
                            index_value(t, a, b,
                                        V_INT, k,
                                        0, 1);
                            n++;
                        }
                    } else {
                        push_nothing();
                        n++;
                    }
                }
            } else {
                n++;
            }
            if (tok == ',') {
                next_tok();
                continue;
            }
            if (tok == T_SEP) {
                /* ; row separator (newline is
                   suppressed inside brackets) */
                saw_semi = 1;
                next_tok();
                continue;
            }
            break;
        }
        expect_tok(']', "]");
        if (eval) {
            arr = new_array(0);
            for (i = 0; i < n; i++) {
                int t, a, b;
                t = vst[base + i];
                a = vsa[base + i];
                b = vsb[base + i];
                if (saw_semi &&
                    (t == V_ARR || t == V_TUPLE ||
                     t == V_RANGE)) {
                    int m, k;
                    m = coll_len(t, a, b);
                    for (k = 1; k <= m; k++) {
                        index_value(t, a, b, V_INT,
                                    k, 0, 1);
                        arr_push(arr, vst[vsp - 1],
                                 vsa[vsp - 1],
                                 vsb[vsp - 1]);
                        vsp--;
                    }
                } else {
                    arr_push(arr, t, a, b);
                }
            }
            vsp = base;
            push_val(V_ARR, arr, 0);
        } else {
            vsp = base;
            push_nothing();
        }
        lvkind = 0;
    }
    return;
}
