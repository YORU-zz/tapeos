/* tjulia66.c - Tiny Julia comparison chain */
#include "tjulia.h"

extern int lastident;
extern int inindex;
extern int curlen;
extern int norange;
extern int gen_forbidden;
extern int lastwasnum;
void parse_prec(int minp, int eval);
static int cmp_op_tok2(void)
{
    return tok == T_EQEQ || tok == T_NEQ ||
           tok == '<' || tok == '>' ||
           tok == T_LE || tok == T_GE ||
           tok == T_EGAL || tok == T_NEGAL ||
           tok == T_BLT || tok == T_BGT ||
           tok == T_BLE || tok == T_BGE ||
           tok == T_BEQ || tok == T_BNE ||
           tok == T_SUBTYPE || tok == T_SUPERTYPE ||
           is_kw("in") || is_kw("isa");
}
void parse_cmp_chain(int eval, int op,
                     int first_isin, int first_isisa)
{

            int result, have;
            /* first cmp op already consumed;
               put it back by handling chain here:
               op/isin/isisa are re-derived below
               from saved values */
            result = 1;
            have = 0;
            /* chain loop with first op pending */
            {
                int first;
                first = 1;
                while (first || cmp_op_tok2()) {
                    int cop, isin, isisa;
                    if (first) {
                        cop = op;
                        isin = first_isin;
                        isisa = first_isisa;
                        first = 0;
                    } else {
                        cop = tok;
                        isin = is_kw("in");
                        isisa = is_kw("isa");
                        next_tok();
                        skip_sep();
                    }
                    parse_prec(7, eval);
                    if (isin) {
                        int lt, la, lb, rt, ra, rb;
                        int found, i, n;
                        rt = vst[vsp - 1];
                        ra = vsa[vsp - 1];
                        rb = vsb[vsp - 1];
                        lt = vst[vsp - 2];
                        la = vsa[vsp - 2];
                        lb = vsb[vsp - 2];
                        found = 0;
                        if (eval) {
                            if (rt == V_DICT) {
                                for (i = 0;
                                     i + 1 < alen[ra];
                                     i += 2)
                                    if (val_equal(
                                            lt, la, lb,
                                            aet[ra][i],
                                            aea[ra][i],
                                            aeb[ra][i]))
                                        found = 1;
                            } else if (rt == V_STR &&
                                       lt == V_STR) {
                                char *h, *nd;
                                int j;
                                h = &spool[ra];
                                nd = &spool[la];
                                for (i = 0; h[i]; i++) {
                                    j = 0;
                                    while (nd[j] &&
                                           h[i + j] ==
                                               nd[j])
                                        j++;
                                    if (!nd[j])
                                        found = 1;
                                }
                            } else {
                                n = coll_len(rt, ra, rb);
                                for (i = 1; i <= n;
                                     i++) {
                                    index_value(
                                        rt, ra, rb,
                                        V_INT, i, 0, 1);
                                    if (val_equal(
                                            lt, la, lb,
                                            vst[vsp - 1],
                                            vsa[vsp - 1],
                                            vsb[vsp - 1]))
                                        found = 1;
                                    vsp--;
                                }
                            }
                        }
                        if (!found) result = 0;
                        vst[vsp - 2] = rt;
                        vsa[vsp - 2] = ra;
                        vsb[vsp - 2] = rb;
                        vsp--;
                    } else if (isisa ||
                               cop == T_SUBTYPE ||
                               cop == T_SUPERTYPE) {
                        int lt, la, lb, rt, ra, rb;
                        int want, got, ok;
                        rt = vst[vsp - 1];
                        ra = vsa[vsp - 1];
                        rb = vsb[vsp - 1];
                        lt = vst[vsp - 2];
                        la = vsa[vsp - 2];
                        lb = vsb[vsp - 2];
                        ok = 0;
                        if (eval) {
                            if (isisa) {
                                want = rt == V_FUNC
                                    ? type_id_by_name(ra)
                                    : TY_ANY;
                                got = type_id_of(
                                    lt, la, lb);
                                ok = want == TY_ANY ||
                                    want == got ||
                                    (want == TY_INTEGER &&
                                     got == V_INT) ||
                                    (want == TY_NUMBER &&
                                     (got == V_INT ||
                                      got == V_BOOL)) ||
                                    (want == TY_ABSSTR &&
                                     got == V_STR) ||
                                    (want == TY_ABSARR &&
                                     (got == V_ARR ||
                                      got == V_RANGE)) ||
                                    (want ==
                                         TY_FUNCTION &&
                                     got == V_FUNC);
                            } else {
                                int lty, rty;
                                lty = lt == V_FUNC
                                    ? type_id_by_name(la)
                                    : TY_ANY;
                                rty = rt == V_FUNC
                                    ? type_id_by_name(ra)
                                    : TY_ANY;
                                if (cop ==
                                    T_SUPERTYPE) {
                                    int t;
                                    t = lty;
                                    lty = rty;
                                    rty = t;
                                }
                                ok = rty == TY_ANY ||
                                    lty == rty ||
                                    (rty ==
                                         TY_INTEGER &&
                                     lty == V_INT) ||
                                    (rty == TY_NUMBER &&
                                     (lty == V_INT ||
                                      lty ==
                                          TY_INTEGER ||
                                      lty == V_BOOL)) ||
                                    (rty == TY_ABSSTR &&
                                     lty == V_STR) ||
                                    (rty == TY_ABSARR &&
                                     lty == V_ARR);
                            }
                        }
                        if (!ok) result = 0;
                        vst[vsp - 2] = rt;
                        vsa[vsp - 2] = ra;
                        vsb[vsp - 2] = rb;
                        vsp--;
                    } else {
                        int rt, ra, rb;
                        rt = vst[vsp - 1];
                        ra = vsa[vsp - 1];
                        rb = vsb[vsp - 1];
                        apply_binop(cop, eval);
                        if (eval && !vsa[vsp - 1])
                            result = 0;
                        vsp--;
                        push_val(rt, ra, rb);
                    }
                    have = 1;
                }
            }
            (void)have;
            vsp--;
            if (eval) push_bool(result);
            else push_nothing();
}
