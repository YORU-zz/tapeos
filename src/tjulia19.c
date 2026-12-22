/* tjulia19.c - Tiny Julia builtins (math 2) */
#include "tjulia.h"

static int argi4(int base, int nargs, int want)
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
static int npos4(int base, int nargs)
{
    int i, c;
    c = 0;
    for (i = 0; i < nargs; i++)
        if (vsname[base + i] < 0) c++;
    return c;
}
static int ival4(int ai)
{
    if (ai < 0) return 0;
    if (vst[ai] == V_INT || vst[ai] == V_BOOL)
        return vsa[ai];
    return 0;
}
static int isqrt4(int n)
{
    int r;
    if (n < 0) return 0;
    r = 0;
    while ((r + 1) * (r + 1) <= n) r++;
    return r;
}
static int is_prime4(int n)
{
    int i;
    if (n < 2) return 0;
    for (i = 2; i * i <= n; i++)
        if (n % i == 0) return 0;
    return 1;
}
int builtin_call6(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, x, y;
    s = name_str(nameid);
    np = npos4(base, nargs);
    a0 = argi4(base, nargs, 0);
    a1 = argi4(base, nargs, 1);
    a2 = argi4(base, nargs, 2);
    x = ival4(a0);
    y = ival4(a1);
    if (s_eq(s, "floor") || s_eq(s, "ceil") ||
        s_eq(s, "round") || s_eq(s, "trunc")) {
        /* identity on Int; floor(Int, x) form too */
        int v;
        v = np >= 2 && vst[a0] == V_FUNC ? y : x;
        vsp = base;
        push_int(v);
        return 1;
    }
    if (s_eq(s, "rand")) {
        rndseed = rndseed * 1103515245 + 12345;
        {
            int r;
            r = (rndseed >> 8) & 32767;
            if (np == 0) {
                vsp = base;
                push_int(r);
            } else if (vst[a0] == V_RANGE ||
                       vst[a0] == V_ARR ||
                       vst[a0] == V_TUPLE ||
                       vst[a0] == V_STR) {
                int n;
                n = coll_len(vst[a0], vsa[a0], vsb[a0]);
                if (n <= 0) n = 1;
                vsp = base;
                index_value(vst[a0], vsa[a0], vsb[a0],
                            V_INT, r % n + 1, 0, 1);
            } else {
                int arr, n;
                n = x;
                arr = new_array(0);
                for (i = 0; i < n; i++) {
                    rndseed = rndseed * 1103515245 +
                              12345;
                    arr_push(arr, V_INT,
                             (rndseed >> 8) & 32767, 0);
                }
                vsp = base;
                push_val(V_ARR, arr, 0);
            }
        }
        return 1;
    }
    if (s_eq(s, "nextpow") || s_eq(s, "prevpow")) {
        int r;
        r = 1;
        if (s_eq(s, "nextpow")) {
            while (r < y) r *= x;
        } else {
            while (r * x <= y) r *= x;
        }
        vsp = base;
        push_int(r);
        return 1;
    }
    if (s_eq(s, "primes")) {
        int arr, hi;
        hi = np >= 2 ? y : x;
        arr = new_array(0);
        for (i = 2; i <= hi; i++)
            if (is_prime4(i)) arr_push(arr, V_INT, i, 0);
        vsp = base;
        push_val(V_ARR, arr, 0);
        return 1;
    }
    if (s_eq(s, "digits")) {
        int arr, v, kw, bse;
        arr = new_array(0);
        v = x;
        kw = -1;
        for (i = 0; i < nargs; i++)
            if (vsname[base + i] >= 0 &&
                s_eq(name_str(vsname[base + i]),
                     "base"))
                kw = base + i;
        bse = kw >= 0 ? ival4(kw) : 10;
        if (v == 0) arr_push(arr, V_INT, 0, 0);
        while (v > 0) {
            arr_push(arr, V_INT, v % bse, 0);
            v = v / bse;
        }
        vsp = base;
        push_val(V_ARR, arr, 0);
        return 1;
    }
    return builtin_call5(nameid, base, nargs);
}
