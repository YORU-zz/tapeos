/* tjulia43.c - Tiny Julia builtins (math 3) */
#include "tjulia.h"

int builtin_call6(int nameid, int base, int nargs);
static int argi7(int base, int nargs, int want)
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
static int npos7(int base, int nargs)
{
    int i, c;
    c = 0;
    for (i = 0; i < nargs; i++)
        if (vsname[base + i] < 0) c++;
    return c;
}
static int ival7(int ai)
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
int builtin_call17(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, x, y;
    s = name_str(nameid);
    np = npos7(base, nargs);
    a0 = argi7(base, nargs, 0);
    a1 = argi7(base, nargs, 1);
    a2 = argi7(base, nargs, 2);
    x = ival7(a0);
    y = ival7(a1);
    if (s_eq(s, "div") || s_eq(s, "mod") ||
        s_eq(s, "rem") || s_eq(s, "fld") ||
        s_eq(s, "cld") || s_eq(s, "gcd") ||
        s_eq(s, "lcm") || s_eq(s, "xor") ||
        s_eq(s, "binomial") || s_eq(s, "hypot") ||
        s_eq(s, "invmod") || s_eq(s, "powermod")) {
        int r;
        r = 0;
        if (s_eq(s, "div")) {
            /* div(T, x, y) form: first arg is type */
            if (np >= 3 && vst[a0] == V_FUNC) {
                x = y;
                y = ival7(a2);
            }
            r = y == 0 ? 0 : x / y;
            if (y == 0) seterr("DivideError");
        } else if (s_eq(s, "rem")) {
            r = y == 0 ? 0 : x % y;
            if (y == 0) seterr("DivideError");
        } else if (s_eq(s, "mod")) {
            if (y == 0) seterr("DivideError");
            else {
                r = x % y;
                if (r != 0 && ((r < 0) != (y < 0)))
                    r += y;
            }
        } else if (s_eq(s, "fld")) {
            if (y == 0) seterr("DivideError");
            else {
                r = x / y;
                if (x % y != 0 && ((x < 0) != (y < 0)))
                    r--;
            }
        } else if (s_eq(s, "cld")) {
            if (y == 0) seterr("DivideError");
            else {
                r = x / y;
                if (x % y != 0 && ((x < 0) == (y < 0)))
                    r++;
            }
        } else if (s_eq(s, "gcd")) {
            r = igcd(x, y);
            for (i = 2; i < np; i++)
                r = igcd(r, ival7(argi7(base, nargs, i)));
        } else if (s_eq(s, "lcm")) {
            int g;
            g = igcd(x, y);
            r = g == 0 ? 0 : x / g * y;
            if (r < 0) r = -r;
        } else if (s_eq(s, "xor")) {
            r = x ^ y;
        } else if (s_eq(s, "binomial")) {
            int k, num, den;
            k = y;
            if (k < 0 || k > x) r = 0;
            else {
                if (k > x - k) k = x - k;
                num = 1;
                den = 1;
                for (i = 1; i <= k; i++) {
                    num *= x - k + i;
                    den *= i;
                }
                r = den == 0 ? 0 : num / den;
            }
        } else if (s_eq(s, "hypot")) {
            r = isqrt_i(x * x + y * y);
        } else if (s_eq(s, "invmod")) {
            r = 0;
            for (i = 1; i < y; i++)
                if ((x * i) % y == 1) r = i;
        } else if (s_eq(s, "powermod")) {
            int e, m;
            e = y;
            m = ival7(a2);
            r = 1 % m;
            x = ((x % m) + m) % m;
            while (e > 0) {
                if (e & 1) r = r * x % m;
                x = x * x % m;
                e >>= 1;
            }
        }
        vsp = base;
        push_int(r);
        return 1;
    }
    if (s_eq(s, "gcdx")) {
        /* returns (g, u, v) with u*x+v*y=g */
        int old_r, r, old_s, s2, old_t, t, arr;
        old_r = x; r = y;
        old_s = 1; s2 = 0;
        old_t = 0; t = 1;
        while (r != 0) {
            int q, tmp;
            q = old_r / r;
            tmp = r; r = old_r - q * r; old_r = tmp;
            tmp = s2; s2 = old_s - q * s2; old_s = tmp;
            tmp = t; t = old_t - q * t; old_t = tmp;
        }
        arr = new_array(1);
        arr_push(arr, V_INT, old_r, 0);
        arr_push(arr, V_INT, old_s, 0);
        arr_push(arr, V_INT, old_t, 0);
        vsp = base;
        push_val(V_TUPLE, arr, 0);
        return 1;
    }
    return builtin_call6(nameid, base, nargs);
}
