/* src/tjulia39.c - Tiny Julia builtins (split) */
#include "tjulia.h"

int builtin_call11(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
int cmp_vals(int t1, int a1, int b1, int t2, int a2, int b2);
void sort_array(int arr, int rev);
int copy_array(int t, int a, int b);
void call1(int ft, int fa, int fb, int t, int a, int b, int base);
int builtin_call14(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "push!") || s_eq(s, "append!") ||
        s_eq(s, "prepend!")) {
        int arr;
        if (a0 < 0 || vst[a0] != V_ARR) {
            seterr("push!: expected Array");
            ret1(base, V_NOTHING, 0, 0);
            return 1;
        }
        arr = vsa[a0];
        if (s_eq(s, "push!")) {
            for (i = 1; i < np; i++) {
                int ai;
                ai = argi(base, nargs, i);
                arr_push(arr, vst[ai], vsa[ai], vsb[ai]);
            }
        } else {
            /* append!/prepend! with collection */
            int ct, ca, cb, n, k;
            ct = vst[a1]; ca = vsa[a1]; cb = vsb[a1];
            n = coll_len(ct, ca, cb);
            if (s_eq(s, "append!")) {
                for (k = 1; k <= n; k++) {
                    index_value(ct, ca, cb, V_INT, k,
                                0, 1);
                    arr_push(arr, vst[vsp - 1],
                             vsa[vsp - 1], vsb[vsp - 1]);
                    vsp--;
                }
            } else {
                /* shift right */
                int m;
                m = n;
                if (alen[arr] + m > MAXELEM)
                    m = MAXELEM - alen[arr];
                for (k = alen[arr] - 1; k >= 0; k--) {
                    aet[arr][k + m] = aet[arr][k];
                    aea[arr][k + m] = aea[arr][k];
                    aeb[arr][k + m] = aeb[arr][k];
                }
                alen[arr] += m;
                for (k = 1; k <= m; k++) {
                    index_value(ct, ca, cb, V_INT, k,
                                0, 1);
                    aet[arr][k - 1] = vst[vsp - 1];
                    aea[arr][k - 1] = vsa[vsp - 1];
                    aeb[arr][k - 1] = vsb[vsp - 1];
                    vsp--;
                }
            }
        }
        ret1(base, V_ARR, arr, 0);
        return 1;
    }
    if (s_eq(s, "pop!") || s_eq(s, "popfirst!")) {
        int arr, t, a, b;
        if (a0 < 0 || vst[a0] != V_ARR ||
            alen[vsa[a0]] == 0) {
            seterr("ArgumentError: pop! empty");
            ret1(base, V_NOTHING, 0, 0);
            return 1;
        }
        arr = vsa[a0];
        if (s_eq(s, "pop!")) {
            alen[arr]--;
            t = aet[arr][alen[arr]];
            a = aea[arr][alen[arr]];
            b = aeb[arr][alen[arr]];
        } else {
            t = aet[arr][0];
            a = aea[arr][0];
            b = aeb[arr][0];
            for (i = 1; i < alen[arr]; i++) {
                aet[arr][i - 1] = aet[arr][i];
                aea[arr][i - 1] = aea[arr][i];
                aeb[arr][i - 1] = aeb[arr][i];
            }
            alen[arr]--;
        }
        ret1(base, t, a, b);
        return 1;
    }
    if (s_eq(s, "pushfirst!") || s_eq(s, "insert!")) {
        int arr, idx;
        if (a0 < 0 || vst[a0] != V_ARR) {
            seterr("expected Array");
            ret1(base, V_NOTHING, 0, 0);
            return 1;
        }
        arr = vsa[a0];
        idx = s_eq(s, "insert!")
            ? to_int(vst[a1], vsa[a1], vsb[a1]) : 1;
        if (idx < 1) idx = 1;
        if (idx > alen[arr] + 1) idx = alen[arr] + 1;
        if (alen[arr] < MAXELEM) {
            for (i = alen[arr]; i >= idx; i--) {
                aet[arr][i] = aet[arr][i - 1];
                aea[arr][i] = aea[arr][i - 1];
                aeb[arr][i] = aeb[arr][i - 1];
            }
            alen[arr]++;
            {
                int vi;
                vi = s_eq(s, "insert!") ? a2 : a1;
                aet[arr][idx - 1] = vst[vi];
                aea[arr][idx - 1] = vsa[vi];
                aeb[arr][idx - 1] = vsb[vi];
            }
        }
        ret1(base, V_ARR, arr, 0);
        return 1;
    }
    if (s_eq(s, "deleteat!")) {
        int arr, idx;
        arr = vsa[a0];
        idx = to_int(vst[a1], vsa[a1], vsb[a1]);
        if (idx >= 1 && idx <= alen[arr]) {
            for (i = idx; i < alen[arr]; i++) {
                aet[arr][i - 1] = aet[arr][i];
                aea[arr][i - 1] = aea[arr][i];
                aeb[arr][i - 1] = aeb[arr][i];
            }
            alen[arr]--;
        }
        ret1(base, V_ARR, arr, 0);
        return 1;
    }
    return builtin_call11(nameid, base, nargs);
}
