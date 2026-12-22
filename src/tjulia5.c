/* tjulia5.c - Tiny Julia builtins (IO/type/
   collections) */
#include "tjulia.h"

int builtin_call2(int nameid, int base, int nargs);
int builtin_call3(int nameid, int base, int nargs);
int builtin_call4(int nameid, int base, int nargs);
int builtin_call10(int nameid, int base, int nargs);
int builtin_exists2(int nameid);
/* positional arg i (0-based) from base; returns
   stack index or -1 */
int argi(int base, int nargs, int want)
{
    int i, c;
    c = 0;
    for (i = 0; i < nargs; i++) {
        if (vsname[base + i] >= 0) continue;
        if (c == want) return base + i;
        c++;
    }
    return -1;
}
int npos_args(int base, int nargs)
{
    int i, c;
    c = 0;
    for (i = 0; i < nargs; i++)
        if (vsname[base + i] < 0) c++;
    return c;
}
int kwarg(int base, int nargs, char *name)
{
    int i, id;
    id = find_name(name);
    if (id < 0) return -1;
    for (i = 0; i < nargs; i++)
        if (vsname[base + i] == id) return base + i;
    return -1;
}
void ret1(int base, int t, int a, int b)
{
    vsp = base;
    push_val(t, a, b);
}
int cmp_vals(int t1, int a1, int b1,
                    int t2, int a2, int b2)
{
    int i;
    (void)b1;
    (void)b2;
    if (t1 == V_STR && t2 == V_STR) {
        char *x, *y;
        x = &spool[a1];
        y = &spool[a2];
        i = 0;
        while (x[i] && y[i]) {
            if ((x[i] & 255) != (y[i] & 255))
                return (x[i] & 255) - (y[i] & 255);
            i++;
        }
        return (x[i] & 255) - (y[i] & 255);
    }
    if (a1 < a2) return -1;
    if (a1 > a2) return 1;
    return 0;
}
void sort_array(int arr, int rev)
{
    int i, j;
    for (i = 0; i < alen[arr]; i++) {
        for (j = i + 1; j < alen[arr]; j++) {
            int c;
            c = cmp_vals(aet[arr][i], aea[arr][i],
                         aeb[arr][i], aet[arr][j],
                         aea[arr][j], aeb[arr][j]);
            if (rev) c = -c;
            if (c > 0) {
                int t, a, b;
                t = aet[arr][i]; a = aea[arr][i];
                b = aeb[arr][i];
                aet[arr][i] = aet[arr][j];
                aea[arr][i] = aea[arr][j];
                aeb[arr][i] = aeb[arr][j];
                aet[arr][j] = t;
                aea[arr][j] = a;
                aeb[arr][j] = b;
            }
        }
    }
}
int copy_array(int t, int a, int b)
{
    int arr, i, n;
    (void)b;
    arr = new_array(akind[a]);
    atype[arr] = atype[a];
    n = alen[a];
    for (i = 0; i < n; i++)
        arr_push(arr, aet[a][i], aea[a][i], aeb[a][i]);
    (void)t;
    return arr;
}
/* call function value with one arg; result triple
   via globals through stack at base */
void call1(int ft, int fa, int fb,
                  int t, int a, int b, int base)
{
    vsp = base;
    push_val(t, a, b);
    call_value(ft, fa, fb, base, 1, 1);
}
