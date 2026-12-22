/* tjulia17.c - Tiny Julia builtins (string) */
#include "tjulia.h"

int builtin_call12(int nameid, int base, int nargs);

static int argi3(int base, int nargs, int want)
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
static int npos3(int base, int nargs)
{
    int i, c;
    c = 0;
    for (i = 0; i < nargs; i++)
        if (vsname[base + i] < 0) c++;
    return c;
}
static int ival3(int ai)
{
    if (ai < 0) return 0;
    if (vst[ai] == V_INT || vst[ai] == V_BOOL)
        return vsa[ai];
    return 0;
}
int builtin_call5(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, x, y;
    s = name_str(nameid);
    np = npos3(base, nargs);
    a0 = argi3(base, nargs, 0);
    a1 = argi3(base, nargs, 1);
    a2 = argi3(base, nargs, 2);
    x = ival3(a0);
    y = ival3(a1);
    if (s_eq(s, "uppercase") || s_eq(s, "lowercase") ||
        s_eq(s, "titlecase") || s_eq(s, "strip") ||
        s_eq(s, "lstrip") || s_eq(s, "rstrip") ||
        s_eq(s, "chop") || s_eq(s, "chomp")) {
        char buf[128];
        char *p;
        int n, lo, hi;
        p = a0 >= 0 && vst[a0] == V_STR
            ? &spool[vsa[a0]] : "";
        n = s_len(p);
        lo = 0;
        hi = n;
        if (s_eq(s, "strip") || s_eq(s, "lstrip"))
            while (lo < hi && (p[lo] == ' ' ||
                               p[lo] == '\t' ||
                               p[lo] == '\n'))
                lo++;
        if (s_eq(s, "strip") || s_eq(s, "rstrip") ||
            s_eq(s, "chomp"))
            while (hi > lo && (p[hi - 1] == ' ' ||
                               p[hi - 1] == '\t' ||
                               p[hi - 1] == '\n' ||
                               p[hi - 1] == '\r'))
                hi--;
        if (s_eq(s, "chop") && hi > lo) hi--;
        {
            int j;
            j = 0;
            for (i = lo; i < hi && j < 250; i++) {
                int c;
                c = p[i] & 255;
                if (s_eq(s, "uppercase") &&
                    c >= 'a' && c <= 'z')
                    c -= 32;
                if (s_eq(s, "lowercase") &&
                    c >= 'A' && c <= 'Z')
                    c += 32;
                if (s_eq(s, "titlecase")) {
                    if ((i == lo || p[i - 1] == ' ') &&
                        c >= 'a' && c <= 'z')
                        c -= 32;
                    else if (c >= 'A' && c <= 'Z')
                        c += 32;
                }
                buf[j++] = c;
            }
            buf[j] = 0;
        }
        vsp = base;
        push_str(buf);
        return 1;
    }
    if (s_eq(s, "split")) {
        int arr;
        char *p, *delim;
        int dlen, i2;
        arr = new_array(0);
        p = a0 >= 0 && vst[a0] == V_STR
            ? &spool[vsa[a0]] : "";
        delim = a1 >= 0 && vst[a1] == V_STR
            ? &spool[vsa[a1]] : " ";
        dlen = s_len(delim);
        i2 = 0;
        for (;;) {
            char buf[128];
            int j, found;
            j = 0;
            found = 0;
            if (dlen == 0) break;
            while (p[i2]) {
                int k, match;
                match = 1;
                for (k = 0; k < dlen; k++)
                    if (p[i2 + k] != delim[k])
                        match = 0;
                if (match) {
                    found = 1;
                    break;
                }
                if (j < 126) buf[j++] = p[i2];
                i2++;
            }
            buf[j] = 0;
            if (j > 0 || a1 >= 0)
                arr_push(arr, V_STR,
                         spool_add(buf, j), 0);
            if (!found) break;
            i2 += dlen;
            if (!p[i2]) {
                if (a1 >= 0)
                    arr_push(arr, V_STR,
                             spool_add("", 0), 0);
                break;
            }
        }
        vsp = base;
        push_val(V_ARR, arr, 0);
        return 1;
    }
    return builtin_call12(nameid, base, nargs);
}
