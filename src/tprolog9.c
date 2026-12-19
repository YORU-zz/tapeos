/* tprolog9.c - Tiny Prolog built-in
 * predicates, second half: database,
 * generation, atoms, misc. */
#include "tprolog.h"

int builtin_dispatch2(int t, int rest,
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
    if (arity == 1 &&
        (s_eq(name, "retract") ||
         s_eq(name, "clause"))) {
        /* clause/2 handled below; retract/1 */
        int i;
        int r;
        r = 1;
        for (i = 0; i < nclause; i++) {
            int mark_t;
            int mark_h;
            int mark_v;
            int whole;
            int pat;
            if (cdel[i])
                continue;
            mark_t = trail_top;
            mark_h = heap_top;
            mark_v = var_top;
            if (cbody[i] >= 0) {
                whole = copy_clause_pair(chead[i],
                                         cbody[i]);
                pat = whole;
            } else
                pat = copy_term_search(chead[i]);
            if (unify(term_arg(t, 0), pat) ||
                (cbody[i] >= 0 &&
                 unify(term_arg(t, 0),
                       term_arg(pat, 0)))) {
                if (s_eq(name, "retract"))
                    cdel[i] = 1;
                r = solve_rest(rest, barrier);
                trail_mark_restore(mark_t);
                heap_top = mark_h;
                var_top = mark_v;
                if (r == 0 || errflag || haltflag)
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
    if (arity == 2 && s_eq(name, "clause")) {
        int i;
        int r;
        r = 1;
        for (i = 0; i < nclause; i++) {
            int mark_t;
            int mark_h;
            int mark_v;
            int whole;
            int head;
            int body;
            if (cdel[i])
                continue;
            mark_t = trail_top;
            mark_h = heap_top;
            mark_v = var_top;
            if (cbody[i] >= 0) {
                whole = copy_clause_pair(chead[i],
                                         cbody[i]);
                head = term_arg(whole, 0);
                body = term_arg(whole, 1);
            } else {
                head = copy_term_search(chead[i]);
                body = mk_atom(
                    atom_intern("true", 4));
            }
            if (unify(term_arg(t, 0), head) &&
                unify(term_arg(t, 1), body)) {
                r = solve_rest(rest, barrier);
                trail_mark_restore(mark_t);
                heap_top = mark_h;
                var_top = mark_v;
                if (r == 0 || errflag || haltflag)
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
    if (arity == 1 && s_eq(name, "retractall")) {
        int i;
        a = arg_d(t, 0);
        for (i = 0; i < nclause; i++) {
            int h;
            if (cdel[i])
                continue;
            h = chead[i];
            if (term_type(a) == T_ATOM &&
                term_type(h) == T_ATOM &&
                term_val(h) == term_val(a))
                cdel[i] = 1;
            else if (term_type(a) == T_COMP &&
                     term_type(h) == T_COMP &&
                     term_val(h) == term_val(a) &&
                     term_arity(h) == term_arity(a)) {
                int mark;
                int copy;
                mark = trail_top;
                copy = copy_term_search(h);
                if (unify(a, copy))
                    cdel[i] = 1;
                trail_mark_restore(mark);
            }
        }
        return det(1, rest, barrier);
    }
    if (arity == 1 &&
        (s_eq(name, "abolish") ||
         s_eq(name, "dynamic"))) {
        a = arg_d(t, 0);
        if (term_type(a) == T_COMP &&
            s_eq(atom_name(term_val(a)), "/") &&
            term_arity(a) == 2) {
            int fa;
            int ar;
            fa = deref(term_arg(a, 0));
            ar = eval_arith(term_arg(a, 1));
            ok = arith_ok;
            if (!ok || term_type(fa) != T_ATOM)
                return det(0, rest, barrier);
            if (s_eq(name, "dynamic")) {
                if (ndyn < 32) {
                    dynatom[ndyn] = term_val(fa);
                    dynarity[ndyn] = ar;
                    ndyn++;
                }
            } else {
                int i;
                for (i = 0; i < nclause; i++) {
                    int h;
                    h = chead[i];
                    if (term_type(h) == T_ATOM &&
                        term_val(h) == term_val(fa) &&
                        ar == 0)
                        cdel[i] = 1;
                    if (term_type(h) == T_COMP &&
                        term_val(h) == term_val(fa) &&
                        term_arity(h) == ar)
                        cdel[i] = 1;
                }
            }
            return det(1, rest, barrier);
        }
        return det(0, rest, barrier);
    }
    if (arity == 0 && s_eq(name, "listing")) {
        int i;
        for (i = 0; i < nclause; i++)
            if (!cdel[i])
                print_clause(i);
        return det(1, rest, barrier);
    }
    if (arity == 1 && s_eq(name, "listing")) {
        int i;
        a = arg_d(t, 0);
        for (i = 0; i < nclause; i++) {
            int h;
            if (cdel[i])
                continue;
            h = chead[i];
            if (term_type(a) == T_ATOM &&
                ((term_type(h) == T_ATOM &&
                  term_val(h) == term_val(a)) ||
                 (term_type(h) == T_COMP &&
                  term_val(h) == term_val(a))))
                print_clause(i);
            else if (term_type(a) == T_COMP &&
                     s_eq(atom_name(term_val(a)),
                          "/")) {
                int fa;
                int ar;
                fa = deref(term_arg(a, 0));
                ar = eval_arith(term_arg(a, 1));
                ok = arith_ok;
                if (term_type(fa) == T_ATOM &&
                    ((term_type(h) == T_ATOM &&
                      term_val(h) == term_val(fa) &&
                      ar == 0) ||
                     (term_type(h) == T_COMP &&
                      term_val(h) == term_val(fa) &&
                      term_arity(h) == ar)))
                    print_clause(i);
            }
        }
        return det(1, rest, barrier);
    }
    if (arity == 1 &&
        s_eq(name, "current_predicate")) {
        int i;
        int j;
        int r;
        r = 1;
        for (i = 0; i < nclause; i++) {
            int h;
            int fa;
            int ar;
            int dup;
            int mark_t;
            int mark_h;
            int mark_v;
            int spec;
            int first;
            if (cdel[i])
                continue;
            h = chead[i];
            fa = term_val(h);
            ar = term_type(h) == T_ATOM ? 0 :
                term_arity(h);
            dup = 0;
            for (j = 0; j < i; j++) {
                int hj;
                if (cdel[j])
                    continue;
                hj = chead[j];
                if (term_val(hj) == fa &&
                    (term_type(hj) == T_ATOM ? 0 :
                     term_arity(hj)) == ar)
                    dup = 1;
            }
            if (dup)
                continue;
            mark_t = trail_top;
            mark_h = heap_top;
            mark_v = var_top;
            first = heap_top;
            mk_node(T_INT, 0, 0);
            mk_node(T_INT, 0, 0);
            {
                int x;
                int y;
                x = mk_atom(fa);
                y = mk_int(ar);
                hx[first] = hx[x];
                hy[first] = hy[x];
                hx[first + 1] = hx[y];
                hy[first + 1] = hy[y];
            }
            spec = mk_comp(atom_intern("/", 1), 2,
                           first);
            if (unify(term_arg(t, 0), spec)) {
                r = solve_rest(rest, barrier);
                trail_mark_restore(mark_t);
                heap_top = mark_h;
                var_top = mark_v;
                if (r == 0 || errflag || haltflag)
                    return r;
            } else {
                trail_mark_restore(mark_t);
                heap_top = mark_h;
                var_top = mark_v;
            }
        }
        return 1;
    }
    if (arity == 0 && s_eq(name, "halt")) {
        haltflag = 1;
        haltcode = 0;
        return 0;
    }
    if (arity == 1 && s_eq(name, "halt")) {
        haltcode = eval_arith(term_arg(t, 0));
        ok = arith_ok;
        haltflag = 1;
        return 0;
    }
    return builtin_dispatch3(t, rest, barrier,
                             handled);
}
