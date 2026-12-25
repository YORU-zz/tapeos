/* tlua14.c - Tiny Lua table library */
#include "tlua.h"
#define B_TAB_INSERT 141
#define B_TAB_REMOVE 142
#define B_TAB_CONCAT 143
#define B_TAB_SORT 144
#define B_TAB_PACK 145
#define B_TAB_UNPACK 146

Val *tl_table_builtin(int code, Val *args, int nargs)
{
    char buf[128];
    int i;
    int j;
    int n;
    /* table library */
    if (code >= 141 && code <= 146) {
        int ti;
        if (code == B_TAB_PACK) {
            Val tab;
            Val k;
            tab.t = T_TABLE;
            tab.n = new_table();
            tab.s = "";
            for (i = 0; i < nargs; i++) {
                k.t = T_INT;
                k.n = i + 1;
                k.s = "";
                table_set(&tab, &k, &args[i]);
            }
            k.t = T_STR;
            k.n = 0;
            k.s = pool_cstr("n");
            {
                Val nv;
                nv = *mkint(nargs);
                table_set(&tab, &k, &nv);
            }
            return tl_ret1(&tab);
        }
        if (nargs < 1 || args[0].t != T_TABLE) {
            seterr("table function expects a table");
            return tl_ret1(mknil());
        }
        ti = args[0].n;
        if (code == B_TAB_INSERT) {
            int pos;
            Val v;
            n = table_border(ti);
            if (nargs >= 3) {
                pos = tl_arg_int(args, nargs, 1, n + 1);
                v = args[2];
            } else {
                pos = n + 1;
                v = nargs >= 2 ? args[1] : *mknil();
            }
            for (i = n; i >= pos; i--) {
                Val k1;
                Val k2;
                Val old;
                k1.t = T_INT; k1.n = i; k1.s = "";
                k2.t = T_INT; k2.n = i + 1; k2.s = "";
                old = *table_get(&args[0], &k1);
                table_set(&args[0], &k2, &old);
            }
            {
                Val k;
                k.t = T_INT; k.n = pos; k.s = "";
                table_set(&args[0], &k, &v);
            }
            mn = 0;
            return mknil();
        }
        if (code == B_TAB_REMOVE) {
            int pos;
            Val removed;
            n = table_border(ti);
            pos = tl_arg_int(args, nargs, 1, n);
            {
                Val k;
                k.t = T_INT; k.n = pos; k.s = "";
                removed = *table_get(&args[0], &k);
            }
            for (i = pos; i < n; i++) {
                Val k1;
                Val k2;
                Val next;
                k1.t = T_INT; k1.n = i; k1.s = "";
                k2.t = T_INT; k2.n = i + 1; k2.s = "";
                next = *table_get(&args[0], &k2);
                table_set(&args[0], &k1, &next);
            }
            {
                Val k;
                Val nilv;
                k.t = T_INT; k.n = n; k.s = "";
                nilv = *mknil();
                table_set(&args[0], &k, &nilv);
            }
            return tl_ret1(&removed);
        }
        if (code == B_TAB_CONCAT) {
            char sep[32];
            char out[256];
            int a;
            int b;
            tl_arg_str(args, nargs, 1, sep, 32);
            n = table_border(ti);
            a = tl_arg_int(args, nargs, 2, 1);
            b = tl_arg_int(args, nargs, 3, n);
            j = 0;
            for (i = a; i <= b; i++) {
                Val k;
                Val v;
                k.t = T_INT; k.n = i; k.s = "";
                v = *table_get(&args[0], &k);
                if (i > a) {
                    int t;
                    for (t = 0; sep[t] && j < 250; t++) {
                        out[j] = sep[t];
                        j++;
                    }
                }
                val_str(&v, buf, 128);
                {
                    int t;
                    for (t = 0; buf[t] && j < 250; t++) {
                        out[j] = buf[t];
                        j++;
                    }
                }
            }
            out[j] = 0;
            return tl_ret1(tl_mkstr(out));
        }
        if (code == B_TAB_SORT) {
            n = table_border(ti);
            for (i = 2; i <= n; i++) {
                Val k;
                Val cur;
                k.t = T_INT; k.n = i; k.s = "";
                cur = *table_get(&args[0], &k);
                j = i - 1;
                while (j >= 1) {
                    Val kj;
                    Val prev;
                    int before;
                    kj.t = T_INT; kj.n = j; kj.s = "";
                    prev = *table_get(&args[0], &kj);
                    if (nargs >= 2 &&
                        (args[1].t == T_FUNC ||
                         args[1].t == T_BUILTIN)) {
                        Val cargs[2];
                        Val r;
                        cargs[0] = cur;
                        cargs[1] = prev;
                        r = *call_value(&args[1], cargs, 2);
                        before = truthy(&r);
                    } else if (cur.t == T_STR &&
                               prev.t == T_STR) {
                        int t;
                        t = 0;
                        while (cur.s[t] &&
                               cur.s[t] == prev.s[t])
                            t++;
                        before = (cur.s[t] & 255) <
                            (prev.s[t] & 255);
                    } else {
                        before = cur.n < prev.n;
                    }
                    if (!before)
                        break;
                    {
                        Val knext;
                        knext.t = T_INT;
                        knext.n = j + 1;
                        knext.s = "";
                        table_set(&args[0], &knext, &prev);
                    }
                    j--;
                }
                {
                    Val kpos;
                    kpos.t = T_INT;
                    kpos.n = j + 1;
                    kpos.s = "";
                    table_set(&args[0], &kpos, &cur);
                }
            }
            mn = 0;
            return mknil();
        }
        if (code == B_TAB_UNPACK) {
            int a;
            int b;
            n = table_border(ti);
            a = tl_arg_int(args, nargs, 1, 1);
            b = tl_arg_int(args, nargs, 2, n);
            mn = 0;
            for (i = a; i <= b && mn < MAXARGS; i++) {
                Val k;
                k.t = T_INT; k.n = i; k.s = "";
                mvals[mn] = *table_get(&args[0], &k);
                mn++;
            }
            if (mn > 0)
                return mk(mvals[0].t, mvals[0].n, mvals[0].s);
            return mknil();
        }
    }
    seterr("unknown builtin");
    mn = 0;
    return mknil();
}
