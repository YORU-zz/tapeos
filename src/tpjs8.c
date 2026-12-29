/* tpjs8.c - Tiny PocketJS array methods and
 * member calls, split from tpjs6.c for CC's
 * per-file relocation cap (B37). */
#include "tpjs.h"
Val *arr_method(Val *o, char *name,
                       Val *args, int n,
                       int *handled)
{
    static char b[120];
    static char sub[64];
    int i;
    int ai;
    *handled = 1;
    ai = o->n;
    if (s_eq(name, "push")) {
        for (i = 0; i < n; i++) {
            if (alen[ai] < MAXITEM) {
                aitems[ai][alen[ai]] = args[i];
                alen[ai]++;
            }
        }
        return mkint(alen[ai]);
    }
    if (s_eq(name, "pop")) {
        if (alen[ai] == 0)
            return mkundef();
        alen[ai]--;
        return mk(aitems[ai][alen[ai]].t,
                  aitems[ai][alen[ai]].n,
                  aitems[ai][alen[ai]].s);
    }
    if (s_eq(name, "join")) {
        char *sep;
        sep = (n > 0 && args[0].t == T_STR)
            ? args[0].s : ",";
        b[0] = 0;
        for (i = 0; i < alen[ai]; i++) {
            if (i > 0)
                s_ncpy(&b[s_len(b)], sep,
                       120 - s_len(b));
            val_str(&aitems[ai][i], sub, 64);
            s_ncpy(&b[s_len(b)], sub,
                   120 - s_len(b));
        }
        return mk(T_STR, 0, pool_str(b, s_len(b)));
    }
    if (s_eq(name, "indexOf") ||
        s_eq(name, "includes")) {
        int found;
        found = -1;
        if (n > 0) {
            for (i = 0; i < alen[ai]; i++) {
                if (aitems[ai][i].t == args[0].t &&
                    ((args[0].t == T_STR &&
                      s_eq(aitems[ai][i].s,
                           args[0].s)) ||
                     (args[0].t != T_STR &&
                      aitems[ai][i].n ==
                      args[0].n))) {
                    found = i;
                    break;
                }
            }
        }
        if (s_eq(name, "includes"))
            return mk(T_BOOL, found >= 0, "");
        return mkint(found);
    }
    if (s_eq(name, "slice")) {
        int a;
        int e;
        int ni;
        a = n > 0 ? to_int(&args[0]) : 0;
        e = n > 1 ? to_int(&args[1]) : alen[ai];
        if (a < 0)
            a = alen[ai] + a;
        if (e < 0)
            e = alen[ai] + e;
        if (a < 0)
            a = 0;
        if (e > alen[ai])
            e = alen[ai];
        ni = new_arr();
        for (i = a; i < e; i++) {
            if (alen[ni] < MAXITEM) {
                aitems[ni][alen[ni]] =
                    aitems[ai][i];
                alen[ni]++;
            }
        }
        return mk(T_ARR, ni, "");
    }
    if (s_eq(name, "reverse")) {
        int j;
        Val t;
        j = alen[ai] - 1;
        i = 0;
        while (i < j) {
            t = aitems[ai][i];
            aitems[ai][i] = aitems[ai][j];
            aitems[ai][j] = t;
            i++;
            j--;
        }
        return mk(T_ARR, ai, "");
    }
    *handled = 0;
    return mkundef();
}
Val *member_call(Val *obj, char *name,
                 Val *args, int n, int *handled)
{
    int i;
    int r;
    /* console.log / Math.* are parsed as
       member calls on undefined globals:
       handled by name in tpjs4 via obj tag.
       Here obj may be a marker string. */
    if (obj->t == T_STR &&
        s_eq(obj->s, "\1console")) {
        *handled = 1;
        if (s_eq(name, "log") ||
            s_eq(name, "error")) {
            for (i = 0; i < n; i++) {
                if (i > 0)
                    out_s(" ");
                print_val(&args[i]);
            }
            out_s("\r\n");
            return mkundef();
        }
        *handled = 0;
        return mkundef();
    }
    if (obj->t == T_STR &&
        s_eq(obj->s, "\1Math")) {
        *handled = 1;
        if (n == 0)
            return mkint(0);
        r = to_int(&args[0]);
        if (s_eq(name, "abs"))
            return mkfloat(
                to_milli(&args[0]) < 0
                    ? -to_milli(&args[0])
                    : to_milli(&args[0]));
        if (s_eq(name, "floor")) {
            int m;
            m = to_milli(&args[0]);
            if (m < 0 && m % 1000 != 0)
                return mkint(m / 1000 - 1);
            return mkint(m / 1000);
        }
        if (s_eq(name, "ceil")) {
            int m;
            m = to_milli(&args[0]);
            if (m > 0 && m % 1000 != 0)
                return mkint(m / 1000 + 1);
            return mkint(m / 1000);
        }
        if (s_eq(name, "round")) {
            int m;
            m = to_milli(&args[0]);
            if (m >= 0)
                return mkint((m + 500) / 1000);
            return mkint((m - 500) / 1000);
        }
        if (s_eq(name, "max") ||
            s_eq(name, "min")) {
            int rm;
            rm = to_milli(&args[0]);
            for (i = 1; i < n; i++) {
                int x;
                x = to_milli(&args[i]);
                if (s_eq(name, "max") && x > rm)
                    rm = x;
                if (s_eq(name, "min") && x < rm)
                    rm = x;
            }
            return mkfloat(rm);
        }
        if (s_eq(name, "pow")) {
            int e;
            int acc;
            e = n > 1 ? to_int(&args[1]) : 0;
            acc = 1;
            while (e > 0) {
                acc = acc * r;
                e--;
            }
            return mkint(acc);
        }
        *handled = 0;
        return mkundef();
    }
    if (obj->t == T_STR &&
        s_eq(obj->s, "\1Object")) {
        *handled = 1;
        if (s_eq(name, "keys") && n > 0 &&
            args[0].t == T_OBJ) {
            int ai;
            int oi;
            ai = new_arr();
            oi = args[0].n;
            for (i = 0; i < onprop[oi]; i++) {
                if (alen[ai] < MAXITEM) {
                    aitems[ai][alen[ai]] =
                        *mk(T_STR, 0,
                            pool_str(
                              okey[oi][i],
                              s_len(
                                okey[oi][i])));
                    alen[ai]++;
                }
            }
            return mk(T_ARR, ai, "");
        }
        *handled = 0;
        return mkundef();
    }
    if (obj->t == T_STR &&
        s_eq(obj->s, "\1JSON")) {
        *handled = 1;
        if (s_eq(name, "stringify") && n > 0) {
            static char jb[120];
            int oi;
            jb[0] = 0;
            if (args[0].t == T_OBJ) {
                oi = args[0].n;
                s_ncpy(jb, "{", 120);
                for (i = 0; i < onprop[oi];
                     i++) {
                    char sub[64];
                    if (i > 0)
                        s_ncpy(
                          &jb[s_len(jb)], ",",
                          120 - s_len(jb));
                    s_ncpy(&jb[s_len(jb)],
                           "\"", 120 - s_len(jb));
                    s_ncpy(&jb[s_len(jb)],
                           okey[oi][i],
                           120 - s_len(jb));
                    s_ncpy(&jb[s_len(jb)],
                           "\":",
                           120 - s_len(jb));
                    if (oval[oi][i].t ==
                        T_STR) {
                        s_ncpy(
                          &jb[s_len(jb)], "\"",
                          120 - s_len(jb));
                        s_ncpy(
                          &jb[s_len(jb)],
                          oval[oi][i].s,
                          120 - s_len(jb));
                        s_ncpy(
                          &jb[s_len(jb)], "\"",
                          120 - s_len(jb));
                    } else {
                        val_str(&oval[oi][i],
                                sub, 64);
                        s_ncpy(
                          &jb[s_len(jb)], sub,
                          120 - s_len(jb));
                    }
                }
                s_ncpy(&jb[s_len(jb)], "}",
                       120 - s_len(jb));
            } else
                val_str(&args[0], jb, 120);
            return mk(T_STR, 0,
                      pool_str(jb, s_len(jb)));
        }
        *handled = 0;
        return mkundef();
    }
    if (obj->t == T_OBJ) {
        int oc;
        oc = oclass[obj->n];
        while (oc >= 0) {
            for (i = 0; i < nmethod; i++) {
                if (mclass[i] == oc &&
                    s_eq(mname[i], name)) {
                    *handled = 1;
                    return call_body(
                        mparams[i], mbody[i],
                        args, n, obj);
                }
            }
            oc = cparent[oc];
        }
        *handled = 0;
        return mkundef();
    }
    if (obj->t == T_STR)
        return str_method(obj, name, args, n,
                          handled);
    if (obj->t == T_ARR)
        return arr_method(obj, name, args, n,
                          handled);
    *handled = 0;
    return mkundef();
}
