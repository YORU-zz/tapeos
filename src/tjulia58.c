/* tjulia58.c - Tiny Julia builtins (string 4) */
#include "tjulia.h"

static int argi8(int base, int nargs, int want)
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
static int npos8(int base, int nargs)
{
    int i, c;
    c = 0;
    for (i = 0; i < nargs; i++)
        if (vsname[base + i] < 0) c++;
    return c;
}
static int ival8(int ai)
{
    if (ai < 0) return 0;
    if (vst[ai] == V_INT || vst[ai] == V_BOOL)
        return vsa[ai];
    return 0;
}
int builtin_call19(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, x, y;
    s = name_str(nameid);
    np = npos8(base, nargs);
    a0 = argi8(base, nargs, 0);
    a1 = argi8(base, nargs, 1);
    a2 = argi8(base, nargs, 2);
    x = ival8(a0);
    y = ival8(a1);
    if (s_eq(s, "startswith") || s_eq(s, "endswith") ||
        s_eq(s, "contains")) {
        char *p, *q;
        int r, n, m;
        p = a0 >= 0 && vst[a0] == V_STR
            ? &spool[vsa[a0]] : "";
        q = a1 >= 0 && vst[a1] == V_STR
            ? &spool[vsa[a1]] : "";
        n = s_len(p);
        m = s_len(q);
        r = 0;
        if (s_eq(s, "startswith")) {
            r = m <= n;
            for (i = 0; i < m; i++)
                if (p[i] != q[i]) r = 0;
        } else if (s_eq(s, "endswith")) {
            r = m <= n;
            for (i = 0; i < m; i++)
                if (p[n - m + i] != q[i]) r = 0;
        } else {
            for (i = 0; i + m <= n; i++) {
                int k, match;
                match = 1;
                for (k = 0; k < m; k++)
                    if (p[i + k] != q[k]) match = 0;
                if (match) r = 1;
            }
        }
        vsp = base;
        push_bool(r);
        return 1;
    }
    if (s_eq(s, "repeat")) {
        if (a0 >= 0 && vst[a0] == V_STR) {
            char buf[128];
            int j, k;
            j = 0;
            for (k = 0; k < y; k++) {
                i = 0;
                while (spool[vsa[a0] + i] && j < 250)
                    buf[j++] = spool[vsa[a0] + i++];
            }
            buf[j] = 0;
            vsp = base;
            push_str(buf);
        } else if (a0 >= 0) {
            int arr, n, k, q;
            arr = new_array(0);
            n = coll_len(vst[a0], vsa[a0], vsb[a0]);
            for (k = 0; k < y; k++)
                for (q = 1; q <= n; q++) {
                    index_value(vst[a0], vsa[a0],
                                vsb[a0], V_INT, q,
                                0, 1);
                    arr_push(arr, vst[vsp - 1],
                             vsa[vsp - 1],
                             vsb[vsp - 1]);
                    vsp--;
                }
            vsp = base;
            push_val(V_ARR, arr, 0);
        } else {
            vsp = base;
            push_nothing();
        }
        return 1;
    }
    if (s_eq(s, "lpad") || s_eq(s, "rpad")) {
        char buf[128];
        char *p;
        int n, pad, j;
        p = a0 >= 0 && vst[a0] == V_STR
            ? &spool[vsa[a0]] : "";
        n = s_len(p);
        pad = y - n;
        if (pad < 0) pad = 0;
        j = 0;
        if (s_eq(s, "lpad"))
            while (pad-- > 0 && j < 250)
                buf[j++] = ' ';
        i = 0;
        while (p[i] && j < 250) buf[j++] = p[i++];
        if (s_eq(s, "rpad"))
            while (pad-- > 0 && j < 250)
                buf[j++] = ' ';
        buf[j] = 0;
        vsp = base;
        push_str(buf);
        return 1;
    }
    if (s_eq(s, "ncodeunits") || s_eq(s, "codeunit")) {
        int r;
        r = 0;
        if (a0 >= 0 && vst[a0] == V_STR) {
            if (s_eq(s, "ncodeunits"))
                r = s_len(&spool[vsa[a0]]);
            else if (y >= 1 &&
                     y <= s_len(&spool[vsa[a0]]))
                r = spool[vsa[a0] + y - 1] & 255;
        }
        vsp = base;
        push_int(r);
        return 1;
    }
    if (s_eq(s, "bitstring")) {
        char buf[20];
        unsigned int u;
        u = (unsigned int)x;
        for (i = 0; i < 16; i++)
            buf[i] = (u & (0x8000 >> i)) ? '1' : '0';
        buf[16] = 0;
        vsp = base;
        push_str(buf);
        return 1;
    }
    if (s_eq(s, "assert")) {
        if (a0 >= 0 && !truthy(vst[a0], vsa[a0],
                               vsb[a0]))
            seterr("AssertionError");
        vsp = base;
        push_nothing();
        return 1;
    }
    if (s_eq(s, "Array") || s_eq(s, "Vector") ||
        s_eq(s, "Tuple")) {
        /* Array{T}(undef, n) flavour: zeros(n)
           when given a count, else collect */
        int arr, n, k;
        arr = new_array(s_eq(s, "Tuple") ? 1 : 0);
        if (a0 >= 0 && vst[a0] == V_INT) {
            for (i = 0; i < x; i++)
                arr_push(arr, V_INT, 0, 0);
        } else if (a0 >= 0) {
            n = coll_len(vst[a0], vsa[a0], vsb[a0]);
            for (k = 1; k <= n; k++) {
                index_value(vst[a0], vsa[a0], vsb[a0],
                            V_INT, k, 0, 1);
                arr_push(arr, vst[vsp - 1],
                         vsa[vsp - 1], vsb[vsp - 1]);
                vsp--;
            }
        }
        vsp = base;
        push_val(s_eq(s, "Tuple") ? V_TUPLE : V_ARR,
                 arr, 0);
        return 1;
    }
    return 0;
}
