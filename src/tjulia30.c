/* tjulia30.c - Tiny Julia builtins (string 2) */
#include "tjulia.h"

int builtin_call16(int nameid, int base, int nargs);

static int argi5(int base, int nargs, int want)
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
static int npos5(int base, int nargs)
{
    int i, c;
    c = 0;
    for (i = 0; i < nargs; i++)
        if (vsname[base + i] < 0) c++;
    return c;
}
static int ival5(int ai)
{
    if (ai < 0) return 0;
    if (vst[ai] == V_INT || vst[ai] == V_BOOL)
        return vsa[ai];
    return 0;
}
int builtin_call12(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, x, y;
    s = name_str(nameid);
    np = npos5(base, nargs);
    a0 = argi5(base, nargs, 0);
    a1 = argi5(base, nargs, 1);
    a2 = argi5(base, nargs, 2);
    x = ival5(a0);
    y = ival5(a1);
    if (s_eq(s, "join")) {
        char buf[128];
        char *delim;
        int p, n, k;
        delim = a1 >= 0 && vst[a1] == V_STR
            ? &spool[vsa[a1]] : "";
        buf[0] = 0;
        p = 0;
        n = a0 >= 0 ? coll_len(vst[a0], vsa[a0],
                               vsb[a0]) : 0;
        for (k = 1; k <= n; k++) {
            char part[128];
            int q;
            if (k > 1) {
                q = 0;
                while (delim[q] && p < 250)
                    buf[p++] = delim[q++];
            }
            index_value(vst[a0], vsa[a0], vsb[a0],
                        V_INT, k, 0, 1);
            val_to_str(vst[vsp - 1], vsa[vsp - 1],
                       vsb[vsp - 1], part, 128, 0);
            vsp--;
            q = 0;
            while (part[q] && p < 250)
                buf[p++] = part[q++];
            buf[p] = 0;
        }
        vsp = base;
        push_str(buf);
        return 1;
    }
    return builtin_call16(nameid, base, nargs);
}
