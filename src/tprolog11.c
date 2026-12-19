/* tprolog11.c - Tiny Prolog built-in
 * predicates: generation, atoms, misc. */
#include "tprolog.h"

int builtin_dispatch3(int t, int rest,
                      int barrier, int *handled)
{
    int atom;
    int arity;
    char *name;
    int a;
    int b;
    int ok;
    int cp;
    cp = ++frame_counter;
    atom = term_val(t);
    arity = term_arity(t);
    name = atom_name(atom);
    *handled = 1;
    if (arity == 3 && s_eq(name, "between")) {
        int lo;
        int hi;
        int v;
        int r;
        lo = eval_arith(term_arg(t, 0));
        ok = arith_ok;
        if (!ok)
            return 0;
        hi = eval_arith(term_arg(t, 1));
        ok = arith_ok;
        if (!ok)
            return 0;
        r = 1;
        for (v = lo; v <= hi; v++) {
            int mark_t;
            int mark_h;
            mark_t = trail_top;
            mark_h = heap_top;
            if (unify(term_arg(t, 2), mk_int(v))) {
                r = solve_rest(rest, barrier);
                trail_mark_restore(mark_t);
                heap_top = mark_h;
                if (r == 0 || errflag || haltflag)
                    return r;
                if (cut_pruned(cp))
                    return 1;
            } else {
                trail_mark_restore(mark_t);
                heap_top = mark_h;
            }
            if (v == 32767)
                break;
        }
        return 1;
    }
    if (arity == 2 && s_eq(name, "succ")) {
        a = arg_d(t, 0);
        b = arg_d(t, 1);
        if (term_type(a) == T_INT)
            return det(unify(term_arg(t, 1),
                             mk_int(hy[a] + 1)),
                       rest, barrier);
        if (term_type(b) == T_INT && hy[b] > 0)
            return det(unify(term_arg(t, 0),
                             mk_int(hy[b] - 1)),
                       rest, barrier);
        return det(0, rest, barrier);
    }
    if (arity == 3 && s_eq(name, "plus")) {
        int x;
        int y;
        int z;
        a = arg_d(t, 0);
        b = arg_d(t, 1);
        {
            int c;
            c = arg_d(t, 2);
            if (term_type(a) == T_INT &&
                term_type(b) == T_INT)
                return det(unify(
                    term_arg(t, 2),
                    mk_int(hy[a] + hy[b])),
                    rest, barrier);
            if (term_type(a) == T_INT &&
                term_type(c) == T_INT)
                return det(unify(
                    term_arg(t, 1),
                    mk_int(hy[c] - hy[a])),
                    rest, barrier);
            if (term_type(b) == T_INT &&
                term_type(c) == T_INT)
                return det(unify(
                    term_arg(t, 0),
                    mk_int(hy[c] - hy[b])),
                    rest, barrier);
        }
        x = y = z = 0;
        return det(0, rest, barrier);
    }
    if (arity == 2 && s_eq(name, "length")) {
        int n;
        a = arg_d(t, 0);
        n = list_len(a);
        if (n >= 0)
            return det(unify(term_arg(t, 1),
                             mk_int(n)),
                       rest, barrier);
        b = arg_d(t, 1);
        if (term_type(b) == T_INT) {
            int list;
            int i;
            if (hy[b] < 0)
                return det(0, rest, barrier);
            list = empty_list();
            for (i = 0; i < hy[b]; i++)
                list = mk_list2(mk_var(), list);
            return det(unify(term_arg(t, 0), list),
                       rest, barrier);
        }
        if (term_type(a) == T_VAR &&
            term_type(b) == T_VAR) {
            int len;
            int r;
            r = 1;
            for (len = 0; len <= 64; len++) {
                int mark_t;
                int mark_h;
                int mark_v;
                int list;
                int i;
                mark_t = trail_top;
                mark_h = heap_top;
                mark_v = var_top;
                list = empty_list();
                for (i = 0; i < len; i++)
                    list = mk_list2(mk_var(), list);
                if (unify(term_arg(t, 0), list) &&
                    unify(term_arg(t, 1),
                          mk_int(len))) {
                    r = solve_rest(rest, barrier);
                    trail_mark_restore(mark_t);
                    heap_top = mark_h;
                    var_top = mark_v;
                    if (r == 0 || errflag ||
                        haltflag)
                        return r;
                    if (cut_pruned(cp))
                        return 1;
                } else {
                    trail_mark_restore(mark_t);
                    heap_top = mark_h;
                    var_top = mark_v;
                }
            }
            return 1;
        }
        return det(0, rest, barrier);
    }
    if (arity == 2 &&
        (s_eq(name, "sort") || s_eq(name, "msort"))) {
        a = arg_d(t, 0);
        if (list_len(a) < 0)
            return det(0, rest, barrier);
        return det(unify(term_arg(t, 1),
                         sort_list_term(
                             a, s_eq(name, "sort"))),
                   rest, barrier);
    }
    return builtin_dispatch4(t, rest, barrier,
                             handled);
}
