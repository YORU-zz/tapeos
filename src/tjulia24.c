/* tjulia24.c - Tiny Julia builtins (dict) */
#include "tjulia.h"

int builtin_call7(int nameid, int base, int nargs);
int builtin_call13(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
int builtin_call9(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "keys") || s_eq(s, "values")) {
        int arr;
        arr = new_array(0);
        if (a0 >= 0 && vst[a0] == V_DICT) {
            for (i = 0; i + 1 < alen[vsa[a0]]; i += 2) {
                int off;
                off = s_eq(s, "keys") ? i : i + 1;
                arr_push(arr, aet[vsa[a0]][off],
                         aea[vsa[a0]][off],
                         aeb[vsa[a0]][off]);
            }
        } else if (a0 >= 0) {
            int n;
            n = coll_len(vst[a0], vsa[a0], vsb[a0]);
            for (i = 1; i <= n; i++)
                arr_push(arr, V_INT, i, 0);
        }
        ret1(base, V_ARR, arr, 0);
        return 1;
    }
    if (s_eq(s, "haskey")) {
        int found;
        found = 0;
        if (a0 >= 0 && vst[a0] == V_DICT) {
            for (i = 0; i + 1 < alen[vsa[a0]]; i += 2)
                if (val_equal(vst[a1], vsa[a1], vsb[a1],
                              aet[vsa[a0]][i],
                              aea[vsa[a0]][i],
                              aeb[vsa[a0]][i]))
                    found = 1;
        }
        ret1(base, V_BOOL, found, 0);
        return 1;
    }
    if (s_eq(s, "get") || s_eq(s, "get!")) {
        if (a0 >= 0 && vst[a0] == V_DICT) {
            for (i = 0; i + 1 < alen[vsa[a0]]; i += 2) {
                if (val_equal(vst[a1], vsa[a1], vsb[a1],
                              aet[vsa[a0]][i],
                              aea[vsa[a0]][i],
                              aeb[vsa[a0]][i])) {
                    ret1(base, aet[vsa[a0]][i + 1],
                         aea[vsa[a0]][i + 1],
                         aeb[vsa[a0]][i + 1]);
                    return 1;
                }
            }
            if (s_eq(s, "get!") && a2 >= 0) {
                arr_push(vsa[a0], vst[a1], vsa[a1],
                         vsb[a1]);
                arr_push(vsa[a0], vst[a2], vsa[a2],
                         vsb[a2]);
            }
        }
        if (a2 >= 0)
            ret1(base, vst[a2], vsa[a2], vsb[a2]);
        else
            ret1(base, V_NOTHING, 0, 0);
        return 1;
    }
    if (s_eq(s, "delete!")) {
        if (a0 >= 0 && vst[a0] == V_DICT) {
            int arr;
            arr = vsa[a0];
            for (i = 0; i + 1 < alen[arr]; i += 2) {
                if (val_equal(vst[a1], vsa[a1], vsb[a1],
                              aet[arr][i], aea[arr][i],
                              aeb[arr][i])) {
                    for (j = i + 2; j < alen[arr]; j++) {
                        aet[arr][j - 2] = aet[arr][j];
                        aea[arr][j - 2] = aea[arr][j];
                        aeb[arr][j - 2] = aeb[arr][j];
                    }
                    alen[arr] -= 2;
                    break;
                }
            }
            ret1(base, V_DICT, arr, 0);
        } else {
            ret1(base, V_NOTHING, 0, 0);
        }
        return 1;
    }
    return builtin_call13(nameid, base, nargs);
}
