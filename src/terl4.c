/* terl4.c - Tiny Erlang BIFs + main.
 * Usage (82 argument convention: argument form
 * runs to completion, stdout is the program's
 * own output only; -V banner, -h help):
 *   TERL FILE.ERL [args...]   (main/0 or main/1
 *                              or start/0)
 *   TERL -eval "expr."
 *   TERL                      (shell: expr. per
 *                              line, q(). to quit)
 *   TERL -V */
#include "terl.h"


int need_int(int v)
{
    if (vtype[v] != V_INT) {
        seterr("badarg");
        return 0;
    }
    return vx[v];
}
void print_string_val(int v)
{
    while (vtype[v] == V_CONS) {
        if (vtype[vx[v]] == V_INT)
            __cc_conout(vx[vx[v]] & 255);
        v = vy[v];
    }
}
void io_format(int fmt, int args)
{
    int ai;
    ai = args;
    while (vtype[fmt] == V_CONS) {
        int c;
        c = vx[vx[fmt]];
        fmt = vy[fmt];
        if (c != '~') {
            __cc_conout(c & 255);
            continue;
        }
        if (vtype[fmt] != V_CONS) break;
        c = vx[vx[fmt]];
        fmt = vy[fmt];
        /* skip width digits / padding specs */
        while ((c >= '0' && c <= '9') || c == '.' ||
               c == '-' || c == '*') {
            if (vtype[fmt] != V_CONS) break;
            c = vx[vx[fmt]];
            fmt = vy[fmt];
        }
        if (c == 'n') { out_s("\r\n"); continue; }
        if (c == '~') { __cc_conout('~'); continue; }
        if (vtype[ai] != V_CONS) continue;
        if (c == 'p' || c == 'w')
            print_val(vx[ai], 0);
        else if (c == 's')
            print_string_val(vx[ai]);
        else if (c == 'B' || c == 'b') {
            if (vtype[vx[ai]] == V_INT)
                out_n(vx[vx[ai]]);
        } else if (c == 'c') {
            if (vtype[vx[ai]] == V_INT)
                __cc_conout(vx[vx[ai]] & 255);
        } else if (c == 'a') {
            if (vtype[vx[ai]] == V_ATOM)
                out_s(atomname[vx[vx[ai]]]);
        }
        ai = vy[ai];
    }
}
int str_to_list(char *s)
{
    int v, i;
    v = mknil();
    rpush(v);
    for (i = s_len(s) - 1; i >= 0; i--) {
        v = mkcons(mkint(s[i] & 255), v);
        rootstk_update(v);
    }
    rpop();
    return v;
}
int list_to_cstr(int v, char *buf, int cap)
{
    int i;
    i = 0;
    while (vtype[v] == V_CONS && i < cap - 1) {
        if (vtype[vx[v]] == V_INT)
            buf[i++] = (char)(vx[vx[v]] & 255);
        v = vy[v];
    }
    buf[i] = 0;
    return i;
}
int seq_list(int a, int b)
{
    int v, i;
    v = mknil();
    rpush(v);
    for (i = b; i >= a; i--) {
        v = mkcons(mkint(i), v);
        rootstk_update(v);
    }
    rpop();
    return v;
}
int sort_list(int v)
{
    /* insertion sort via repeated min extract;
     * small lists only */
    int out, rest;
    out = mknil();
    rest = v;
    rpush(out); rpush(rest);
    while (vtype[rest] == V_CONS) {
        int minv, t, newrest, acc;
        minv = vx[rest];
        t = vy[rest];
        while (vtype[t] == V_CONS) {
            if (term_cmp_pub(vx[t], minv) < 0)
                minv = vx[t];
            t = vy[t];
        }
        /* remove one minv */
        newrest = mknil();
        acc = mknil();
        rpush(newrest); rpush(acc); rpush(minv);
        t = rest;
        {
            int removed;
            removed = 0;
            while (vtype[t] == V_CONS) {
                if (!removed &&
                    val_eq(vx[t], minv)) {
                    removed = 1;
                } else {
                    acc = mkcons(vx[t], acc);
                    /* acc is second root from top
                     * after minv push: use direct */
                    rootstk_update(acc);
                }
                t = vy[t];
            }
        }
        newrest = list_reverse_into(acc, mknil());
        rpop(); rpop(); rpop();
        out = list_reverse_into(
            mkcons(minv, list_reverse_into(out,
                                           mknil())),
            mknil());
        rest = newrest;
        /* refresh roots */
        rpop(); rpop();
        rpush(out); rpush(rest);
    }
    rpop(); rpop();
    return out;
}
/* returns 1 if handled; special: 1 = listop,
 * 2 = apply */
