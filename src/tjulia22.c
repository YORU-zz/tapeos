/* tjulia22.c - Tiny Julia builtins (collections 3) */
#include "tjulia.h"

int builtin_call2(int nameid, int base, int nargs);
int builtin_call15(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
void call1(int ft, int fa, int fb, int t, int a, int b, int base);
int builtin_call7(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "sum") || s_eq(s, "prod") ||
        s_eq(s, "maximum") || s_eq(s, "minimum") ||
        s_eq(s, "argmax") || s_eq(s, "argmin") ||
        s_eq(s, "findmax") || s_eq(s, "findmin")) {
        int has_func, ct, ca, cb, n, k;
        int ft, fa, fb;
        int best, bestidx, acc, have;
        has_func = np >= 2 && vst[a0] == V_FUNC;
        if (has_func) {
            ft = vst[a0]; fa = vsa[a0]; fb = vsb[a0];
            ct = vst[a1]; ca = vsa[a1]; cb = vsb[a1];
        } else {
            ft = V_NOTHING; fa = 0; fb = 0;
            ct = vst[a0]; ca = vsa[a0]; cb = vsb[a0];
        }
        n = coll_len(ct, ca, cb);
        acc = s_eq(s, "prod") ? 1 : 0;
        best = 0;
        bestidx = 0;
        have = 0;
        for (k = 1; k <= n && !err; k++) {
            int v;
            index_value(ct, ca, cb, V_INT, k, 0, 1);
            if (has_func) {
                int t, a, b;
                t = vst[vsp - 1]; a = vsa[vsp - 1];
                b = vsb[vsp - 1];
                vsp--;
                call1(ft, fa, fb, t, a, b, base);
            }
            v = to_int(vst[vsp - 1], vsa[vsp - 1],
                       vsb[vsp - 1]);
            vsp = base;
            if (s_eq(s, "sum")) acc += v;
            else if (s_eq(s, "prod")) acc *= v;
            else if (!have ||
                     (s_eq(s, "maximum") ||
                      s_eq(s, "argmax") ||
                      s_eq(s, "findmax"))
                         ? v > best
                         : v < best) {
                best = v;
                bestidx = k;
                have = 1;
            }
        }
        if (s_eq(s, "sum") || s_eq(s, "prod"))
            ret1(base, V_INT, acc, 0);
        else if (s_eq(s, "argmax") ||
                 s_eq(s, "argmin"))
            ret1(base, V_INT, bestidx, 0);
        else if (s_eq(s, "findmax") ||
                 s_eq(s, "findmin")) {
            int arr;
            arr = new_array(1);
            arr_push(arr, V_INT, best, 0);
            arr_push(arr, V_INT, bestidx, 0);
            ret1(base, V_TUPLE, arr, 0);
        } else
            ret1(base, V_INT, best, 0);
        return 1;
    }
    return builtin_call15(nameid, base, nargs);
}
