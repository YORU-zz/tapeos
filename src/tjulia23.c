/* tjulia23.c - Tiny Julia builtins (collections 4) */
#include "tjulia.h"

int builtin_call7(int nameid, int base, int nargs);
int builtin_call9(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
int builtin_call8(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "collect") || s_eq(s, "vec")) {
        int arr, n, k;
        arr = new_array(0);
        if (a0 >= 0 && vst[a0] == V_STR) {
            char *p;
            p = &spool[vsa[a0]];
            for (i = 0; p[i]; i++) {
                char buf[2];
                buf[0] = p[i];
                buf[1] = 0;
                arr_push(arr, V_STR,
                         spool_add(buf, 1), 0);
            }
        } else if (a0 >= 0) {
            n = coll_len(vst[a0], vsa[a0], vsb[a0]);
            for (k = 1; k <= n; k++) {
                index_value(vst[a0], vsa[a0], vsb[a0],
                            V_INT, k, 0, 1);
                if (s_eq(s, "vec") &&
                    vst[vsp - 1] == V_ARR) {
                    int m, q;
                    m = alen[vsa[vsp - 1]];
                    for (q = 0; q < m; q++)
                        arr_push(arr,
                                 aet[vsa[vsp - 1]][q],
                                 aea[vsa[vsp - 1]][q],
                                 aeb[vsa[vsp - 1]][q]);
                } else {
                    arr_push(arr, vst[vsp - 1],
                             vsa[vsp - 1], vsb[vsp - 1]);
                }
                vsp--;
            }
        }
        ret1(base, V_ARR, arr, 0);
        return 1;
    }
    if (s_eq(s, "zeros") || s_eq(s, "ones") ||
        s_eq(s, "fill")) {
        int arr, n, m, val;
        if (s_eq(s, "fill")) {
            val = 0;
            n = a1 >= 0 ? to_int(vst[a1], vsa[a1],
                                 vsb[a1]) : 0;
            arr = new_array(0);
            for (i = 0; i < n; i++)
                arr_push(arr, vst[a0], vsa[a0], vsb[a0]);
            ret1(base, V_ARR, arr, 0);
            return 1;
        }
        val = s_eq(s, "ones") ? 1 : 0;
        n = a0 >= 0 ? to_int(vst[a0], vsa[a0],
                             vsb[a0]) : 0;
        if (a1 >= 0 && np >= 2) {
            m = to_int(vst[a1], vsa[a1], vsb[a1]);
            arr = new_array(0);
            for (i = 0; i < n; i++) {
                int row;
                row = new_array(0);
                for (j = 0; j < m; j++)
                    arr_push(row, V_INT, val, 0);
                arr_push(arr, V_ARR, row, 0);
            }
        } else {
            arr = new_array(0);
            for (i = 0; i < n; i++)
                arr_push(arr, V_INT, val, 0);
        }
        ret1(base, V_ARR, arr, 0);
        return 1;
    }
    if (s_eq(s, "range")) {
        int kw_s, kw_l, start, stop, stepv;
        kw_s = kwarg(base, nargs, "step");
        kw_l = kwarg(base, nargs, "length");
        start = a0 >= 0 ? to_int(vst[a0], vsa[a0],
                                 vsb[a0]) : 1;
        stepv = kw_s >= 0 ? to_int(vst[kw_s],
                                   vsa[kw_s],
                                   vsb[kw_s]) : 1;
        if (a1 >= 0)
            stop = to_int(vst[a1], vsa[a1], vsb[a1]);
        else if (kw_l >= 0)
            stop = start + stepv *
                   (to_int(vst[kw_l], vsa[kw_l],
                           vsb[kw_l]) - 1);
        else
            stop = start;
        vsp = base;
        make_range(start, stepv, stop);
        return 1;
    }
    if (s_eq(s, "step")) {
        int v;
        v = a0 >= 0 && vst[a0] == V_RANGE
            ? aea[vsa[a0]][1] : 1;
        ret1(base, V_INT, v, 0);
        return 1;
    }
    return builtin_call9(nameid, base, nargs);
}
