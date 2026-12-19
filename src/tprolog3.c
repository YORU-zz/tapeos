/* tprolog3.c - Tiny Prolog solver:
 * SLD resolution dispatch. */
#include "tprolog.h"

int solve(int t, int rest, int barrier)
{
    int atom;
    int arity;
    char *name;
    int r;
    if (errflag || haltflag)
        return 0;
    if (depth > 300) {
        seterr("recursion too deep");
        return 0;
    }
    depth++;
    t = deref(t);
    if (term_type(t) == T_CONT) {
        r = solve_cont(t, barrier);
        depth--;
        return r;
    }
    if (term_type(t) == T_VAR) {
        seterr("unbound variable as goal");
        depth--;
        return 0;
    }
    if (term_type(t) == T_INT) {
        seterr("integer as goal");
        depth--;
        return 0;
    }
    atom = term_val(t);
    arity = term_arity(t);
    name = atom_name(atom);
    if (arity == 2 && s_eq(name, ",")) {
        r = solve(term_arg(t, 0),
                  mk_conj(term_arg(t, 1), rest),
                  barrier);
        depth--;
        return r;
    }
    if (arity == 2 && s_eq(name, ";")) {
        int left;
        left = deref(term_arg(t, 0));
        if (term_type(left) == T_COMP &&
            term_arity(left) == 2 &&
            (s_eq(atom_name(term_val(left)),
                  "->") ||
             s_eq(atom_name(term_val(left)),
                  "*->"))) {
            int args[4];
            int cont;
            int token;
            int before;
            token = ++stop_token;
            args[0] = rest;
            args[1] = term_arg(left, 1);
            args[2] = term_arg(t, 1);
            args[3] = mk_int(token);
            cont = mk_cont(C_IF, args, 4);
            before = solcount;
            r = solve(term_arg(left, 0), cont,
                      ++frame_counter);
            if (stop_active == token) {
                stop_active = 0;
                depth--;
                return 1;
            }
            if (errflag || haltflag || r == 0) {
                depth--;
                return r;
            }
            /* cond failed: else branch */
            if (solcount == before) {
                r = solve(term_arg(t, 1), rest,
                          barrier);
            }
            depth--;
            return r;
        }
        {
            int cp;
            cp = ++frame_counter;
            r = solve(term_arg(t, 0), rest, barrier);
            if (r == 0 || errflag || haltflag) {
                depth--;
                return r;
            }
            if (cut_pruned(cp)) {
                depth--;
                return 1;
            }
            r = solve(term_arg(t, 1), rest,
                      barrier);
            depth--;
            return r;
        }
    }
    if (arity == 2 &&
        (s_eq(name, "->") || s_eq(name, "*->"))) {
        int args[4];
        int cont;
        int token;
        token = ++stop_token;
        args[0] = rest;
        args[1] = term_arg(t, 1);
        args[2] = -1;
        args[3] = mk_int(token);
        cont = mk_cont(C_IF, args, 4);
        r = solve(term_arg(t, 0), cont,
                  ++frame_counter);
        if (stop_active == token)
            stop_active = 0;
        depth--;
        return errflag || haltflag ? 0 : 1;
    }
    if (arity == 1 &&
        (s_eq(name, "\\+") || s_eq(name, "not"))) {
        int args[2];
        int cont;
        int token;
        int mark_t;
        int mark_h;
        int mark_v;
        int saved_neg;
        token = ++stop_token;
        mark_t = trail_top;
        mark_h = heap_top;
        mark_v = var_top;
        args[0] = rest;
        args[1] = mk_int(token);
        cont = mk_cont(C_NEG, args, 2);
        saved_neg = neg_found;
        neg_found = 0;
        solve(term_arg(t, 0), cont,
              ++frame_counter);
        if (stop_active == token)
            stop_active = 0;
        r = neg_found;
        neg_found = saved_neg;
        trail_mark_restore(mark_t);
        heap_top = mark_h;
        var_top = mark_v;
        if (errflag || haltflag) {
            depth--;
            return 0;
        }
        if (!r)
            r = solve_rest(rest, barrier);
        else
            r = 1;
        depth--;
        return r;
    }
    if (arity == 1 && s_eq(name, "once")) {
        int args[2];
        int cont;
        int token;
        token = ++stop_token;
        args[0] = rest;
        args[1] = mk_int(token);
        cont = mk_cont(C_ONCE, args, 2);
        r = solve(term_arg(t, 0), cont,
                  ++frame_counter);
        if (stop_active == token) {
            stop_active = 0;
            depth--;
            return 1;
        }
        depth--;
        return r;
    }
    if (arity == 1 && s_eq(name, "call")) {
        r = solve(term_arg(t, 0), rest, barrier);
        depth--;
        return r;
    }
    if (arity >= 2 && arity <= 5 &&
        s_eq(name, "call")) {
        int g;
        int i;
        g = build_goal1(term_arg(t, 0),
                        term_arg(t, 1));
        for (i = 2; i < arity; i++)
            g = build_goal1(g, term_arg(t, i));
        r = solve(g, rest, barrier);
        depth--;
        return r;
    }
    if (arity == 0 && s_eq(name, "!")) {
        cut_add(barrier);
        r = solve_rest(rest, barrier);
        depth--;
        return r;
    }
    if (arity == 0 &&
        (s_eq(name, "true") || s_eq(name, "otherwise"))) {
        r = solve_rest(rest, barrier);
        depth--;
        return r;
    }
    if (arity == 0 &&
        (s_eq(name, "fail") || s_eq(name, "false"))) {
        depth--;
        return 1;
    }
    if (arity == 0 && s_eq(name, "repeat")) {
        int cp;
        cp = ++frame_counter;
        for (;;) {
            r = solve_rest(rest, barrier);
            if (r == 0 || errflag || haltflag)
                break;
            if (cut_pruned(cp))
                break;
        }
        depth--;
        return r;
    }
    if (arity == 3 &&
        (s_eq(name, "findall") ||
         s_eq(name, "bagof") ||
         s_eq(name, "setof"))) {
        int args[2];
        int cont;
        int mark_t;
        int mark_h;
        int mark_v;
        int saved_coll;
        int saved_ncoll;
        int list;
        int i;
        mark_t = trail_top;
        mark_h = heap_top;
        mark_v = var_top;
        saved_coll = coll_len;
        saved_ncoll = ncoll;
        coll_len = 0;
        ncoll = 0;
        args[0] = rest;
        args[1] = term_arg(t, 0);
        cont = mk_cont(C_FINDALL, args, 2);
        solve(term_arg(t, 1), cont,
              ++frame_counter);
        trail_mark_restore(mark_t);
        heap_top = mark_h;
        var_top = mark_v;
        if (errflag || haltflag) {
            coll_len = saved_coll;
            ncoll = saved_ncoll;
            depth--;
            return 0;
        }
        if (!s_eq(name, "findall") && ncoll == 0) {
            coll_len = saved_coll;
            ncoll = saved_ncoll;
            depth--;
            return 1;
        }
        /* rebuild list from collected texts */
        list = mk_atom(atom_intern("[]", 2));
        for (i = ncoll - 1; i >= 0; i--) {
            int elem;
            int cargs[2];
            int first;
            elem = parse_text_term(
                collbuf + coll_off[i]);
            cargs[0] = elem;
            cargs[1] = list;
            first = heap_top;
            mk_node(T_INT, 0, 0);
            mk_node(T_INT, 0, 0);
            hx[first] = hx[cargs[0]];
            hy[first] = hy[cargs[0]];
            hx[first + 1] = hx[cargs[1]];
            hy[first + 1] = hy[cargs[1]];
            list = mk_comp(atom_intern(".", 1),
                           2, first);
        }
        if (s_eq(name, "setof"))
            list = sort_list_term(list, 1);
        coll_len = saved_coll;
        ncoll = saved_ncoll;
        if (unify(term_arg(t, 2), list))
            r = solve_rest(rest, barrier);
        else
            r = 1;
        depth--;
        return r;
    }
    if (arity == 2 && s_eq(name, "forall")) {
        int args[3];
        int cont;
        int token;
        int saved_fail;
        token = ++stop_token;
        args[0] = rest;
        args[1] = term_arg(t, 1);
        args[2] = mk_int(token);
        cont = mk_cont(C_FORALL, args, 3);
        saved_fail = forall_failed;
        forall_failed = 0;
        solve(term_arg(t, 0), cont,
              ++frame_counter);
        if (stop_active == token)
            stop_active = 0;
        r = forall_failed;
        forall_failed = saved_fail;
        if (errflag || haltflag) {
            depth--;
            return 0;
        }
        if (!r)
            r = solve_rest(rest, barrier);
        else
            r = 1;
        depth--;
        return r;
    }
    if ((arity == 2 || arity == 3) &&
        s_eq(name, "maplist")) {
        int l1;
        int l2;
        l1 = deref(term_arg(t, 1));
        if (term_type(l1) == T_ATOM &&
            s_eq(atom_name(term_val(l1)), "[]")) {
            if (arity == 3) {
                if (!unify(term_arg(t, 2),
                           mk_atom(atom_intern(
                               "[]", 2)))) {
                    depth--;
                    return 1;
                }
            }
            r = solve_rest(rest, barrier);
            depth--;
            return r;
        }
        if (term_type(l1) == T_COMP &&
            term_arity(l1) == 2 &&
            s_eq(atom_name(term_val(l1)), ".")) {
            int g;
            int tail_goal;
            int margs[3];
            if (arity == 2) {
                g = build_goal1(term_arg(t, 0),
                                term_arg(l1, 0));
                margs[0] = term_arg(t, 0);
                margs[1] = term_arg(l1, 1);
                margs[2] = rest;
                tail_goal = mk_comp(
                    atom_intern("maplist", 7),
                    2, heap_top);
                /* rebuild properly below */
                {
                    int first;
                    first = heap_top;
                    mk_node(T_INT, 0, 0);
                    mk_node(T_INT, 0, 0);
                    hx[first] =
                        hx[term_arg(t, 0)];
                    hy[first] =
                        hy[term_arg(t, 0)];
                    hx[first + 1] =
                        hx[term_arg(l1, 1)];
                    hy[first + 1] =
                        hy[term_arg(l1, 1)];
                    tail_goal = mk_comp(
                        atom_intern("maplist", 7),
                        2, first);
                }
            } else {
                int head2;
                int tail2;
                head2 = mk_var();
                tail2 = mk_var();
                {
                    int cargs[2];
                    int first;
                    cargs[0] = head2;
                    cargs[1] = tail2;
                    first = heap_top;
                    mk_node(T_INT, 0, 0);
                    mk_node(T_INT, 0, 0);
                    hx[first] = hx[head2];
                    hy[first] = hy[head2];
                    hx[first + 1] = hx[tail2];
                    hy[first + 1] = hy[tail2];
                    l2 = mk_comp(
                        atom_intern(".", 1),
                        2, first);
                }
                if (!unify(term_arg(t, 2), l2)) {
                    depth--;
                    return 1;
                }
                g = build_goal2(term_arg(t, 0),
                                term_arg(l1, 0),
                                head2);
                {
                    int first;
                    first = heap_top;
                    mk_node(T_INT, 0, 0);
                    mk_node(T_INT, 0, 0);
                    mk_node(T_INT, 0, 0);
                    hx[first] =
                        hx[term_arg(t, 0)];
                    hy[first] =
                        hy[term_arg(t, 0)];
                    hx[first + 1] =
                        hx[term_arg(l1, 1)];
                    hy[first + 1] =
                        hy[term_arg(l1, 1)];
                    hx[first + 2] = hx[tail2];
                    hy[first + 2] = hy[tail2];
                    tail_goal = mk_comp(
                        atom_intern("maplist", 7),
                        3, first);
                }
            }
            r = solve(g, mk_conj(tail_goal, rest),
                      barrier);
            depth--;
            return r;
        }
        if (term_type(l1) == T_VAR && arity == 3) {
            seterr("maplist needs a list");
            depth--;
            return 0;
        }
        depth--;
        return 1;
    }
    {
        int handled;
        handled = 0;
        r = builtin_dispatch(t, rest, barrier,
                             &handled);
        if (handled) {
            depth--;
            return r;
        }
    }
    r = solve_user(t, rest, barrier, atom, arity);
    depth--;
    return r;
}
