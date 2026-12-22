/* src/tjulia65.c - Tiny Julia builtins (split) */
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
int builtin_call21(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "error") || s_eq(s, "throw")) {
        char buf[120];
        if (a0 >= 0)
            val_to_str(vst[a0], vsa[a0], vsb[a0], buf,
                       120, 0);
        else
            s_copy(buf, "error", 120);
        seterr(buf);
        ret1(base, V_NOTHING, 0, 0);
        return 1;
    }
    if (s_eq(s, "sleep")) {
        ret1(base, V_NOTHING, 0, 0);
        return 1;
    }
    if (s_eq(s, "time")) {
        ret1(base, V_INT, 0, 0);
        return 1;
    }
    if (s_eq(s, "reshape")) {
        /* reshape(xs, m, n): nested rows */
        int arr, m, n, k;
        m = a1 >= 0 ? to_int(vst[a1], vsa[a1],
                             vsb[a1]) : 1;
        n = a2 >= 0 ? to_int(vst[a2], vsa[a2],
                             vsb[a2]) : 1;
        arr = new_array(0);
        k = 1;
        for (i = 0; i < m; i++) {
            int row;
            row = new_array(0);
            for (j = 0; j < n; j++) {
                index_value(vst[a0], vsa[a0], vsb[a0],
                            V_INT, k, 0, 1);
                arr_push(row, vst[vsp - 1],
                         vsa[vsp - 1], vsb[vsp - 1]);
                vsp--;
                k++;
            }
            arr_push(arr, V_ARR, row, 0);
        }
        ret1(base, V_ARR, arr, 0);
        return 1;
    }
    if (s_eq(s, "transpose") || s_eq(s, "adjoint")) {
        if (a0 >= 0 && vst[a0] == V_ARR &&
            alen[vsa[a0]] > 0 &&
            aet[vsa[a0]][0] == V_ARR) {
            int arr, rows, cols;
            rows = alen[vsa[a0]];
            cols = alen[aea[vsa[a0]][0]];
            arr = new_array(0);
            for (j = 0; j < cols; j++) {
                int row;
                row = new_array(0);
                for (i = 0; i < rows; i++) {
                    int r;
                    r = aea[vsa[a0]][i];
                    arr_push(row, aet[r][j], aea[r][j],
                             aeb[r][j]);
                }
                arr_push(arr, V_ARR, row, 0);
            }
            ret1(base, V_ARR, arr, 0);
        } else if (a0 >= 0) {
            ret1(base, vst[a0], vsa[a0], vsb[a0]);
        } else {
            ret1(base, V_NOTHING, 0, 0);
        }
        return 1;
    }
    if (s_eq(s, "include") || s_eq(s, "eval")) {
        extern int tj_include_eval(char *s, int is_eval,
                                   int base);
        if (a0 >= 0 && vst[a0] == V_STR) {
            char buf[160];
            s_copy(buf, &spool[vsa[a0]], 160);
            if (tj_include_eval(buf, s_eq(s, "eval"),
                                base))
                return 1;
        }
        ret1(base, V_NOTHING, 0, 0);
        return 1;
    }
    return builtin_call2(nameid, base, nargs);
}
