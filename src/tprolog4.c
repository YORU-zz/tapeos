/* tprolog4.c - Tiny Prolog built-in
 * predicates: compare, arithmetic,
 * types, term construction. */
#include "tprolog.h"

int builtin_dispatch(int t, int rest, int barrier,
                     int *handled)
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
    if (arity == 2 && s_eq(name, "="))
        return det(unify(term_arg(t, 0),
                         term_arg(t, 1)),
                   rest, barrier);
    if (arity == 2 && s_eq(name, "\\=")) {
        int mark;
        mark = trail_top;
        ok = unify(term_arg(t, 0), term_arg(t, 1));
        trail_mark_restore(mark);
        return det(!ok, rest, barrier);
    }
    if (arity == 2 && s_eq(name, "=="))
        return det(term_equal(term_arg(t, 0),
                              term_arg(t, 1)),
                   rest, barrier);
    if (arity == 2 && s_eq(name, "\\=="))
        return det(!term_equal(term_arg(t, 0),
                               term_arg(t, 1)),
                   rest, barrier);
    if (arity == 2 &&
        (s_eq(name, "@<") || s_eq(name, "@>") ||
         s_eq(name, "@=<") || s_eq(name, "@>="))) {
        int c;
        c = term_compare(term_arg(t, 0),
                         term_arg(t, 1));
        ok = s_eq(name, "@<") ? c < 0 :
             s_eq(name, "@>") ? c > 0 :
             s_eq(name, "@=<") ? c <= 0 : c >= 0;
        return det(ok, rest, barrier);
    }
    if (arity == 3 && s_eq(name, "compare")) {
        int c;
        char *s;
        c = term_compare(term_arg(t, 1),
                         term_arg(t, 2));
        s = c < 0 ? "<" : c > 0 ? ">" : "=";
        return det(unify(term_arg(t, 0),
                         mk_atom(atom_intern(s, 1))),
                   rest, barrier);
    }
    if (arity == 2 && s_eq(name, "is")) {
        int v;
        v = eval_arith(term_arg(t, 1));
        ok = arith_ok;
        if (!ok)
            return 0;
        return det(unify(term_arg(t, 0), mk_int(v)),
                   rest, barrier);
    }
    if (arity == 2 &&
        (s_eq(name, "=:=") || s_eq(name, "=\\=") ||
         s_eq(name, "<") || s_eq(name, ">") ||
         s_eq(name, "=<") || s_eq(name, ">="))) {
        int x;
        int y;
        x = eval_arith(term_arg(t, 0));
        ok = arith_ok;
        if (!ok)
            return 0;
        y = eval_arith(term_arg(t, 1));
        ok = arith_ok;
        if (!ok)
            return 0;
        ok = s_eq(name, "=:=") ? x == y :
             s_eq(name, "=\\=") ? x != y :
             s_eq(name, "<") ? x < y :
             s_eq(name, ">") ? x > y :
             s_eq(name, "=<") ? x <= y : x >= y;
        return det(ok, rest, barrier);
    }
    if (arity == 1 && s_eq(name, "var"))
        return det(term_type(arg_d(t, 0)) == T_VAR,
                   rest, barrier);
    if (arity == 1 && s_eq(name, "nonvar"))
        return det(term_type(arg_d(t, 0)) != T_VAR,
                   rest, barrier);
    if (arity == 1 && s_eq(name, "atom"))
        return det(term_type(arg_d(t, 0)) == T_ATOM,
                   rest, barrier);
    if (arity == 1 && s_eq(name, "integer"))
        return det(term_type(arg_d(t, 0)) == T_INT,
                   rest, barrier);
    if (arity == 1 && s_eq(name, "number"))
        return det(term_type(arg_d(t, 0)) == T_INT,
                   rest, barrier);
    if (arity == 1 && s_eq(name, "compound"))
        return det(term_type(arg_d(t, 0)) == T_COMP,
                   rest, barrier);
    if (arity == 1 && s_eq(name, "atomic")) {
        int ty;
        ty = term_type(arg_d(t, 0));
        return det(ty == T_ATOM || ty == T_INT,
                   rest, barrier);
    }
    if (arity == 1 && s_eq(name, "callable")) {
        int ty;
        ty = term_type(arg_d(t, 0));
        return det(ty == T_ATOM || ty == T_COMP,
                   rest, barrier);
    }
    if (arity == 1 && s_eq(name, "ground"))
        return det(is_ground(term_arg(t, 0)),
                   rest, barrier);
    if (arity == 1 && s_eq(name, "is_list"))
        return det(is_list_term(term_arg(t, 0)),
                   rest, barrier);
    if (arity == 1 && s_eq(name, "acyclic_term"))
        return det(1, rest, barrier);
    if (arity == 3 && s_eq(name, "functor")) {
        a = arg_d(t, 0);
        if (term_type(a) != T_VAR) {
            int fa;
            int ar;
            if (term_type(a) == T_ATOM) {
                fa = term_val(a);
                ar = 0;
            } else if (term_type(a) == T_COMP) {
                fa = term_val(a);
                ar = term_arity(a);
            } else if (term_type(a) == T_INT) {
                return det(
                    unify(term_arg(t, 1), a) &&
                    unify(term_arg(t, 2), mk_int(0)),
                    rest, barrier);
            } else
                return det(0, rest, barrier);
            return det(
                unify(term_arg(t, 1), mk_atom(fa)) &&
                unify(term_arg(t, 2), mk_int(ar)),
                rest, barrier);
        }
        b = arg_d(t, 1);
        {
            int ar;
            int v;
            v = eval_arith(term_arg(t, 2));
            ok = arith_ok;
            if (!ok)
                return 0;
            ar = v;
            if (ar < 0 || ar > 15)
                return det(0, rest, barrier);
            if (ar == 0)
                return det(unify(term_arg(t, 0), b),
                           rest, barrier);
            if (term_type(b) != T_ATOM) {
                seterr("functor name must be atom");
                return 0;
            }
            {
                int first;
                int i;
                first = heap_top;
                for (i = 0; i < ar; i++)
                    mk_var();
                return det(
                    unify(term_arg(t, 0),
                          mk_comp(term_val(b), ar,
                                  first)),
                    rest, barrier);
            }
        }
    }
    if (arity == 3 && s_eq(name, "arg")) {
        int n;
        n = eval_arith(term_arg(t, 0));
        ok = arith_ok;
        if (!ok)
            return 0;
        a = arg_d(t, 1);
        if (term_type(a) != T_COMP ||
            n < 1 || n > term_arity(a))
            return det(0, rest, barrier);
        return det(unify(term_arg(t, 2),
                         term_arg(a, n - 1)),
                   rest, barrier);
    }
    if (arity == 2 && s_eq(name, "copy_term"))
        return det(unify(term_arg(t, 1),
                         copy_term_fresh(
                             term_arg(t, 0))),
                   rest, barrier);
    if (arity == 2 && s_eq(name, "term_variables")) {
        int vars[32];
        int n;
        int i;
        int list;
        n = collect_vars(term_arg(t, 0), vars, 0);
        list = empty_list();
        for (i = n - 1; i >= 0; i--)
            list = mk_list2(
                mk_node(T_VAR, vars[i], 0), list);
        return det(unify(term_arg(t, 1), list),
                   rest, barrier);
    }
    if (arity == 2 && s_eq(name, "=..")) {
        a = arg_d(t, 0);
        if (term_type(a) != T_VAR) {
            int list;
            int i;
            if (term_type(a) == T_ATOM ||
                term_type(a) == T_INT) {
                list = mk_list2(a, empty_list());
            } else {
                list = empty_list();
                for (i = term_arity(a) - 1; i >= 0;
                     i--)
                    list = mk_list2(
                        term_arg(a, i), list);
                list = mk_list2(
                    mk_atom(term_val(a)), list);
            }
            return det(unify(term_arg(t, 1), list),
                       rest, barrier);
        }
        b = arg_d(t, 1);
        if (list_len(b) < 1)
            return det(0, rest, barrier);
        {
            int head;
            int elems[16];
            int n;
            int cur;
            head = deref(term_arg(b, 0));
            cur = deref(term_arg(b, 1));
            n = 0;
            while (term_type(cur) == T_COMP &&
                   n < 15) {
                elems[n] = term_arg(cur, 0);
                n++;
                cur = deref(term_arg(cur, 1));
            }
            if (n == 0)
                return det(unify(term_arg(t, 0),
                                 head),
                           rest, barrier);
            if (term_type(head) != T_ATOM)
                return det(0, rest, barrier);
            {
                int first;
                int i;
                first = heap_top;
                for (i = 0; i < n; i++)
                    mk_node(T_INT, 0, 0);
                for (i = 0; i < n; i++) {
                    hx[first + i] = hx[elems[i]];
                    hy[first + i] = hy[elems[i]];
                }
                return det(
                    unify(term_arg(t, 0),
                          mk_comp(term_val(head), n,
                                  first)),
                    rest, barrier);
            }
        }
    }
    return builtin_dispatch_mid(t, rest,
                                barrier,
                                handled);
}
