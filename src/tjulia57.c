/* src/tjulia57.c - Tiny Julia builtins (split) */
#include "tjulia.h"

int builtin_call8(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
int cmp_vals(int t1, int a1, int b1, int t2, int a2, int b2);
void sort_array(int arr, int rev);
int copy_array(int t, int a, int b);
void call1(int ft, int fa, int fb, int t, int a, int b, int base);
int builtin_call18(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "map") || s_eq(s, "broadcast") ||
        s_eq(s, "filter") || s_eq(s, "filter!") ||
        s_eq(s, "map!") || s_eq(s, "foreach") ||
        s_eq(s, "count") || s_eq(s, "findfirst") ||
        s_eq(s, "findall") || s_eq(s, "any") ||
        s_eq(s, "all")) {
        int ft, fa, fb, ct, ca, cb, n, k, arr;
        int has_func;
        has_func = np >= 2 &&
                   (vst[a0] == V_FUNC);
        if (s_eq(s, "count") || s_eq(s, "any") ||
            s_eq(s, "all")) {
            if (np == 1) has_func = 0;
        }
        if (has_func) {
            ft = vst[a0]; fa = vsa[a0]; fb = vsb[a0];
            ct = vst[a1]; ca = vsa[a1]; cb = vsb[a1];
        } else {
            ft = V_NOTHING; fa = 0; fb = 0;
            ct = vst[a0]; ca = vsa[a0]; cb = vsb[a0];
        }
        n = coll_len(ct, ca, cb);
        if (n < 0) n = 0;
        arr = new_array(0);
        {
            int cnt, found;
            cnt = 0;
            found = 0;
            for (k = 1; k <= n && !err; k++) {
                int t, a, b, rt, ra, rb;
                index_value(ct, ca, cb, V_INT, k, 0, 1);
                t = vst[vsp - 1]; a = vsa[vsp - 1];
                b = vsb[vsp - 1];
                vsp--;
                if (has_func) {
                    call1(ft, fa, fb, t, a, b, base);
                    rt = vst[vsp - 1]; ra = vsa[vsp - 1];
                    rb = vsb[vsp - 1];
                    vsp = base;
                } else {
                    rt = t; ra = a; rb = b;
                }
                if (s_eq(s, "map") ||
                    s_eq(s, "broadcast")) {
                    arr_push(arr, rt, ra, rb);
                } else if (s_eq(s, "map!")) {
                    if (ct == V_ARR && k <= alen[ca]) {
                        aet[ca][k - 1] = rt;
                        aea[ca][k - 1] = ra;
                        aeb[ca][k - 1] = rb;
                    }
                } else if (s_eq(s, "filter") ||
                           s_eq(s, "filter!")) {
                    if (truthy(rt, ra, rb))
                        arr_push(arr, t, a, b);
                } else if (s_eq(s, "count")) {
                    if (truthy(rt, ra, rb)) cnt++;
                } else if (s_eq(s, "any")) {
                    if (truthy(rt, ra, rb)) found = 1;
                } else if (s_eq(s, "all")) {
                    if (!truthy(rt, ra, rb)) found = 1;
                } else if (s_eq(s, "findfirst")) {
                    if (!found && truthy(rt, ra, rb)) {
                        found = k;
                    }
                } else if (s_eq(s, "findall")) {
                    if (truthy(rt, ra, rb))
                        arr_push(arr, V_INT, k, 0);
                }
            }
            if (s_eq(s, "foreach")) {
                ret1(base, V_NOTHING, 0, 0);
            } else if (s_eq(s, "count")) {
                ret1(base, V_INT, cnt, 0);
            } else if (s_eq(s, "any")) {
                ret1(base, V_BOOL, found, 0);
            } else if (s_eq(s, "all")) {
                ret1(base, V_BOOL, !found, 0);
            } else if (s_eq(s, "findfirst")) {
                if (found)
                    ret1(base, V_INT, found, 0);
                else
                    ret1(base, V_NOTHING, 0, 0);
            } else if (s_eq(s, "filter!")) {
                /* replace contents */
                if (ct == V_ARR) {
                    alen[ca] = 0;
                    for (i = 0; i < alen[arr]; i++)
                        arr_push(ca, aet[arr][i],
                                 aea[arr][i],
                                 aeb[arr][i]);
                    ret1(base, V_ARR, ca, 0);
                } else {
                    ret1(base, V_ARR, arr, 0);
                }
            } else if (s_eq(s, "map!")) {
                ret1(base, V_ARR, ca, 0);
            } else {
                ret1(base, V_ARR, arr, 0);
            }
        }
        return 1;
    }
    if (s_eq(s, "reduce") || s_eq(s, "foldl")) {
        int ft, fa, fb, ct, ca, cb, n, k, kw;
        int at, aa, ab, have;
        ft = vst[a0]; fa = vsa[a0]; fb = vsb[a0];
        ct = vst[a1]; ca = vsa[a1]; cb = vsb[a1];
        kw = kwarg(base, nargs, "init");
        have = 0;
        at = V_NOTHING; aa = 0; ab = 0;
        if (kw >= 0) {
            at = vst[kw]; aa = vsa[kw]; ab = vsb[kw];
            have = 1;
        }
        n = coll_len(ct, ca, cb);
        for (k = 1; k <= n && !err; k++) {
            int t, a, b;
            index_value(ct, ca, cb, V_INT, k, 0, 1);
            t = vst[vsp - 1]; a = vsa[vsp - 1];
            b = vsb[vsp - 1];
            vsp--;
            if (!have) {
                at = t; aa = a; ab = b;
                have = 1;
                continue;
            }
            vsp = base;
            push_val(at, aa, ab);
            push_val(t, a, b);
            call_value(ft, fa, fb, base, 2, 1);
            at = vst[vsp - 1]; aa = vsa[vsp - 1];
            ab = vsb[vsp - 1];
            vsp = base;
        }
        ret1(base, at, aa, ab);
        return 1;
    }
    return builtin_call8(nameid, base, nargs);
}