int bif_call(int mod, int atom, int arity,
             int *args, int *out, int *special)
{
    int a0, a1;
    a0 = arity > 0 ? args[0] : mknil();
    a1 = arity > 1 ? args[1] : mknil();
    *special = 0;
    if (mod >= 0 && atom_is(mod, "io")) {
        if (atom_is(atom, "format")) {
            io_format(a0, arity > 1 ? a1 : mknil());
            *out = mkatom(atom_ok);
            return 1;
        }
        if (atom_is(atom, "put_chars") && arity == 1) {
            print_string_val(a0);
            *out = mkatom(atom_ok);
            return 1;
        }
        if (atom_is(atom, "nl") && arity == 0) {
            out_s("\r\n");
            *out = mkatom(atom_ok);
            return 1;
        }
        if (atom_is(atom, "get_line")) {
            char buf[96];
            int n;
            if (arity > 0) print_string_val(a0);
            n = __cc_getlin(buf, 96);
            if (n < 0) *out = mkatom(atom_eof);
            else *out = str_to_list(buf);
            return 1;
        }
        return 0;
    }
    if (mod >= 0 && atom_is(mod, "lists")) {
        if ((atom_is(atom, "map") ||
             atom_is(atom, "filter") ||
             atom_is(atom, "foreach")) && arity == 2) {
            listop_op = atom_is(atom, "map") ? 1 :
                        atom_is(atom, "filter") ? 2 : 3;
            listop_fun = a0;
            listop_list = a1;
            listop_acc = mknil();
            *special = 1;
            return 1;
        }
        if ((atom_is(atom, "foldl") ||
             atom_is(atom, "foldr")) && arity == 3) {
            listop_op = 4;
            listop_fun = a0;
            listop_acc = a1;
            listop_list = atom_is(atom, "foldr") ?
                list_reverse_into(args[2], mknil()) :
                args[2];
            *special = 1;
            return 1;
        }
        if (atom_is(atom, "reverse") && arity == 1) {
            *out = list_reverse_into(a0, mknil());
            return 1;
        }
        if (atom_is(atom, "reverse") && arity == 2) {
            *out = list_reverse_into(a0, a1);
            return 1;
        }
        if (atom_is(atom, "sum") && arity == 1) {
            int s, v;
            s = 0; v = a0;
            while (vtype[v] == V_CONS) {
                s += need_int(vx[v]);
                v = vy[v];
            }
            *out = mkint(s);
            return 1;
        }
        if (atom_is(atom, "seq") && arity == 2) {
            *out = seq_list(need_int(a0),
                            need_int(a1));
            return 1;
        }
        if (atom_is(atom, "member") && arity == 2) {
            int v, found;
            v = a1; found = 0;
            while (vtype[v] == V_CONS) {
                if (val_eq(vx[v], a0)) found = 1;
                v = vy[v];
            }
            *out = mkatom(found ? atom_true :
                          atom_false);
            return 1;
        }
        if (atom_is(atom, "append") && arity == 1) {
            int v, acc;
            v = a0; acc = mknil();
            rpush(acc); rpush(v);
            while (vtype[v] == V_CONS) {
                int t;
                t = vx[v];
                while (vtype[t] == V_CONS) {
                    acc = mkcons(vx[t], acc);
                    rootstk_update2(acc);
                    t = vy[t];
                }
                v = vy[v];
            }
            rpop(); rpop();
            *out = list_reverse_into(acc, mknil());
            return 1;
        }
        if (atom_is(atom, "append") && arity == 2) {
            *out = list_append_pub(a0, a1);
            return 1;
        }
        if (atom_is(atom, "sort") && arity == 1) {
            *out = sort_list(a0);
            return 1;
        }
        if (atom_is(atom, "nth") && arity == 2) {
            *out = list_nth(a1, need_int(a0) - 1);
            return 1;
        }
        if (atom_is(atom, "last") && arity == 1) {
            int v;
            v = a0;
            if (vtype[v] != V_CONS) {
                seterr("badarg last");
                *out = mknil();
                return 1;
            }
            while (vtype[vy[v]] == V_CONS) v = vy[v];
            *out = vx[v];
            return 1;
        }
        if (atom_is(atom, "flatten") && arity == 1) {
            int v, acc;
            /* one level is enough for samples;
             * recurse through append of heads */
            v = a0; acc = mknil();
            rpush(acc); rpush(v);
            while (vtype[v] == V_CONS) {
                int t;
                t = vx[v];
                if (vtype[t] == V_CONS ||
                    vtype[t] == V_NIL) {
                    while (vtype[t] == V_CONS) {
                        acc = mkcons(vx[t], acc);
                        rootstk_update2(acc);
                        t = vy[t];
                    }
                } else {
                    acc = mkcons(t, acc);
                    rootstk_update2(acc);
                }
                v = vy[v];
            }
            rpop(); rpop();
            *out = list_reverse_into(acc, mknil());
            return 1;
        }
        return 0;
    }
    if (mod >= 0 && atom_is(mod, "string")) {
        if ((atom_is(atom, "uppercase") ||
             atom_is(atom, "lowercase")) &&
            arity == 1) {
            int v, acc, up;
            up = atom_is(atom, "uppercase");
            v = a0; acc = mknil();
            rpush(acc); rpush(v);
            while (vtype[v] == V_CONS) {
                int c;
                c = need_int(vx[v]);
                if (up && c >= 'a' && c <= 'z')
                    c -= 32;
                if (!up && c >= 'A' && c <= 'Z')
                    c += 32;
                acc = mkcons(mkint(c), acc);
                rootstk_update2(acc);
                v = vy[v];
            }
            rpop(); rpop();
            *out = list_reverse_into(acc, mknil());
            return 1;
        }
        if (atom_is(atom, "length") && arity == 1) {
            *out = mkint(list_len(a0));
            return 1;
        }
        return 0;
    }
    if (mod >= 0 && !atom_is(mod, "erlang"))
        return 0;
    return bif_call2(mod, atom, arity, args,
                     out, special);
}
