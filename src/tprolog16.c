/* tprolog16.c - Tiny Prolog built-in
 * predicates: atoms and misc. */
#include "tprolog.h"

int builtin_dispatch4(int t, int rest,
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
    if (arity == 2 && s_eq(name, "atom_length")) {
        a = arg_d(t, 0);
        if (term_type(a) != T_ATOM)
            return det(0, rest, barrier);
        return det(unify(
            term_arg(t, 1),
            mk_int(s_len(atom_name(term_val(a))))),
            rest, barrier);
    }
    if (arity == 2 &&
        (s_eq(name, "atom_chars") ||
         s_eq(name, "atom_codes"))) {
        int codes;
        codes = s_eq(name, "atom_codes");
        a = arg_d(t, 0);
        if (term_type(a) == T_ATOM)
            return det(unify(
                term_arg(t, 1),
                list_from_atoms(
                    atom_name(term_val(a)), codes)),
                rest, barrier);
        {
            char buf[64];
            if (codes_to_buf(term_arg(t, 1), buf,
                             64, !codes) < 0)
                return det(0, rest, barrier);
            return det(unify(
                term_arg(t, 0),
                mk_atom(atom_intern(buf,
                                    s_len(buf)))),
                rest, barrier);
        }
    }
    if (arity == 2 &&
        (s_eq(name, "number_chars") ||
         s_eq(name, "number_codes"))) {
        int codes;
        codes = s_eq(name, "number_codes");
        a = arg_d(t, 0);
        if (term_type(a) == T_INT) {
            char buf[16];
            int saved_mode;
            int saved_len;
            /* format via collbuf sink */
            saved_mode = out_mode;
            saved_len = coll_len;
            out_mode = 1;
            coll_len = 0;
            out_i(hy[a]);
            s_cpy(buf, collbuf);
            out_mode = saved_mode;
            coll_len = saved_len;
            return det(unify(
                term_arg(t, 1),
                list_from_atoms(buf, codes)),
                rest, barrier);
        }
        {
            char buf[32];
            int i;
            int v;
            int neg;
            if (codes_to_buf(term_arg(t, 1), buf,
                             32, !codes) < 0)
                return det(0, rest, barrier);
            i = 0;
            neg = 0;
            v = 0;
            if (buf[i] == '-') {
                neg = 1;
                i++;
            }
            if (!buf[i])
                return det(0, rest, barrier);
            while (buf[i]) {
                if (buf[i] < '0' || buf[i] > '9')
                    return det(0, rest, barrier);
                v = v * 10 + buf[i] - '0';
                i++;
            }
            return det(unify(term_arg(t, 0),
                             mk_int(neg ? -v : v)),
                       rest, barrier);
        }
    }
    if (arity == 2 && s_eq(name, "char_code")) {
        a = arg_d(t, 0);
        b = arg_d(t, 1);
        if (term_type(a) == T_ATOM &&
            s_len(atom_name(term_val(a))) == 1)
            return det(unify(
                term_arg(t, 1),
                mk_int(atom_name(term_val(a))[0]
                       & 255)),
                rest, barrier);
        if (term_type(b) == T_INT) {
            char buf[2];
            buf[0] = hy[b] & 255;
            buf[1] = 0;
            return det(unify(
                term_arg(t, 0),
                mk_atom(atom_intern(buf, 1))),
                rest, barrier);
        }
        return det(0, rest, barrier);
    }
    if (arity == 3 && s_eq(name, "atom_concat")) {
        char x[64];
        char y[64];
        char z[96];
        a = arg_d(t, 0);
        b = arg_d(t, 1);
        {
            int c;
            c = arg_d(t, 2);
            if (term_type(a) == T_ATOM &&
                term_type(b) == T_ATOM) {
                s_cpy(z, atom_name(term_val(a)));
                {
                    int n;
                    n = s_len(z);
                    s_cpy(z + n,
                          atom_name(term_val(b)));
                }
                return det(unify(
                    term_arg(t, 2),
                    mk_atom(atom_intern(
                        z, s_len(z)))),
                    rest, barrier);
            }
            if (term_type(c) == T_ATOM) {
                int n;
                int i;
                int r;
                s_cpy(z, atom_name(term_val(c)));
                n = s_len(z);
                r = 1;
                for (i = 0; i <= n; i++) {
                    int mark_t;
                    int mark_h;
                    mark_t = trail_top;
                    mark_h = heap_top;
                    s_cpy(x, z);
                    x[i] = 0;
                    s_cpy(y, z + i);
                    if (unify(term_arg(t, 0),
                              mk_atom(atom_intern(
                                  x, s_len(x)))) &&
                        unify(term_arg(t, 1),
                              mk_atom(atom_intern(
                                  y, s_len(y))))) {
                        r = solve_rest(rest,
                                       barrier);
                        trail_mark_restore(mark_t);
                        heap_top = mark_h;
                        if (r == 0 || errflag ||
                            haltflag)
                            return r;
                        if (cut_pruned(cp))
                            return 1;
                    } else {
                        trail_mark_restore(mark_t);
                        heap_top = mark_h;
                    }
                }
                return 1;
            }
        }
        return det(0, rest, barrier);
    }
    if (arity == 5 && s_eq(name, "sub_atom")) {
        char z[96];
        int n;
        int before;
        int len;
        int r;
        a = arg_d(t, 0);
        if (term_type(a) != T_ATOM)
            return det(0, rest, barrier);
        s_cpy(z, atom_name(term_val(a)));
        n = s_len(z);
        r = 1;
        for (before = 0; before <= n; before++) {
            for (len = 0; len + before <= n;
                 len++) {
                int mark_t;
                int mark_h;
                char sub[96];
                int i;
                mark_t = trail_top;
                mark_h = heap_top;
                for (i = 0; i < len; i++)
                    sub[i] = z[before + i];
                sub[len] = 0;
                if (unify(term_arg(t, 1),
                          mk_int(before)) &&
                    unify(term_arg(t, 2),
                          mk_int(len)) &&
                    unify(term_arg(t, 3),
                          mk_int(n - before - len)) &&
                    unify(term_arg(t, 4),
                          mk_atom(atom_intern(
                              sub, len)))) {
                    r = solve_rest(rest, barrier);
                    trail_mark_restore(mark_t);
                    heap_top = mark_h;
                    if (r == 0 || errflag ||
                        haltflag)
                        return r;
                    if (cut_pruned(cp))
                        return 1;
                } else {
                    trail_mark_restore(mark_t);
                    heap_top = mark_h;
                }
            }
        }
        return 1;
    }
    if (arity == 2 &&
        (s_eq(name, "upcase_atom") ||
         s_eq(name, "downcase_atom"))) {
        char buf[64];
        int i;
        a = arg_d(t, 0);
        if (term_type(a) != T_ATOM)
            return det(0, rest, barrier);
        s_cpy(buf, atom_name(term_val(a)));
        for (i = 0; buf[i]; i++) {
            if (s_eq(name, "upcase_atom") &&
                buf[i] >= 'a' && buf[i] <= 'z')
                buf[i] -= 32;
            if (s_eq(name, "downcase_atom") &&
                buf[i] >= 'A' && buf[i] <= 'Z')
                buf[i] += 32;
        }
        return det(unify(
            term_arg(t, 1),
            mk_atom(atom_intern(buf, s_len(buf)))),
            rest, barrier);
    }
    if (arity == 1 && s_eq(name, "random")) {
        if (rand_state == 0)
            rand_state = 12345;
        rand_state = (rand_state * 25173 + 13849) & 32767;
        return det(unify(term_arg(t, 0),
                         mk_int(rand_state)),
                   rest, barrier);
    }
    if (arity == 3 &&
        s_eq(name, "random_between")) {
        int lo;
        int hi;
        lo = eval_arith(term_arg(t, 0));
        ok = arith_ok;
        if (!ok)
            return 0;
        hi = eval_arith(term_arg(t, 1));
        ok = arith_ok;
        if (!ok || hi <= lo)
            return det(0, rest, barrier);
        if (rand_state == 0)
            rand_state = 12345;
        rand_state = (rand_state * 25173 + 13849) & 32767;
        return det(unify(
            term_arg(t, 2),
            mk_int(lo + rand_state % (hi - lo))),
            rest, barrier);
    }
    if (arity == 1 && s_eq(name, "argv")) {
        int list;
        int i;
        list = empty_list();
        for (i = progargc - 1; i >= 0; i--)
            list = mk_list2(
                mk_atom(atom_intern(
                    progargv[i],
                    s_len(progargv[i]))),
                list);
        return det(unify(term_arg(t, 0), list),
                   rest, barrier);
    }
    if (arity == 1 && s_eq(name, "consult")) {
        int r;
        a = arg_d(t, 0);
        if (term_type(a) != T_ATOM)
            return det(0, rest, barrier);
        if (consult_depth > 0) {
            seterr("nested consult");
            return 0;
        }
        if (load_script(atom_name(term_val(a)),
                        conbuf, CONSZ) < 0) {
            seterr("consult: load error");
            return 0;
        }
        consult_depth++;
        r = run_text(conbuf, 0);
        consult_depth--;
        if (r < 0)
            return 0;
        return det(1, rest, barrier);
    }
    if ((arity == 3 && s_eq(name, "op")) ||
        (arity == 2 &&
         s_eq(name, "set_prolog_flag")) ||
        (arity == 1 &&
         (s_eq(name, "use_module") ||
          s_eq(name, "module"))))
        return det(1, rest, barrier);
    *handled = 0;
    return 1;
}
