/* tprolog10.c - Tiny Prolog built-in
 * predicates: I/O and database assert. */
#include "tprolog.h"

int builtin_dispatch_mid(int t, int rest,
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
    if ((arity == 1 || arity == 0) &&
        (s_eq(name, "write") ||
         s_eq(name, "writeq") ||
         s_eq(name, "writeln") ||
         s_eq(name, "print") ||
         s_eq(name, "display") ||
         s_eq(name, "write_canonical"))) {
        if (arity == 1) {
            if (s_eq(name, "writeq") ||
                s_eq(name, "write_canonical"))
                print_term_q(term_arg(t, 0));
            else
                print_term(term_arg(t, 0));
        }
        if (s_eq(name, "writeln") || arity == 0)
            out_s("\r\n");
        return det(1, rest, barrier);
    }
    if (arity == 0 && s_eq(name, "nl")) {
        out_s("\r\n");
        return det(1, rest, barrier);
    }
    if (arity == 0 && s_eq(name, "flush_output"))
        return det(1, rest, barrier);
    if (arity == 1 && s_eq(name, "put_char")) {
        a = arg_d(t, 0);
        if (term_type(a) == T_INT)
            out_c(hy[a]);
        else if (term_type(a) == T_ATOM)
            out_s(atom_name(term_val(a)));
        return det(1, rest, barrier);
    }
    if (arity == 1 && s_eq(name, "put_code")) {
        int v;
        v = eval_arith(term_arg(t, 0));
        ok = arith_ok;
        if (!ok)
            return 0;
        out_c(v);
        return det(1, rest, barrier);
    }
    if (arity == 1 &&
        (s_eq(name, "get_char") ||
         s_eq(name, "get_code"))) {
        int c;
        c = next_char();
        if (c < 0) {
            if (s_eq(name, "get_code"))
                return det(unify(term_arg(t, 0),
                                 mk_int(-1)),
                           rest, barrier);
            return det(unify(
                term_arg(t, 0),
                mk_atom(atom_intern(
                    "end_of_file", 11))),
                rest, barrier);
        }
        if (s_eq(name, "get_code"))
            return det(unify(term_arg(t, 0),
                             mk_int(c)),
                       rest, barrier);
        {
            char buf[2];
            buf[0] = c;
            buf[1] = 0;
            return det(unify(
                term_arg(t, 0),
                mk_atom(atom_intern(buf, 1))),
                rest, barrier);
        }
    }
    if (arity == 1 && s_eq(name, "read")) {
        int n;
        int term;
        n = __cc_getlin(conbuf, CONSZ - 1);
        if (n < 0)
            return det(unify(
                term_arg(t, 0),
                mk_atom(atom_intern(
                    "end_of_file", 11))),
                rest, barrier);
        term = parse_text_term(conbuf);
        if (errflag)
            return 0;
        return det(unify(term_arg(t, 0), term),
                   rest, barrier);
    }
    if (arity == 1 &&
        (s_eq(name, "asserta") ||
         s_eq(name, "assertz") ||
         s_eq(name, "assert"))) {
        a = deref(term_arg(t, 0));
        if (nclause >= MAXCLAUSE) {
            seterr("too many clauses");
            return 0;
        }
        if (term_type(a) == T_COMP &&
            s_eq(atom_name(term_val(a)), ":-") &&
            term_arity(a) == 2) {
            int whole;
            whole = copy_term_perm(a);
            if (s_eq(name, "asserta")) {
                int i;
                for (i = nclause; i > 0; i--) {
                    chead[i] = chead[i - 1];
                    cbody[i] = cbody[i - 1];
                    cdel[i] = cdel[i - 1];
                }
                chead[0] = term_arg(whole, 0);
                cbody[0] = term_arg(whole, 1);
                cdel[0] = 0;
            } else {
                chead[nclause] = term_arg(whole, 0);
                cbody[nclause] = term_arg(whole, 1);
                cdel[nclause] = 0;
            }
            nclause++;
        } else {
            int h;
            h = copy_term_perm(a);
            if (s_eq(name, "asserta")) {
                int i;
                for (i = nclause; i > 0; i--) {
                    chead[i] = chead[i - 1];
                    cbody[i] = cbody[i - 1];
                    cdel[i] = cdel[i - 1];
                }
                chead[0] = h;
                cbody[0] = -1;
                cdel[0] = 0;
            } else {
                chead[nclause] = h;
                cbody[nclause] = -1;
                cdel[nclause] = 0;
            }
            nclause++;
        }
        return det(1, rest, barrier);
    }
    return builtin_dispatch2(t, rest, barrier,
                             handled);
}
