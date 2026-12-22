/* tjulia12.c - Tiny Julia builtins (collections 2) */
#include "tjulia.h"

int builtin_call2(int nameid, int base, int nargs);
int builtin_call7(int nameid, int base, int nargs);
int builtin_call8(int nameid, int base, int nargs);
int builtin_call18(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
int cmp_vals(int t1, int a1, int b1, int t2, int a2, int b2);
void sort_array(int arr, int rev);
int copy_array(int t, int a, int b);
void call1(int ft, int fa, int fb, int t, int a, int b, int base);
int builtin_call3(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "unique") || s_eq(s, "union") ||
        s_eq(s, "intersect") || s_eq(s, "setdiff")) {
        int arr, ct, ca, cb, n, k;
        arr = new_array(0);
        ct = vst[a0]; ca = vsa[a0]; cb = vsb[a0];
        n = coll_len(ct, ca, cb);
        for (k = 1; k <= n; k++) {
            int t, a, b, dup, in2;
            index_value(ct, ca, cb, V_INT, k, 0, 1);
            t = vst[vsp - 1]; a = vsa[vsp - 1];
            b = vsb[vsp - 1];
            vsp--;
            dup = 0;
            for (i = 0; i < alen[arr]; i++)
                if (val_equal(t, a, b, aet[arr][i],
                              aea[arr][i], aeb[arr][i]))
                    dup = 1;
            if (dup) continue;
            if (s_eq(s, "intersect") ||
                s_eq(s, "setdiff")) {
                int n2, k2;
                in2 = 0;
                n2 = coll_len(vst[a1], vsa[a1],
                              vsb[a1]);
                for (k2 = 1; k2 <= n2; k2++) {
                    index_value(vst[a1], vsa[a1],
                                vsb[a1], V_INT, k2,
                                0, 1);
                    if (val_equal(t, a, b,
                                  vst[vsp - 1],
                                  vsa[vsp - 1],
                                  vsb[vsp - 1]))
                        in2 = 1;
                    vsp--;
                }
                if (s_eq(s, "intersect") && !in2)
                    continue;
                if (s_eq(s, "setdiff") && in2)
                    continue;
            }
            arr_push(arr, t, a, b);
        }
        if (s_eq(s, "union") && a1 >= 0) {
            int n2, k2;
            n2 = coll_len(vst[a1], vsa[a1], vsb[a1]);
            for (k2 = 1; k2 <= n2; k2++) {
                int t, a, b, dup;
                index_value(vst[a1], vsa[a1], vsb[a1],
                            V_INT, k2, 0, 1);
                t = vst[vsp - 1]; a = vsa[vsp - 1];
                b = vsb[vsp - 1];
                vsp--;
                dup = 0;
                for (i = 0; i < alen[arr]; i++)
                    if (val_equal(t, a, b,
                                  aet[arr][i],
                                  aea[arr][i],
                                  aeb[arr][i]))
                        dup = 1;
                if (!dup) arr_push(arr, t, a, b);
            }
        }
        ret1(base, V_ARR, arr, 0);
        return 1;
    }
    return builtin_call18(nameid, base, nargs);
}
