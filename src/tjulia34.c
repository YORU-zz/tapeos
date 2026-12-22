/* src/tjulia34.c - Tiny Julia builtins (split) */
#include "tjulia.h"

int builtin_call2(int nameid, int base, int nargs);
int builtin_call20(int nameid, int base, int nargs);

int builtin_call7(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
int cmp_vals(int t1, int a1, int b1, int t2, int a2, int b2);
void sort_array(int arr, int rev);
int copy_array(int t, int a, int b);
void call1(int ft, int fa, int fb, int t, int a, int b, int base);
int builtin_call13(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "merge")) {
        int arr;
        arr = new_array(2);
        for (i = 0; i < np; i++) {
            int ai;
            ai = argi(base, nargs, i);
            if (vst[ai] == V_DICT) {
                for (j = 0; j + 1 < alen[vsa[ai]];
                     j += 2) {
                    int k, found;
                    found = -1;
                    for (k = 0; k + 1 < alen[arr];
                         k += 2)
                        if (val_equal(
                                aet[vsa[ai]][j],
                                aea[vsa[ai]][j],
                                aeb[vsa[ai]][j],
                                aet[arr][k],
                                aea[arr][k],
                                aeb[arr][k]))
                            found = k;
                    if (found >= 0) {
                        aet[arr][found + 1] =
                            aet[vsa[ai]][j + 1];
                        aea[arr][found + 1] =
                            aea[vsa[ai]][j + 1];
                        aeb[arr][found + 1] =
                            aeb[vsa[ai]][j + 1];
                    } else {
                        arr_push(arr, aet[vsa[ai]][j],
                                 aea[vsa[ai]][j],
                                 aeb[vsa[ai]][j]);
                        arr_push(arr,
                                 aet[vsa[ai]][j + 1],
                                 aea[vsa[ai]][j + 1],
                                 aeb[vsa[ai]][j + 1]);
                    }
                }
            }
        }
        ret1(base, V_DICT, arr, 0);
        return 1;
    }
    if (s_eq(s, "pairs") || s_eq(s, "enumerate") ||
        s_eq(s, "zip") || s_eq(s, "eachindex")) {
        int arr, n, k;
        arr = new_array(0);
        if (s_eq(s, "eachindex")) {
            n = a0 >= 0 ? coll_len(vst[a0], vsa[a0],
                                   vsb[a0]) : 0;
            for (k = 1; k <= n; k++)
                arr_push(arr, V_INT, k, 0);
            ret1(base, V_ARR, arr, 0);
            return 1;
        }
        if (s_eq(s, "zip")) {
            int n2;
            n = coll_len(vst[a0], vsa[a0], vsb[a0]);
            n2 = a1 >= 0 ? coll_len(vst[a1], vsa[a1],
                                    vsb[a1]) : 0;
            if (n2 < n) n = n2;
            for (k = 1; k <= n; k++) {
                int tup;
                tup = new_array(1);
                index_value(vst[a0], vsa[a0], vsb[a0],
                            V_INT, k, 0, 1);
                arr_push(tup, vst[vsp - 1],
                         vsa[vsp - 1], vsb[vsp - 1]);
                vsp--;
                index_value(vst[a1], vsa[a1], vsb[a1],
                            V_INT, k, 0, 1);
                arr_push(tup, vst[vsp - 1],
                         vsa[vsp - 1], vsb[vsp - 1]);
                vsp--;
                arr_push(arr, V_TUPLE, tup, 0);
            }
            ret1(base, V_ARR, arr, 0);
            return 1;
        }
        if (a0 >= 0 && vst[a0] == V_DICT &&
            s_eq(s, "pairs")) {
            for (i = 0; i + 1 < alen[vsa[a0]]; i += 2) {
                int tup;
                tup = new_array(1);
                arr_push(tup, aet[vsa[a0]][i],
                         aea[vsa[a0]][i],
                         aeb[vsa[a0]][i]);
                arr_push(tup, aet[vsa[a0]][i + 1],
                         aea[vsa[a0]][i + 1],
                         aeb[vsa[a0]][i + 1]);
                arr_push(arr, V_TUPLE, tup, 0);
            }
            ret1(base, V_ARR, arr, 0);
            return 1;
        }
        n = a0 >= 0 ? coll_len(vst[a0], vsa[a0],
                               vsb[a0]) : 0;
        for (k = 1; k <= n; k++) {
            int tup;
            tup = new_array(1);
            arr_push(tup, V_INT, k, 0);
            index_value(vst[a0], vsa[a0], vsb[a0],
                        V_INT, k, 0, 1);
            arr_push(tup, vst[vsp - 1], vsa[vsp - 1],
                     vsb[vsp - 1]);
            vsp--;
            arr_push(arr, V_TUPLE, tup, 0);
        }
        ret1(base, V_ARR, arr, 0);
        return 1;
    }
    return builtin_call20(nameid, base, nargs);
}
