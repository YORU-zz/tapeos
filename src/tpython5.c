/* tpython5.c - Tiny Python builtins */
#include "tpython.h"
Val *builtin(char *name, Val *args, int n,
                   int *handled)
{
    int i;
    int li;
    static char buf[120];
    *handled = 1;
    if (s_eq(name, "print")) {
        for (i = 0; i < n; i++) {
            if (i > 0)
                out_s(" ");
            print_val(&args[i]);
        }
        out_s("\r\n");
        return mknone();
    }
    if (s_eq(name, "len")) {
        if (n != 1) { seterr("len() args"); return mknone(); }
        if (args[0].t == T_STR)
            return mkint(s_len(args[0].s));
        if (args[0].t == T_LIST)
            return mkint(llen[args[0].n]);
        seterr("len() of unsized");
        return mknone();
    }
    if (s_eq(name, "str")) {
        if (n == 0)
            return mk(T_STR, 0, pool_str("", 0));
        val_str(&args[0], buf, 120, 0);
        return mk(T_STR, 0,
                  pool_str(buf, s_len(buf)));
    }
    if (s_eq(name, "int")) {
        if (n == 0)
            return mkint(0);
        return mkint(to_int(&args[0]));
    }
    if (s_eq(name, "bool"))
        return mk(T_BOOL, n ? truthy(&args[0]) : 0,
                  NULL);
    if (s_eq(name, "abs"))
        return mkint(args[0].n < 0 ?
                     -args[0].n : args[0].n);
    if (s_eq(name, "chr")) {
        buf[0] = args[0].n;
        buf[1] = 0;
        return mk(T_STR, 0, pool_str(buf, 1));
    }
    if (s_eq(name, "ord"))
        return mkint(args[0].s[0]);
    if (s_eq(name, "range")) {
        int a;
        int b;
        int step;
        a = 0;
        step = 1;
        if (n == 1)
            b = to_int(&args[0]);
        else if (n >= 2) {
            a = to_int(&args[0]);
            b = to_int(&args[1]);
            if (n >= 3)
                step = to_int(&args[2]);
        } else {
            seterr("range() args");
            return mknone();
        }
        if (step == 0) {
            seterr("range() step 0");
            return mknone();
        }
        li = new_list();
        i = a;
        while ((step > 0 && i < b) ||
               (step < 0 && i > b)) {
            if (llen[li] >= MAXITEM) {
                seterr("range too long");
                break;
            }
            litems[li][llen[li]++] = *mkint(i);
            i += step;
        }
        return mk(T_LIST, li, NULL);
    }
    if (s_eq(name, "min") || s_eq(name, "max") ||
        s_eq(name, "sum")) {
        int best;
        int cnt;
        cnt = 0;
        best = 0;
        if (n == 1 && args[0].t == T_LIST) {
            li = args[0].n;
            for (i = 0; i < llen[li]; i++) {
                int x;
                x = to_int(&litems[li][i]);
                if (cnt == 0)
                    best = x;
                else if (s_eq(name, "sum"))
                    best += x;
                else if (s_eq(name, "min") &&
                         x < best)
                    best = x;
                else if (s_eq(name, "max") &&
                         x > best)
                    best = x;
                cnt++;
            }
        } else {
            for (i = 0; i < n; i++) {
                int x;
                x = to_int(&args[i]);
                if (cnt == 0)
                    best = x;
                else if (s_eq(name, "sum"))
                    best += x;
                else if (s_eq(name, "min") &&
                         x < best)
                    best = x;
                else if (s_eq(name, "max") &&
                         x > best)
                    best = x;
                cnt++;
            }
        }
        if (cnt == 0 && !s_eq(name, "sum"))
            seterr("empty min/max");
        return mkint(best);
    }
    if (s_eq(name, "sorted")) {
        int j;
        if (n != 1 || args[0].t != T_LIST) {
            seterr("sorted() args");
            return mknone();
        }
        li = new_list();
        for (i = 0; i < llen[args[0].n]; i++)
            litems[li][llen[li]++] =
                litems[args[0].n][i];
        for (i = 0; i < llen[li]; i++)
            for (j = i + 1; j < llen[li]; j++)
                if (to_int(&litems[li][j]) <
                    to_int(&litems[li][i])) {
                    Val tmp;
                    tmp = litems[li][i];
                    litems[li][i] = litems[li][j];
                    litems[li][j] = tmp;
                }
        return mk(T_LIST, li, NULL);
    }
    if (s_eq(name, "type")) {
        char *tn;
        tn = "NoneType";
        if (n >= 1) {
            if (args[0].t == T_INT) tn = "int";
            else if (args[0].t == T_STR) tn = "str";
            else if (args[0].t == T_LIST) tn = "list";
            else if (args[0].t == T_BOOL) tn = "bool";
            else if (args[0].t == T_FILE) tn = "file";
        }
        return mk(T_STR, 0, pool_str(tn, s_len(tn)));
    }
    if (s_eq(name, "list")) {
        li = new_list();
        if (n == 1 && args[0].t == T_LIST)
            for (i = 0; i < llen[args[0].n]; i++)
                litems[li][llen[li]++] =
                    litems[args[0].n][i];
        else if (n == 1 && args[0].t == T_STR)
            for (i = 0; args[0].s[i] &&
                 llen[li] < MAXITEM; i++) {
                buf[0] = args[0].s[i];
                buf[1] = 0;
                litems[li][llen[li]++] = *mk(T_STR, 0, pool_str(buf, 1));
            }
        return mk(T_LIST, li, NULL);
    }
    if (s_eq(name, "open")) {
        int idx;
        if (n < 1 || args[0].t != T_STR) {
            seterr("open() needs a path");
            return mknone();
        }
        idx = pyf_open(args[0].s,
                       n > 1 &&
                       args[1].t == T_STR
                           ? args[1].s
                           : "r");
        if (idx < 0) {
            seterr("open() failed");
            return mknone();
        }
        return mk(T_FILE, idx, NULL);
    }
    *handled = 0;
    return mknone();
}

