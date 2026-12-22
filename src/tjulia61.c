/* src/tjulia61.c - Tiny Julia builtins (split) */
#include "tjulia.h"

int builtin_call2(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
int cmp_vals(int t1, int a1, int b1, int t2, int a2, int b2);
void sort_array(int arr, int rev);
int copy_array(int t, int a, int b);
void call1(int ft, int fa, int fb, int t, int a, int b, int base);
int builtin_call20(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "Dict")) {
        int arr;
        arr = new_array(2);
        for (i = 0; i < np; i++) {
            int ai;
            ai = argi(base, nargs, i);
            if (vst[ai] == V_TUPLE &&
                alen[vsa[ai]] >= 2) {
                arr_push(arr, aet[vsa[ai]][0],
                         aea[vsa[ai]][0],
                         aeb[vsa[ai]][0]);
                arr_push(arr, aet[vsa[ai]][1],
                         aea[vsa[ai]][1],
                         aeb[vsa[ai]][1]);
            } else if (vst[ai] == V_ARR) {
                for (j = 0; j < alen[vsa[ai]]; j++) {
                    if (aet[vsa[ai]][j] == V_TUPLE &&
                        alen[aea[vsa[ai]][j]] >= 2) {
                        int pr;
                        pr = aea[vsa[ai]][j];
                        arr_push(arr, aet[pr][0],
                                 aea[pr][0], aeb[pr][0]);
                        arr_push(arr, aet[pr][1],
                                 aea[pr][1], aeb[pr][1]);
                    }
                }
            }
        }
        ret1(base, V_DICT, arr, 0);
        return 1;
    }
    if (s_eq(s, "Pair")) {
        int arr;
        arr = new_array(1);
        if (a0 >= 0)
            arr_push(arr, vst[a0], vsa[a0], vsb[a0]);
        if (a1 >= 0)
            arr_push(arr, vst[a1], vsa[a1], vsb[a1]);
        ret1(base, V_TUPLE, arr, 0);
        return 1;
    }
    if (s_eq(s, "identity")) {
        if (a0 >= 0) ret1(base, vst[a0], vsa[a0],
                          vsb[a0]);
        else ret1(base, V_NOTHING, 0, 0);
        return 1;
    }
    if (s_eq(s, "in")) {
        int found, n, k;
        found = 0;
        n = a1 >= 0 ? coll_len(vst[a1], vsa[a1],
                               vsb[a1]) : 0;
        for (k = 1; k <= n; k++) {
            index_value(vst[a1], vsa[a1], vsb[a1],
                        V_INT, k, 0, 1);
            if (val_equal(vst[a0], vsa[a0], vsb[a0],
                          vst[vsp - 1], vsa[vsp - 1],
                          vsb[vsp - 1]))
                found = 1;
            vsp--;
        }
        ret1(base, V_BOOL, found, 0);
        return 1;
    }
    return builtin_call7(nameid, base, nargs);
}
