/* tpjs6.c - Tiny PocketJS builtins */
#include "tpjs.h"
Val *builtin(char *name, Val *args, int n,
             int *handled)
{
    char b[96];
    int i;
    int r;
    *handled = 1;
    if (s_eq(name, "parseInt")) {
        if (n > 0)
            return mkint(to_int(&args[0]));
        return mkint(0);
    }
    if (s_eq(name, "String")) {
        if (n > 0) {
            val_str(&args[0], b, 96);
            return mk(T_STR, 0,
                      pool_str(b, s_len(b)));
        }
        return mk(T_STR, 0, "");
    }
    if (s_eq(name, "Number")) {
        if (n > 0)
            return mkint(to_int(&args[0]));
        return mkint(0);
    }
    if (s_eq(name, "Boolean")) {
        if (n > 0)
            return mk(T_BOOL, truthy(&args[0]), "");
        return mk(T_BOOL, 0, "");
    }
    if (s_eq(name, "isNaN")) {
        return mk(T_BOOL, 0, "");
    }
    if (s_eq(name, "exit")) {
        exitcode = n > 0 ? to_int(&args[0]) : 0;
        flow = 4;
        return mkundef();
    }
    *handled = 0;
    i = 0;
    r = i;
    return mkint(r);
}
static Val *str_method(Val *o, char *name,
                       Val *args, int n,
                       int *handled)
{
    char b[120];
    int i;
    int j;
    int a;
    int e;
    *handled = 1;
    if (s_eq(name, "toUpperCase") ||
        s_eq(name, "toLowerCase")) {
        int up;
        up = s_eq(name, "toUpperCase");
        s_ncpy(b, o->s, 120);
        for (i = 0; b[i]; i++) {
            if (up && b[i] >= 'a' && b[i] <= 'z')
                b[i] = b[i] - 32;
            if (!up && b[i] >= 'A' && b[i] <= 'Z')
                b[i] = b[i] + 32;
        }
        return mk(T_STR, 0, pool_str(b, s_len(b)));
    }
    if (s_eq(name, "trim")) {
        a = 0;
        e = s_len(o->s);
        while (a < e && o->s[a] == ' ')
            a++;
        while (e > a && o->s[e - 1] == ' ')
            e--;
        return mk(T_STR, 0,
                  pool_str(&o->s[a], e - a));
    }
    if (s_eq(name, "charAt")) {
        i = n > 0 ? to_int(&args[0]) : 0;
        if (i < 0 || i >= s_len(o->s))
            return mk(T_STR, 0, "");
        b[0] = o->s[i];
        b[1] = 0;
        return mk(T_STR, 0, pool_str(b, 1));
    }
    if (s_eq(name, "substring") ||
        s_eq(name, "slice")) {
        a = n > 0 ? to_int(&args[0]) : 0;
        e = n > 1 ? to_int(&args[1])
                  : s_len(o->s);
        if (a < 0)
            a = 0;
        if (e > s_len(o->s))
            e = s_len(o->s);
        if (e < a)
            e = a;
        return mk(T_STR, 0,
                  pool_str(&o->s[a], e - a));
    }
    if (s_eq(name, "indexOf") ||
        s_eq(name, "includes")) {
        int found;
        found = -1;
        if (n > 0 && args[0].t == T_STR) {
            int ls;
            int lt;
            ls = s_len(o->s);
            lt = s_len(args[0].s);
            for (i = 0; i + lt <= ls; i++) {
                for (j = 0; j < lt; j++) {
                    if (o->s[i + j] !=
                        args[0].s[j])
                        break;
                }
                if (j == lt) {
                    found = i;
                    break;
                }
            }
        }
        if (s_eq(name, "includes"))
            return mk(T_BOOL, found >= 0, "");
        return mkint(found);
    }
    if (s_eq(name, "split")) {
        int ai;
        int start;
        char sep;
        ai = new_arr();
        sep = (n > 0 && args[0].t == T_STR &&
               args[0].s[0]) ? args[0].s[0] : 0;
        start = 0;
        for (i = 0;; i++) {
            if (o->s[i] == sep || o->s[i] == 0) {
                if (alen[ai] < MAXITEM) {
                    Val v;
                    v = *mk(T_STR, 0,
                        pool_str(&o->s[start],
                                 i - start));
                    aitems[ai][alen[ai]] = v;
                    alen[ai]++;
                }
                start = i + 1;
                if (o->s[i] == 0)
                    break;
            }
        }
        return mk(T_ARR, ai, "");
    }
    *handled = 0;
    return mkundef();
}
static Val *arr_method(Val *o, char *name,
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
            return mkint(r < 0 ? -r : r);
        if (s_eq(name, "floor") ||
            s_eq(name, "round") ||
            s_eq(name, "ceil"))
            return mkint(r);
        if (s_eq(name, "max") ||
            s_eq(name, "min")) {
            for (i = 1; i < n; i++) {
                int x;
                x = to_int(&args[i]);
                if (s_eq(name, "max") && x > r)
                    r = x;
                if (s_eq(name, "min") && x < r)
                    r = x;
            }
            return mkint(r);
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
    if (obj->t == T_STR)
        return str_method(obj, name, args, n,
                          handled);
    if (obj->t == T_ARR)
        return arr_method(obj, name, args, n,
                          handled);
    *handled = 0;
    return mkundef();
}
