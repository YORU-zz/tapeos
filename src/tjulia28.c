/* src/tjulia28.c - Tiny Julia builtins (split) */
#include "tjulia.h"

int builtin_call3(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
int cmp_vals(int t1, int a1, int b1, int t2, int a2, int b2);
void sort_array(int arr, int rev);
int copy_array(int t, int a, int b);
void call1(int ft, int fa, int fb, int t, int a, int b, int base);
int builtin_call11(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "sort!") || s_eq(s, "sort") ||
        s_eq(s, "reverse!") || s_eq(s, "reverse") ||
        s_eq(s, "issorted")) {
        int arr, kw, rev;
        if (a0 < 0) {
            ret1(base, V_NOTHING, 0, 0);
            return 1;
        }
        kw = kwarg(base, nargs, "rev");
        rev = kw >= 0 && truthy(vst[kw], vsa[kw],
                                vsb[kw]);
        if (vst[a0] == V_STR &&
            (s_eq(s, "reverse") ||
             s_eq(s, "reverse!"))) {
            char buf[128];
            int n;
            n = s_len(&spool[vsa[a0]]);
            for (i = 0; i < n && i < 250; i++)
                buf[i] = spool[vsa[a0] + n - 1 - i];
            buf[i] = 0;
            ret1(base, V_STR,
                 spool_add(buf, s_len(buf)), 0);
            return 1;
        }
        if (s_eq(s, "sort") || s_eq(s, "reverse")) {
            /* materialise collection to array */
            int ct, ca, cb, n, k;
            ct = vst[a0]; ca = vsa[a0]; cb = vsb[a0];
            arr = new_array(0);
            n = coll_len(ct, ca, cb);
            for (k = 1; k <= n; k++) {
                index_value(ct, ca, cb, V_INT, k, 0, 1);
                arr_push(arr, vst[vsp - 1],
                         vsa[vsp - 1], vsb[vsp - 1]);
                vsp--;
            }
        } else {
            arr = vsa[a0];
        }
        if (s_eq(s, "issorted")) {
            int ok;
            ok = 1;
            for (i = 1; i < alen[arr]; i++)
                if (cmp_vals(aet[arr][i - 1],
                             aea[arr][i - 1],
                             aeb[arr][i - 1],
                             aet[arr][i], aea[arr][i],
                             aeb[arr][i]) > 0)
                    ok = 0;
            ret1(base, V_BOOL, ok, 0);
            return 1;
        }
        if (s_eq(s, "reverse!") || s_eq(s, "reverse")) {
            for (i = 0; i < alen[arr] / 2; i++) {
                int t, a, b, k;
                k = alen[arr] - 1 - i;
                t = aet[arr][i]; a = aea[arr][i];
                b = aeb[arr][i];
                aet[arr][i] = aet[arr][k];
                aea[arr][i] = aea[arr][k];
                aeb[arr][i] = aeb[arr][k];
                aet[arr][k] = t;
                aea[arr][k] = a;
                aeb[arr][k] = b;
            }
        } else {
            sort_array(arr, rev);
        }
        ret1(base, V_ARR, arr, 0);
        return 1;
    }
    return builtin_call3(nameid, base, nargs);
}
