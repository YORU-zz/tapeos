/* tjulia64.c - Tiny Julia postfix */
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
int parse_call_args(int eval, int base);
void parse_postfix(int eval)
{
    int saveident;
    parse_primary(eval);
    saveident = lastident;
    for (;;) {
        if (tok == '(') {
            int ft, fa, fb, base, nargs;
            ft = vst[vsp - 1]; fa = vsa[vsp - 1];
            fb = vsb[vsp - 1];
            vsp--;
            base = vsp;
            nargs = parse_call_args(eval, base);
            /* do block: f(args) do x ... end */
            if (is_kw("do")) {
                int params[MAXPAR];
                int npar, i;
                next_tok();
                npar = 0;
                if (tok != T_SEP && !is_kw("end")) {
                    for (;;) {
                        if (tok == T_ID && npar < MAXPAR)
                            params[npar++] = tokname;
                        next_tok();
                        if (tok == ',') {
                            next_tok();
                            continue;
                        }
                        break;
                    }
                }
                skip_sep();
                parse_anon_block(eval, params, npar);
                /* insert anon as first argument */
                {
                    int at, aa, ab;
                    at = vst[vsp - 1]; aa = vsa[vsp - 1];
                    ab = vsb[vsp - 1];
                    for (i = vsp - 1; i > base; i--) {
                        vst[i] = vst[i - 1];
                        vsa[i] = vsa[i - 1];
                        vsb[i] = vsb[i - 1];
                        vsname[i] = vsname[i - 1];
                    }
                    vst[base] = at;
                    vsa[base] = aa;
                    vsb[base] = ab;
                    vsname[base] = -1;
                    nargs++;
                }
            }
            call_value(ft, fa, fb, base, nargs, eval);
            lvkind = 0;
            saveident = -1;
        } else if (tok == '[') {
            int ct, ca, cb, base, nidx, save_len,
                save_in;
            ct = vst[vsp - 1]; ca = vsa[vsp - 1];
            cb = vsb[vsp - 1];
            vsp--;
            next_tok();
            base = vsp;
            nidx = 0;
            save_len = curlen;
            save_in = inindex;
            curlen = eval ? coll_len(ct, ca, cb) : 0;
            if (curlen < 0) curlen = 0;
            inindex++;
            skip_sep();
            if (tok == ':') {
                /* a[:] whole copy / a[1:end] form
                   is a range expr; bare colon */
                next_tok();
                if (eval)
                    make_range(1, 1, curlen);
                else
                    push_nothing();
                nidx = 1;
            } else if (tok != ']') {
                for (;;) {
                    int save_nr;
                    save_nr = norange;
                    norange = 0;
                    parse_assign(eval, 0);
                    norange = save_nr;
                    nidx++;
                    skip_sep();
                    if (tok == ',') {
                        next_tok();
                        continue;
                    }
                    break;
                }
            }
            inindex = save_in;
            curlen = save_len;
            expect_tok(']', "]");
            /* chained indexing for a[i,j] */
            {
                int i;
                int it, ia, ib;
                /* first index is at base */
                it = vst[base]; ia = vsa[base];
                ib = vsb[base];
                /* shift remaining indices down */
                for (i = base; i + 1 < vsp; i++) {
                    vst[i] = vst[i + 1];
                    vsa[i] = vsa[i + 1];
                    vsb[i] = vsb[i + 1];
                }
                vsp--;
                index_value(ct, ca, cb, it, ia, ib,
                            eval);
                lvkind = 2;
                lvt = ct; lva = ca; lvb = cb;
                lvit = it; livia = ia; livib = ib;
                for (i = 1; i < nidx; i++) {
                    int nt, na, nb;
                    /* next index now at base */
                    it = vst[base]; ia = vsa[base];
                    ib = vsb[base];
                    {
                        int j;
                        for (j = base; j + 1 < vsp - 1;
                             j++) {
                            vst[j] = vst[j + 1];
                            vsa[j] = vsa[j + 1];
                            vsb[j] = vsb[j + 1];
                        }
                    }
                    vsp--;
                    nt = vst[vsp - 1]; na = vsa[vsp - 1];
                    nb = vsb[vsp - 1];
                    vsp--;
                    index_value(nt, na, nb, it, ia, ib,
                                eval);
                    lvkind = 2;
                    lvt = nt; lva = na; lvb = nb;
                    lvit = it; livia = ia; livib = ib;
                }
            }
            saveident = -1;
        } else if (tok == '.') {
            next_tok();
            if (tok == '(') {
                /* broadcast call f.(args) */
                int ft, fa, fb, base, nargs, i, n, out;
                ft = vst[vsp - 1]; fa = vsa[vsp - 1];
                fb = vsb[vsp - 1];
                vsp--;
                base = vsp;
                nargs = parse_call_args(eval, base);
                if (!eval || nargs < 1) {
                    vsp = base;
                    push_nothing();
                } else {
                    n = coll_len(vst[base], vsa[base],
                                 vsb[base]);
                    if (n < 0) {
                        call_value(ft, fa, fb, base,
                                   nargs, eval);
                    } else {
                        /* save extra args */
                        int et[MAXPAR], ea[MAXPAR],
                            eb[MAXPAR], ne, j;
                        ne = nargs - 1;
                        if (ne > MAXPAR) ne = MAXPAR;
                        for (j = 0; j < ne; j++) {
                            et[j] = vst[base + 1 + j];
                            ea[j] = vsa[base + 1 + j];
                            eb[j] = vsb[base + 1 + j];
                        }
                        out = new_array(0);
                        {
                            int ct2, ca2, cb2;
                            ct2 = vst[base];
                            ca2 = vsa[base];
                            cb2 = vsb[base];
                        for (i = 1; i <= n; i++) {
                            int at, aa, ab;
                            index_value(ct2, ca2, cb2,
                                        V_INT, i, 0, 1);
                            at = vst[vsp - 1];
                            aa = vsa[vsp - 1];
                            ab = vsb[vsp - 1];
                            vsp = base;
                            push_val(at, aa, ab);
                            for (j = 0; j < ne; j++)
                                push_val(et[j], ea[j],
                                         eb[j]);
                            call_value(ft, fa, fb, base,
                                       1 + ne, 1);
                            arr_push(out, vst[vsp - 1],
                                     vsa[vsp - 1],
                                     vsb[vsp - 1]);
                            vsp = base;
                        }
                        }
                        push_val(V_ARR, out, 0);
                    }
                }
                lvkind = 0;
            } else if (tok == T_ID) {
                int ct, ca, cb, fname;
                fname = tokname;
                next_tok();
                ct = vst[vsp - 1]; ca = vsa[vsp - 1];
                cb = vsb[vsp - 1];
                vsp--;
                field_value(ct, ca, cb, fname, eval);
                lvkind = 3;
                lvt = ct; lva = ca; lvb = cb;
                lvname = fname;
            } else if (tok == T_INT) {
                int ct, ca, cb, idx;
                idx = tokval;
                next_tok();
                ct = vst[vsp - 1]; ca = vsa[vsp - 1];
                cb = vsb[vsp - 1];
                vsp--;
                index_value(ct, ca, cb, V_INT, idx, 0,
                            eval);
                lvkind = 0;
            } else {
                seterr("expected field name");
                push_nothing();
            }
            saveident = -1;
        } else if (tok == T_DCOLON) {
            int tname;
            next_tok();
            tname = tokname;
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
            if (eval && tname >= 0) {
                int want, got;
                want = type_id_by_name(tname);
                got = type_id_of(vst[vsp - 1],
                                 vsa[vsp - 1],
                                 vsb[vsp - 1]);
                if (want != TY_ANY && want != got &&
                    !(want == TY_INTEGER &&
                      got == V_INT) &&
                    !(want == TY_NUMBER &&
                      (got == V_INT || got == V_BOOL)) &&
                    !(want == TY_ABSSTR && got == V_STR) &&
                    !(want == TY_ABSARR &&
                      (got == V_ARR || got == V_RANGE)))
                    seterr2("TypeError: expected ",
                            name_str(tname));
            }
            saveident = -1;
        } else if (tok == '\'') {
            /* transpose: identity for 1-D here */
            next_tok();
            saveident = -1;
        } else {
            break;
        }
    }
    lastident = saveident;
}
