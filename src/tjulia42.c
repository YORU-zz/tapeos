/* tjulia42.c - Tiny Julia builtins (string 3) */
#include "tjulia.h"

int builtin_call19(int nameid, int base, int nargs);

static int argi6(int base, int nargs, int want)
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
static int npos6(int base, int nargs)
{
    int i, c;
    c = 0;
    for (i = 0; i < nargs; i++)
        if (vsname[base + i] < 0) c++;
    return c;
}
static int ival6(int ai)
{
    if (ai < 0) return 0;
    if (vst[ai] == V_INT || vst[ai] == V_BOOL)
        return vsa[ai];
    return 0;
}
int builtin_call16(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, x, y;
    s = name_str(nameid);
    np = npos6(base, nargs);
    a0 = argi6(base, nargs, 0);
    a1 = argi6(base, nargs, 1);
    a2 = argi6(base, nargs, 2);
    x = ival6(a0);
    y = ival6(a1);
    if (s_eq(s, "replace")) {
        char buf[128];
        char *p, *old_s, *new_s;
        int olen, i2, j;
        p = a0 >= 0 && vst[a0] == V_STR
            ? &spool[vsa[a0]] : "";
        old_s = "";
        new_s = "";
        if (a1 >= 0 && vst[a1] == V_TUPLE &&
            alen[vsa[a1]] >= 2) {
            if (aet[vsa[a1]][0] == V_STR)
                old_s = &spool[aea[vsa[a1]][0]];
            if (aet[vsa[a1]][1] == V_STR)
                new_s = &spool[aea[vsa[a1]][1]];
        }
        olen = s_len(old_s);
        i2 = 0;
        j = 0;
        while (p[i2] && j < 250) {
            int k, match;
            match = olen > 0;
            for (k = 0; k < olen; k++)
                if (p[i2 + k] != old_s[k]) match = 0;
            if (match) {
                k = 0;
                while (new_s[k] && j < 250)
                    buf[j++] = new_s[k++];
                i2 += olen;
            } else {
                buf[j++] = p[i2++];
            }
        }
        buf[j] = 0;
        vsp = base;
        push_str(buf);
        return 1;
    }
    return builtin_call19(nameid, base, nargs);
}
