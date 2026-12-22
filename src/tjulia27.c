/* tjulia27.c - Tiny Julia builtins (type/io 2) */
#include "tjulia.h"

int builtin_call4(int nameid, int base, int nargs);
int argi(int base, int nargs, int want);
int npos_args(int base, int nargs);
int kwarg(int base, int nargs, char *name);
void ret1(int base, int t, int a, int b);
int builtin_call10(int nameid, int base, int nargs)
{
    char *s;
    int np, a0, a1, a2, i, j;
    s = name_str(nameid);
    np = npos_args(base, nargs);
    a0 = argi(base, nargs, 0);
    a1 = argi(base, nargs, 1);
    a2 = argi(base, nargs, 2);
    if (s_eq(s, "typeof")) {
        char *tn;
        tn = a0 >= 0 ? type_name_of(vst[a0], vsa[a0],
                                    vsb[a0])
                     : "Nothing";
        ret1(base, V_STR, spool_add(tn, s_len(tn)), 0);
        return 1;
    }
    if (s_eq(s, "isa")) {
        int want, got, ok;
        want = TY_ANY;
        got = V_NOTHING;
        if (a1 >= 0 && vst[a1] == V_FUNC)
            want = type_id_by_name(vsa[a1]);
        if (a0 >= 0)
            got = type_id_of(vst[a0], vsa[a0], vsb[a0]);
        ok = want == TY_ANY || want == got ||
             (want == TY_INTEGER && got == V_INT) ||
             (want == TY_NUMBER &&
              (got == V_INT || got == V_BOOL)) ||
             (want == TY_ABSSTR && got == V_STR) ||
             (want == TY_ABSARR &&
              (got == V_ARR || got == V_RANGE)) ||
             (want == TY_FUNCTION && got == V_FUNC);
        ret1(base, V_BOOL, ok, 0);
        return 1;
    }
    if (s_eq(s, "convert") || s_eq(s, "Int") ||
        s_eq(s, "Int64") || s_eq(s, "Float64") ||
        s_eq(s, "Bool") || s_eq(s, "String") ||
        s_eq(s, "Char") || s_eq(s, "Symbol")) {
        int target, src_i;
        char *tn;
        if (s_eq(s, "convert")) {
            target = a0 >= 0 && vst[a0] == V_FUNC
                ? vsa[a0] : -1;
            src_i = a1;
        } else {
            target = nameid;
            src_i = a0;
        }
        tn = target >= 0 ? name_str(target) : "";
        if (src_i < 0) {
            ret1(base, V_NOTHING, 0, 0);
            return 1;
        }
        if (s_eq(tn, "String") || s_eq(tn, "Char")) {
            char buf[160];
            val_to_str(vst[src_i], vsa[src_i],
                       vsb[src_i], buf, 160, 0);
            ret1(base, V_STR,
                 spool_add(buf, s_len(buf)), 0);
        } else if (s_eq(tn, "Symbol")) {
            char buf[80];
            val_to_str(vst[src_i], vsa[src_i],
                       vsb[src_i], buf, 80, 0);
            ret1(base, V_SYM, intern(buf), 0);
        } else if (s_eq(tn, "Bool")) {
            ret1(base, V_BOOL,
                 truthy(vst[src_i], vsa[src_i],
                        vsb[src_i]), 0);
        } else if (vst[src_i] == V_STR) {
            /* parse integer string */
            char *p;
            int v, neg;
            p = &spool[vsa[src_i]];
            v = 0;
            neg = 0;
            i = 0;
            while (p[i] == ' ') i++;
            if (p[i] == '-') { neg = 1; i++; }
            else if (p[i] == '+') i++;
            while (p[i] >= '0' && p[i] <= '9') {
                v = v * 10 + p[i] - '0';
                i++;
            }
            ret1(base, V_INT, neg ? -v : v, 0);
        } else {
            ret1(base, V_INT,
                 to_int(vst[src_i], vsa[src_i],
                        vsb[src_i]), 0);
        }
        return 1;
    }
    if (s_eq(s, "parse") || s_eq(s, "tryparse")) {
        char *p;
        int v, neg, any, kw, bse;
        if (a1 < 0 || vst[a1] != V_STR) {
            if (s_eq(s, "tryparse"))
                ret1(base, V_NOTHING, 0, 0);
            else {
                seterr("parse: expected String");
                ret1(base, V_NOTHING, 0, 0);
            }
            return 1;
        }
        kw = kwarg(base, nargs, "base");
        bse = kw >= 0 ? to_int(vst[kw], vsa[kw],
                               vsb[kw]) : 10;
        p = &spool[vsa[a1]];
        v = 0;
        neg = 0;
        any = 0;
        i = 0;
        while (p[i] == ' ') i++;
        if (p[i] == '-') { neg = 1; i++; }
        else if (p[i] == '+') i++;
        while (p[i]) {
            int d;
            if (p[i] >= '0' && p[i] <= '9')
                d = p[i] - '0';
            else if (p[i] >= 'a' && p[i] <= 'z')
                d = p[i] - 'a' + 10;
            else if (p[i] >= 'A' && p[i] <= 'Z')
                d = p[i] - 'A' + 10;
            else break;
            if (d >= bse) break;
            v = v * bse + d;
            any = 1;
            i++;
        }
        if (!any && s_eq(s, "tryparse")) {
            ret1(base, V_NOTHING, 0, 0);
        } else if (!any) {
            seterr("ArgumentError: parse");
            ret1(base, V_NOTHING, 0, 0);
        } else {
            ret1(base, V_INT, neg ? -v : v, 0);
        }
        return 1;
    }
    return builtin_call4(nameid, base, nargs);
}
