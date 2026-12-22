/* tjulia16.c - Tiny Julia builtins (collections 1) */
#include "tjulia.h"

int builtin_call2(int nameid, int base, int nargs);
int builtin_call3(int nameid, int base, int nargs);
int builtin_call11(int nameid, int base, int nargs);
int builtin_call14(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
int cmp_vals(int t1, int a1, int b1, int t2, int a2, int b2);
void sort_array(int arr, int rev);
int copy_array(int t, int a, int b);
void call1(int ft, int fa, int fb, int t, int a, int b, int base);
int builtin_call4(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "length") || s_eq(s, "isempty") ||
        s_eq(s, "firstindex") ||
        s_eq(s, "lastindex") || s_eq(s, "ndims") ||
        s_eq(s, "eltype")) {
        int n;
        n = a0 >= 0 ? coll_len(vst[a0], vsa[a0],
                               vsb[a0]) : 0;
        if (n < 0) n = 0;
        if (s_eq(s, "length"))
            ret1(base, V_INT, n, 0);
        else if (s_eq(s, "isempty"))
            ret1(base, V_BOOL, n == 0, 0);
        else if (s_eq(s, "firstindex"))
            ret1(base, V_INT, 1, 0);
        else if (s_eq(s, "lastindex"))
            ret1(base, V_INT, n, 0);
        else if (s_eq(s, "ndims")) {
            int d;
            d = 1;
            if (a0 >= 0 && vst[a0] == V_ARR &&
                alen[vsa[a0]] > 0 &&
                aet[vsa[a0]][0] == V_ARR)
                d = 2;
            ret1(base, V_INT, d, 0);
        } else {
            char *tn;
            tn = "Any";
            if (a0 >= 0 && (vst[a0] == V_ARR ||
                            vst[a0] == V_TUPLE) &&
                alen[vsa[a0]] > 0)
                tn = type_name_of(aet[vsa[a0]][0],
                                  aea[vsa[a0]][0],
                                  aeb[vsa[a0]][0]);
            else if (a0 >= 0 && vst[a0] == V_RANGE)
                tn = "Int64";
            else if (a0 >= 0 && vst[a0] == V_STR)
                tn = "Char";
            ret1(base, V_STR, spool_add(tn, s_len(tn)),
                 0);
        }
        return 1;
    }
    if (s_eq(s, "size")) {
        int arr, n;
        arr = new_array(1);
        n = a0 >= 0 ? coll_len(vst[a0], vsa[a0],
                               vsb[a0]) : 0;
        if (a0 >= 0 && vst[a0] == V_ARR &&
            alen[vsa[a0]] > 0 &&
            aet[vsa[a0]][0] == V_ARR) {
            arr_push(arr, V_INT, alen[vsa[a0]], 0);
            arr_push(arr, V_INT,
                     alen[aea[vsa[a0]][0]], 0);
        } else {
            arr_push(arr, V_INT, n < 0 ? 0 : n, 0);
        }
        if (a1 >= 0) {
            int dim;
            dim = to_int(vst[a1], vsa[a1], vsb[a1]);
            if (dim >= 1 && dim <= alen[arr])
                ret1(base, V_INT, aea[arr][dim - 1], 0);
            else
                ret1(base, V_INT, 1, 0);
        } else {
            ret1(base, V_TUPLE, arr, 0);
        }
        return 1;
    }
    if (s_eq(s, "first") || s_eq(s, "last")) {
        int n;
        n = a0 >= 0 ? coll_len(vst[a0], vsa[a0],
                               vsb[a0]) : 0;
        if (n <= 0) {
            seterr("ArgumentError: empty collection");
            ret1(base, V_NOTHING, 0, 0);
            return 1;
        }
        vsp = base;
        index_value(vst[a0], vsa[a0], vsb[a0], V_INT,
                    s_eq(s, "first") ? 1 : n, 0, 1);
        return 1;
    }
    return builtin_call14(nameid, base, nargs);
}
