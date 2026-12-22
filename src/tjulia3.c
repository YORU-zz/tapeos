/* tjulia3.c - Tiny Julia primary/assign/anon/
   comprehension/macro */
#include "tjulia.h"

extern int lastident;
extern int inindex;
extern int curlen;
extern int norange;
extern int gen_forbidden;
extern int lastwasnum;
void parse_postfix(int eval);
void parse_pow(int eval);

int register_method(int nameid, int *params,
                    int *ptypes, int npar, int vararg,
                    int bodypos, int bodyend,
                    char *bodysrc, int isexpr)
{
    int i, j, mid;
    mid = -1;
    for (i = 0; i < nmeth; i++) {
        if (mname[i] == nameid &&
            mbodypos[i] == bodypos &&
            mbodysrc[i] == bodysrc &&
            mnpar[i] == npar) {
            int same;
            same = 1;
            for (j = 0; j < npar; j++)
                if (mpartype[i][j] != ptypes[j])
                    same = 0;
            if (same) { mid = i; break; }
        }
    }
    if (mid < 0) {
        if (nmeth >= MAXMETH) {
            seterr("too many methods");
            return 0;
        }
        mid = nmeth;
        nmeth++;
    }
    mname[mid] = nameid;
    mnpar[mid] = npar;
    mvararg[mid] = vararg;
    mbodypos[mid] = bodypos;
    mbodyend[mid] = bodyend;
    mbodysrc[mid] = bodysrc;
    mexpr[mid] = isexpr;
    for (j = 0; j < MAXPAR; j++) {
        mparname[mid][j] = j < npar ? params[j] : -1;
        mpartype[mid][j] = j < npar ? ptypes[j] : TY_ANY;
        if (j >= npar) {
            mdefpos[mid][j] = -1;
            mdefsrc[mid][j] = bodysrc;
        }
    }
    /* capture up to 3 enclosing local variables */
    mcapn[mid] = 0;
    for (i = nvar - 1; i >= 0 && mcapn[mid] < 3; i--) {
        int dup;
        if (varlevel[i] == 0) continue;
        dup = 0;
        for (j = 0; j < mcapn[mid]; j++)
            if (mcapname[mid][j] == varname[i])
                dup = 1;
        for (j = 0; j < npar; j++)
            if (params[j] == varname[i]) dup = 1;
        if (dup) continue;
        mcapname[mid][mcapn[mid]] = varname[i];
        mcapt[mid][mcapn[mid]] = vart[i];
        mcapa[mid][mcapn[mid]] = vara[i];
        mcapb[mid][mcapn[mid]] = varb[i];
        mcapn[mid]++;
    }
    return mid;
}
/* anon function, body is one expression;
   current token is body start */
int parse_anon(int eval, int *params, int npar)
{
    int ptypes[MAXPAR];
    int i, bodypos, mid;
    char *bodysrc;
    for (i = 0; i < MAXPAR; i++) ptypes[i] = TY_ANY;
    bodypos = tokstart;
    bodysrc = src;
    parse_expr(0);
    vsp--;
    if (!eval) { push_nothing(); return -1; }
    mid = register_method(intern("##anon"), params,
                          ptypes, npar, 0, bodypos,
                          tokstart, bodysrc, 1);
    push_val(V_FUNC, mid, 1);
    lvkind = 0;
    return mid;
}
/* anon function, body is a block ending at end;
   current token is body start (after do params) */
int parse_anon_block(int eval, int *params, int npar)
{
    int ptypes[MAXPAR];
    int i, bodypos, mid;
    char *bodysrc;
    for (i = 0; i < MAXPAR; i++) ptypes[i] = TY_ANY;
    bodypos = tokstart;
    bodysrc = src;
    parse_block(0);
    vsp--;
    if (is_kw("end")) next_tok();
    else seterr("expected end");
    if (!eval) { push_nothing(); return -1; }
    mid = register_method(intern("##anon"), params,
                          ptypes, npar, 0, bodypos,
                          tokstart, bodysrc, 0);
    push_val(V_FUNC, mid, 1);
    lvkind = 0;
    return mid;
}
/* comprehension: expr state saved in st/ss,
   current token is 'for'.  Leaves array value.
   Terminator (] or )) is not consumed. */
int parse_comprehension(int eval, int *st, char *ss,
                        char *exprsrc)
{
    int vars[2];
    int nvars;
    int it, ia, ib;
    int cond_st[6];
    char cond_ss[32];
    char *cond_src;
    int have_cond;
    int end_st[6];
    char end_ss[32];
    char *end_src;
    int out, i, n;
    next_tok(); /* for */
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
    parse_expr(eval);
    it = vst[vsp - 1]; ia = vsa[vsp - 1];
    ib = vsb[vsp - 1];
    vsp--;
    have_cond = 0;
    cond_src = src;
    if (is_kw("if")) {
        next_tok();
        have_cond = 1;
        cond_src = src;
        state_save(cond_st, cond_ss);
        parse_expr(0);
        vsp--;
    }
    end_src = src;
    state_save(end_st, end_ss);
    out = new_array(0);
    if (eval && !err) {
        n = coll_len(it, ia, ib);
        if (n < 0) {
            seterr("not iterable");
            n = 0;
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
            if (have_cond) {
                int ok;
                state_restore(cond_src, cond_st,
                              cond_ss);
                parse_expr(1);
                ok = truthy(vst[vsp - 1],
                            vsa[vsp - 1],
                            vsb[vsp - 1]);
                vsp--;
                if (!ok) continue;
            }
            state_restore(exprsrc, st, ss);
            parse_expr(1);
            arr_push(out, vst[vsp - 1], vsa[vsp - 1],
                     vsb[vsp - 1]);
            vsp--;
        }
        pop_scope();
    }
    state_restore(end_src, end_st, end_ss);
    push_val(V_ARR, out, 0);
    lvkind = 0;
    return 1;
}
int try_generator_arg(int eval)
{
    int st[6];
    char ss[32];
    char *oldsrc;
    if (is_block_kw() || is_reserved()) return 0;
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
        return 1;
    }
    state_restore(oldsrc, st, ss);
    return 0;
}
