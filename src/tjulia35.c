/* tjulia35.c - Tiny Julia dispatch 2 */
#include "tjulia.h"

extern int lastident;
void exec_method(int mid, int base, int nargs);
int match_score(int want, int t, int a, int b);
int call_dispatch(int nameid, int base, int nargs,
                  int eval)
{
    int i, j, best, bestscore, npos;
    if (!eval) {
        vsp = base;
        push_nothing();
        return 1;
    }
    npos = 0;
    for (i = 0; i < nargs; i++)
        if (vsname[base + i] < 0) npos++;
    best = -1;
    bestscore = -1000;
    for (i = 0; i < nmeth; i++) {
        int score, required, ok;
        if (mname[i] != nameid) continue;
        required = 0;
        for (j = 0; j < mnpar[i]; j++)
            if (mdefpos[i][j] < 0 &&
                !(mvararg[i] && j == mnpar[i] - 1))
                required++;
        if (npos < required) continue;
        if (!mvararg[i] && npos > mnpar[i]) continue;
        score = 0;
        ok = 1;
        {
            int pi;
            pi = 0;
            for (j = 0; j < nargs; j++) {
                int want, sc;
                if (vsname[base + j] >= 0) continue;
                if (mvararg[i] &&
                    pi >= mnpar[i] - 1)
                    want = mpartype[i][mnpar[i] - 1];
                else if (pi < mnpar[i])
                    want = mpartype[i][pi];
                else
                    want = TY_ANY;
                sc = match_score(want, vst[base + j],
                                 vsa[base + j],
                                 vsb[base + j]);
                if (sc < 0) { ok = 0; break; }
                score += sc;
                pi++;
            }
        }
        if (!ok) continue;
        if (score >= bestscore) {
            bestscore = score;
            best = i;
        }
    }
    if (best >= 0) {
        exec_method(best, base, nargs);
        return 1;
    }
    /* struct constructor */
    i = find_struct(nameid);
    if (i >= 0) {
        int arr, k;
        arr = new_array(3);
        atype[arr] = i;
        k = 0;
        for (j = 0; j < nargs; j++) {
            if (vsname[base + j] >= 0) continue;
            arr_push(arr, vst[base + j],
                     vsa[base + j], vsb[base + j]);
            k++;
        }
        while (alen[arr] < stnfield[i])
            arr_push(arr, V_NOTHING, 0, 0);
        if (k > stnfield[i])
            seterr("too many fields");
        vsp = base;
        push_val(V_STRUCT, arr, 0);
        return 1;
    }
    /* operator function values */
    {
        char *nm;
        int op;
        nm = name_str(nameid);
        op = 0;
        if (s_eq(nm, "+")) op = '+';
        else if (s_eq(nm, "-")) op = '-';
        else if (s_eq(nm, "*")) op = '*';
        else if (s_eq(nm, "/")) op = '/';
        else if (s_eq(nm, "%")) op = '%';
        else if (s_eq(nm, "^")) op = '^';
        else if (s_eq(nm, "==")) op = T_EQEQ;
        else if (s_eq(nm, "!=")) op = T_NEQ;
        else if (s_eq(nm, "<")) op = '<';
        else if (s_eq(nm, ">")) op = '>';
        else if (s_eq(nm, "<=")) op = T_LE;
        else if (s_eq(nm, ">=")) op = T_GE;
        else if (s_eq(nm, "&")) op = '&';
        else if (s_eq(nm, "|")) op = '|';
        if (op && npos >= 2) {
            int t1, a1, b1, t2, a2, b2, ai, cnt;
            t1 = V_NOTHING; a1 = 0; b1 = 0;
            t2 = V_NOTHING; a2 = 0; b2 = 0;
            cnt = 0;
            for (ai = 0; ai < nargs; ai++) {
                if (vsname[base + ai] >= 0) continue;
                if (cnt == 0) {
                    t1 = vst[base + ai];
                    a1 = vsa[base + ai];
                    b1 = vsb[base + ai];
                } else if (cnt == 1) {
                    t2 = vst[base + ai];
                    a2 = vsa[base + ai];
                    b2 = vsb[base + ai];
                }
                cnt++;
            }
            vsp = base;
            scalar_binop(op, t1, a1, b1, t2, a2, b2);
            return 1;
        }
        if ((s_eq(nm, "-") || s_eq(nm, "!") ||
             s_eq(nm, "~")) && npos == 1) {
            int v;
            v = vsa[base];
            vsp = base;
            if (s_eq(nm, "-")) push_int(-v);
            else if (s_eq(nm, "!"))
                push_bool(!truthy(vst[base], v,
                                  vsb[base]));
            else push_int(~v);
            return 1;
        }
    }
    if (builtin_call(nameid, base, nargs)) return 1;
    {
        char buf[128];
        int p;
        p = 0;
        {
            char *pre;
            pre = "MethodError: no method matching ";
            while (pre[p]) { buf[p] = pre[p]; p++; }
        }
        {
            char *nm;
            int q;
            nm = name_str(nameid);
            q = 0;
            while (nm[q] && p < 110) buf[p++] = nm[q++];
        }
        buf[p++] = '(';
        for (j = 0; j < nargs && p < 120; j++) {
            char *tn;
            int q;
            if (j) { buf[p++] = ','; buf[p++] = ' '; }
            tn = type_name_of(vst[base + j],
                              vsa[base + j],
                              vsb[base + j]);
            q = 0;
            while (tn[q] && p < 124) buf[p++] = tn[q++];
        }
        buf[p++] = ')';
        buf[p] = 0;
        seterr(buf);
    }
    vsp = base;
    push_nothing();
    return 1;
}
