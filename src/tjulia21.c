/* tjulia21.c - Tiny Julia dispatch */
#include "tjulia.h"

extern int lastident;
/* ---- dispatch ---- */
int match_score(int want, int t, int a, int b)
{
    int got;
    got = type_id_of(t, a, b);
    if (want == TY_ANY) return 1;
    if (want == got) return 3;
    if (want == TY_INTEGER && got == V_INT) return 2;
    if (want == TY_NUMBER &&
        (got == V_INT || got == V_BOOL)) return 2;
    if (want == TY_ABSSTR && got == V_STR) return 2;
    if (want == TY_ABSARR &&
        (got == V_ARR || got == V_RANGE)) return 2;
    if (want == TY_FUNCTION && got == V_FUNC) return 2;
    return -100;
}
void exec_method(int mid, int base, int nargs)
{
    int i, j, save_nvar, save_level;
    int bound[MAXPAR];
    int pt[MAXPAR], pa[MAXPAR], pb[MAXPAR];
    int posidx, npos;
    int rt, ra, rb;
    int st[6];
    char ss[32];
    char *oldsrc;
    if (calldepth > 3) {
        seterr("StackOverflowError");
        vsp = base;
        push_nothing();
        return;
    }
    for (i = 0; i < MAXPAR; i++) {
        bound[i] = 0;
        pt[i] = V_NOTHING;
        pa[i] = 0;
        pb[i] = 0;
    }
    /* positional args */
    posidx = 0;
    npos = 0;
    for (i = 0; i < nargs; i++) {
        if (vsname[base + i] >= 0) continue;
        npos++;
        if (mvararg[mid] && posidx == mnpar[mid] - 1) {
            /* collect rest into tuple below */
            break;
        }
        if (posidx < mnpar[mid]) {
            pt[posidx] = vst[base + i];
            pa[posidx] = vsa[base + i];
            pb[posidx] = vsb[base + i];
            bound[posidx] = 1;
            posidx++;
        }
    }
    if (mvararg[mid] && mnpar[mid] > 0) {
        int arr, cnt;
        arr = new_array(1);
        cnt = 0;
        for (i = 0; i < nargs; i++) {
            if (vsname[base + i] >= 0) continue;
            cnt++;
            if (cnt > mnpar[mid] - 1)
                arr_push(arr, vst[base + i],
                         vsa[base + i], vsb[base + i]);
        }
        pt[mnpar[mid] - 1] = V_TUPLE;
        pa[mnpar[mid] - 1] = arr;
        pb[mnpar[mid] - 1] = 0;
        bound[mnpar[mid] - 1] = 1;
    }
    /* keyword args bind by parameter name */
    for (i = 0; i < nargs; i++) {
        if (vsname[base + i] < 0) continue;
        for (j = 0; j < mnpar[mid]; j++) {
            if (mparname[mid][j] == vsname[base + i]) {
                pt[j] = vst[base + i];
                pa[j] = vsa[base + i];
                pb[j] = vsb[base + i];
                bound[j] = 1;
            }
        }
    }
    save_nvar = nvar;
    save_level = curlevel;
    oldsrc = src;
    state_save(st, ss);
    push_scope();
    for (i = 0; i < mcapn[mid]; i++)
        bind_var(mcapname[mid][i], mcapt[mid][i],
                 mcapa[mid][i], mcapb[mid][i]);
    for (i = 0; i < mnpar[mid]; i++) {
        if (!bound[i] && mdefpos[mid][i] >= 0) {
            src = mdefsrc[mid][i];
            spos = mdefpos[mid][i];
            brdepth = 0;
            next_tok();
            parse_expr(1);
            pt[i] = vst[vsp - 1];
            pa[i] = vsa[vsp - 1];
            pb[i] = vsb[vsp - 1];
            vsp--;
            bound[i] = 1;
        }
        if (mparname[mid][i] >= 0)
            bind_var(mparname[mid][i], pt[i], pa[i],
                     pb[i]);
    }
    vsp = base;
    calldepth++;
    src = mbodysrc[mid];
    spos = mbodypos[mid];
    brdepth = 0;
    next_tok();
    if (mexpr[mid])
        parse_expr(1);
    else
        parse_block(1);
    rt = vst[vsp - 1]; ra = vsa[vsp - 1];
    rb = vsb[vsp - 1];
    vsp--;
    calldepth--;
    /* write back captures so closures can count */
    for (i = 0; i < mcapn[mid]; i++) {
        int vi;
        vi = find_var(mcapname[mid][i]);
        if (vi >= 0 && varlevel[vi] > save_level) {
            mcapt[mid][i] = vart[vi];
            mcapa[mid][i] = vara[vi];
            mcapb[mid][i] = varb[vi];
        }
    }
    if (flow == FLOW_RETURN) flow = FLOW_NONE;
    nvar = save_nvar;
    curlevel = save_level;
    state_restore(oldsrc, st, ss);
    vsp = base;
    push_val(rt, ra, rb);
}
