/* src/tjulia40.c - Tiny Julia builtins (split) */
#include "tjulia.h"

int builtin_call2(int nameid, int base, int nargs);
int builtin_call21(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
int cmp_vals(int t1, int a1, int b1, int t2, int a2, int b2);
void sort_array(int arr, int rev);
int copy_array(int t, int a, int b);
void call1(int ft, int fa, int fb, int t, int a, int b, int base);
int builtin_call15(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "methods")) {
        int arr, fname;
        arr = new_array(0);
        fname = a0 >= 0 && vst[a0] == V_FUNC
            ? vsa[a0] : -1;
        for (i = 0; i < nmeth; i++) {
            char buf[96];
            int p, q;
            if (fname >= 0 && mname[i] != fname)
                continue;
            p = 0;
            {
                char *nm;
                nm = name_str(mname[i]);
                q = 0;
                while (nm[q] && p < 90) buf[p++] = nm[q++];
            }
            buf[p++] = '(';
            for (j = 0; j < mnpar[i]; j++) {
                char *pn;
                if (j) { buf[p++] = ','; buf[p++] = ' '; }
                pn = name_str(mparname[i][j]);
                q = 0;
                while (pn[q] && p < 90) buf[p++] = pn[q++];
                buf[p++] = ':';
                buf[p++] = ':';
                {
                    char *tn;
                    tn = mpartype[i][j] == TY_ANY
                        ? "Any"
                        : mpartype[i][j] == V_INT
                        ? "Int64"
                        : mpartype[i][j] == V_STR
                        ? "String"
                        : mpartype[i][j] == V_ARR
                        ? "Array"
                        : mpartype[i][j] == V_BOOL
                        ? "Bool"
                        : mpartype[i][j] >= TY_STRUCT0
                        ? name_str(stname[
                              mpartype[i][j] -
                              TY_STRUCT0])
                        : "Any";
                    q = 0;
                    while (tn[q] && p < 92)
                        buf[p++] = tn[q++];
                }
            }
            buf[p++] = ')';
            buf[p] = 0;
            arr_push(arr, V_STR,
                     spool_add(buf, s_len(buf)), 0);
        }
        ret1(base, V_ARR, arr, 0);
        return 1;
    }
    if (s_eq(s, "nameof")) {
        int id;
        id = intern("nothing");
        if (a0 >= 0 && vst[a0] == V_FUNC)
            id = vsa[a0];
        else if (a0 >= 0 && vst[a0] == V_STRUCT)
            id = stname[atype[vsa[a0]]];
        ret1(base, V_SYM, id, 0);
        return 1;
    }
    if (s_eq(s, "fieldnames") ||
        s_eq(s, "propertynames")) {
        int arr, st;
        arr = new_array(0);
        st = -1;
        if (a0 >= 0 && vst[a0] == V_STRUCT)
            st = atype[vsa[a0]];
        else if (a0 >= 0 && vst[a0] == V_FUNC)
            st = find_struct(vsa[a0]);
        if (st >= 0)
            for (i = 0; i < stnfield[st]; i++)
                arr_push(arr, V_SYM, stfield[st][i], 0);
        ret1(base, V_TUPLE, arr, 0);
        return 1;
    }
    if (s_eq(s, "getfield")) {
        int fname;
        fname = a1 >= 0 && vst[a1] == V_SYM
            ? vsa[a1] : -1;
        vsp = base;
        field_value(vst[a0], vsa[a0], vsb[a0], fname,
                    1);
        return 1;
    }
    if (s_eq(s, "setfield!")) {
        int fname, st;
        fname = a1 >= 0 && vst[a1] == V_SYM
            ? vsa[a1] : -1;
        if (a0 >= 0 && vst[a0] == V_STRUCT) {
            st = atype[vsa[a0]];
            if (!stmutable[st])
                seterr("immutable struct");
            for (i = 0; i < stnfield[st]; i++)
                if (stfield[st][i] == fname) {
                    aet[vsa[a0]][i] = vst[a2];
                    aea[vsa[a0]][i] = vsa[a2];
                    aeb[vsa[a0]][i] = vsb[a2];
                }
        }
        ret1(base, vst[a2], vsa[a2], vsb[a2]);
        return 1;
    }
    return builtin_call21(nameid, base, nargs);
}
