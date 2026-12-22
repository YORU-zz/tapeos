/* tjulia41.c - Tiny Julia builtins (io) */
#include "tjulia.h"

int builtin_call4(int nameid, int base, int nargs);
int builtin_call10(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
int cmp_vals(int t1, int a1, int b1, int t2, int a2, int b2);
void sort_array(int arr, int rev);
int copy_array(int t, int a, int b);
void call1(int ft, int fa, int fb, int t, int a, int b, int base);
int builtin_call(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "print") || s_eq(s, "println") ||
        s_eq(s, "show") || s_eq(s, "display")) {
        int start;
        start = 0;
        if ((s_eq(s, "show") || s_eq(s, "display")) &&
            np >= 2)
            start = 1;
        for (i = start; i < np; i++) {
            int ai;
            ai = argi(base, nargs, i);
            print_val(vst[ai], vsa[ai], vsb[ai],
                      s_eq(s, "show"));
        }
        if (s_eq(s, "println") || s_eq(s, "display"))
            out_s("\r\n");
        ret1(base, V_NOTHING, 0, 0);
        return 1;
    }
    if (s_eq(s, "repr")) {
        char buf[128];
        if (a0 < 0) { ret1(base, V_STR,
                           spool_add("", 0), 0); return 1; }
        val_to_str(vst[a0], vsa[a0], vsb[a0], buf,
                   256, 1);
        ret1(base, V_STR, spool_add(buf, s_len(buf)), 0);
        return 1;
    }
    if (s_eq(s, "string")) {
        char buf[128];
        int kw;
        kw = kwarg(base, nargs, "base");
        if (kw >= 0 && np >= 1) {
            /* string(n, base=b) */
            int v, bse, neg, p;
            char tmp[40];
            v = to_int(vst[a0], vsa[a0], vsb[a0]);
            bse = to_int(vst[kw], vsa[kw], vsb[kw]);
            if (bse < 2 || bse > 36) bse = 10;
            neg = v < 0;
            if (neg) v = -v;
            p = 39;
            tmp[p] = 0;
            if (v == 0) tmp[--p] = '0';
            while (v > 0) {
                int d;
                d = v % bse;
                tmp[--p] = d < 10 ? '0' + d
                                  : 'a' + d - 10;
                v = v / bse;
            }
            if (neg) tmp[--p] = '-';
            ret1(base, V_STR,
                 spool_add(&tmp[p], s_len(&tmp[p])), 0);
            return 1;
        }
        buf[0] = 0;
        for (i = 0; i < np; i++) {
            char part[160];
            int ai, p, q;
            ai = argi(base, nargs, i);
            val_to_str(vst[ai], vsa[ai], vsb[ai],
                       part, 160, 0);
            p = s_len(buf);
            q = 0;
            while (part[q] && p < 250)
                buf[p++] = part[q++];
            buf[p] = 0;
        }
        ret1(base, V_STR, spool_add(buf, s_len(buf)), 0);
        return 1;
    }
    if (s_eq(s, "readline")) {
        int n;
        if (a0 >= 0)
            print_val(vst[a0], vsa[a0], vsb[a0], 0);
        n = __cc_getlin(linebuf, 500);
        if (n < 0) linebuf[0] = 0;
        ret1(base, V_STR,
             spool_add(linebuf, s_len(linebuf)), 0);
        return 1;
    }
    if (s_eq(s, "exit")) {
        exitcode = a0 >= 0
            ? to_int(vst[a0], vsa[a0], vsb[a0]) : 0;
        haltflag = 1;
        flow = FLOW_RETURN;
        ret1(base, V_NOTHING, 0, 0);
        return 1;
    }
    return builtin_call10(nameid, base, nargs);
}
