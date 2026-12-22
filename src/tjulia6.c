/* tjulia6.c - Tiny Julia builtins (math/string) */
#include "tjulia.h"

extern char *builtin_names2[];
static int argi2(int base, int nargs, int want)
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
static int npos2(int base, int nargs)
{
    int i, c;
    c = 0;
    for (i = 0; i < nargs; i++)
        if (vsname[base + i] < 0) c++;
    return c;
}
static int ival(int ai)
{
    if (ai < 0) return 0;
    if (vst[ai] == V_INT || vst[ai] == V_BOOL)
        return vsa[ai];
    return 0;
}
static int igcd(int a, int b)
{
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b) {
        int t;
        t = a % b;
        a = b;
        b = t;
    }
    return a;
}
static int isqrt_i(int n)
{
    int r;
    if (n < 0) {
        seterr("DomainError: sqrt of negative");
        return 0;
    }
    r = 0;
    while ((r + 1) * (r + 1) <= n) r++;
    return r;
}
static int is_prime(int n)
{
    int i;
    if (n < 2) return 0;
    for (i = 2; i * i <= n; i++)
        if (n % i == 0) return 0;
    return 1;
}
int builtin_call2(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, x, y;
    s = name_str(nameid);
    np = npos2(base, nargs);
    a0 = argi2(base, nargs, 0);
    a1 = argi2(base, nargs, 1);
    a2 = argi2(base, nargs, 2);
    x = ival(a0);
    y = ival(a1);
    if (s_eq(s, "abs") || s_eq(s, "abs2") ||
        s_eq(s, "sign") || s_eq(s, "isodd") ||
        s_eq(s, "iseven") || s_eq(s, "iszero") ||
        s_eq(s, "isone") || s_eq(s, "sqrt") ||
        s_eq(s, "isqrt") || s_eq(s, "factorial") ||
        s_eq(s, "ispow2") || s_eq(s, "isprime") ||
        s_eq(s, "trailing_zeros") ||
        s_eq(s, "leading_zeros") ||
        s_eq(s, "count_ones")) {
        int r;
        r = 0;
        if (s_eq(s, "abs")) r = x < 0 ? -x : x;
        else if (s_eq(s, "abs2")) r = x * x;
        else if (s_eq(s, "sign"))
            r = x > 0 ? 1 : x < 0 ? -1 : 0;
        else if (s_eq(s, "isodd")) r = x & 1;
        else if (s_eq(s, "iseven")) r = !(x & 1);
        else if (s_eq(s, "iszero")) r = x == 0;
        else if (s_eq(s, "isone")) r = x == 1;
        else if (s_eq(s, "sqrt") || s_eq(s, "isqrt"))
            r = isqrt_i(x);
        else if (s_eq(s, "factorial")) {
            r = 1;
            for (i = 2; i <= x; i++) r *= i;
        } else if (s_eq(s, "ispow2"))
            r = x > 0 && (x & (x - 1)) == 0;
        else if (s_eq(s, "isprime")) r = is_prime(x);
        else if (s_eq(s, "trailing_zeros")) {
            r = 0;
            if (x == 0) r = 16;
            else while ((x & 1) == 0) { r++; x >>= 1; }
        } else if (s_eq(s, "leading_zeros")) {
            unsigned int u;
            u = (unsigned int)x;
            r = 0;
            while (r < 16 && !(u & 0x8000)) {
                r++;
                u <<= 1;
            }
        } else if (s_eq(s, "count_ones")) {
            unsigned int u;
            u = (unsigned int)x;
            r = 0;
            while (u) { r += u & 1; u >>= 1; }
        }
        vsp = base;
        if (s_eq(s, "isodd") || s_eq(s, "iseven") ||
            s_eq(s, "iszero") || s_eq(s, "isone") ||
            s_eq(s, "ispow2") || s_eq(s, "isprime"))
            push_bool(r);
        else
            push_int(r);
        return 1;
    }
    if (s_eq(s, "min") || s_eq(s, "max")) {
        int r;
        r = x;
        for (i = 1; i < np; i++) {
            int ai, v;
            ai = argi2(base, nargs, i);
            v = ival(ai);
            if (s_eq(s, "min") ? v < r : v > r) r = v;
        }
        vsp = base;
        push_int(r);
        return 1;
    }
    if (s_eq(s, "clamp")) {
        int lo, hi, r;
        lo = y;
        hi = ival(a2);
        r = x < lo ? lo : x > hi ? hi : x;
        vsp = base;
        push_int(r);
        return 1;
    }
    return builtin_call17(nameid, base, nargs);
}
