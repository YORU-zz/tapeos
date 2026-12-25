/* terl6.c - Tiny Erlang parser: primary. */
#include "terl.h"
int parse_primary(void)
{
    int n, first, last, e, t;
    if (lx_tok == T_NUM) {
        n = newnode(N_INT, lx_tokval, 0, 0);
        lex_next(); return n;
    }
    if (lx_tok == T_STR) {
        n = newnode(N_STR, lx_tokval, 0, 0);
        lex_next(); return n;
    }
    if (lx_tok == T_ANON) {
        errline = lx_tokline;
        seterr("_ in expression");
        lex_next();
        return newnode(N_INT, 0, 0, 0);
    }
    if (lx_tok == T_VAR) {
        n = newnode(N_VAR, lx_tokval, 0, 0);
        lex_next();
        if (lx_tok == T_SYM && lx_toksym == '(') {
            e = parse_args();
            return newnode(N_CALL, -1, e, n);
        }
        return n;
    }
    if (lx_tok == T_ATOM) {
        if (is_atom_kw("case")) {
            int scrut, clauses;
            lex_next();
            scrut = parse_expr();
            if (!is_atom_kw("of")) {
                errline = lx_tokline;
                seterr("case needs of");
            } else lex_next();
            clauses = parse_clauses(1);
            if (is_atom_kw("end")) lex_next();
            else { errline = lx_tokline; seterr("case needs end"); }
            return newnode(N_CASE, scrut, clauses, 0);
        }
        if (is_atom_kw("if")) {
            int clauses;
            lex_next();
            clauses = parse_clauses(0);
            if (is_atom_kw("end")) lex_next();
            else { errline = lx_tokline; seterr("if needs end"); }
            return newnode(N_IF, clauses, 0, 0);
        }
        if (is_atom_kw("receive")) {
            int clauses, tout, tbody;
            lex_next();
            clauses = -1; tout = -1; tbody = -1;
            if (!is_atom_kw("after"))
                clauses = parse_clauses(1);
            if (is_atom_kw("after")) {
                lex_next();
                tout = parse_expr();
                expect_sym(1000, "after needs ->");
                tbody = parse_body();
            }
            if (is_atom_kw("end")) lex_next();
            else { errline = lx_tokline; seterr("receive needs end"); }
            return newnode(N_RECV, clauses, tout, tbody);
        }
        if (is_atom_kw("fun")) {
            int clauses;
            lex_next();
            /* fun name/arity reference */
            if (lx_tok == T_ATOM) {
                int a, ar;
                a = lx_tokval; lex_next();
                if (accept_sym(':')) {
                    int m;
                    m = a;
                    a = lx_tokval; lex_next();
                    expect_sym('/', "fun ref needs /");
                    ar = lx_tokval; lex_next();
                    /* encode as fun wrapping call */
                    {
                        int args, call, clause, pats;
                        int i, first2, last2;
                        first2 = -1; last2 = -1;
                        for (i = 0; i < ar; i++) {
                            char vb[4];
                            vb[0] = 'A'; vb[1] = '0' + i;
                            vb[2] = 0;
                            pats = newnode(N_VAR,
                                intern_var(vb, 2), 0, 0);
                            if (first2 < 0) first2 = pats;
                            else nnext[last2] = pats;
                            last2 = pats;
                        }
                        args = -1;
                        {
                            int f2, l2;
                            f2 = -1; l2 = -1;
                            for (i = 0; i < ar; i++) {
                                char vb[4];
                                vb[0] = 'A'; vb[1] = '0' + i;
                                vb[2] = 0;
                                e = newnode(N_VAR,
                                    intern_var(vb, 2), 0, 0);
                                if (f2 < 0) f2 = e;
                                else nnext[l2] = e;
                                l2 = e;
                            }
                            args = f2;
                        }
                        call = newnode(N_CALL, a, args, m);
                        clause = newnode(N_CLAUSE,
                                         first2, -1, call);
                        return newnode(N_FUN, clause, 0, 0);
                    }
                }
                expect_sym('/', "fun ref needs /");
                {
                    int ar, args, call, clause, pats;
                    int i, first2, last2, f2, l2;
                    ar = lx_tokval; lex_next();
                    first2 = -1; last2 = -1;
                    f2 = -1; l2 = -1;
                    for (i = 0; i < ar; i++) {
                        char vb[4];
                        vb[0] = 'A'; vb[1] = '0' + i;
                        vb[2] = 0;
                        pats = newnode(N_VAR,
                            intern_var(vb, 2), 0, 0);
                        if (first2 < 0) first2 = pats;
                        else nnext[last2] = pats;
                        last2 = pats;
                        e = newnode(N_VAR,
                            intern_var(vb, 2), 0, 0);
                        if (f2 < 0) f2 = e;
                        else nnext[l2] = e;
                        l2 = e;
                    }
                    args = f2;
                    call = newnode(N_CALL, a, args, -1);
                    clause = newnode(N_CLAUSE,
                                     first2, -1, call);
                    return newnode(N_FUN, clause, 0, 0);
                }
            }
            clauses = parse_clauses(2);
            if (is_atom_kw("end")) lex_next();
            else { errline = lx_tokline; seterr("fun needs end"); }
            return newnode(N_FUN, clauses, 0, 0);
        }
        n = lx_tokval;
        lex_next();
        if (accept_sym(':')) {
            int f;
            if (lx_tok != T_ATOM) {
                errline = lx_tokline;
                seterr("bad remote call");
                return newnode(N_ATOM, n, 0, 0);
            }
            f = lx_tokval; lex_next();
            e = parse_args();
            return newnode(N_CALL, f, e, n);
        }
        if (lx_tok == T_SYM && lx_toksym == '(') {
            e = parse_args();
            return newnode(N_CALL, n, e, -1);
        }
        return newnode(N_ATOM, n, 0, 0);
    }
    if (accept_sym('(')) {
        n = parse_expr();
        expect_sym(')', "expected )");
        return n;
    }
    if (accept_sym('[')) {
        if (accept_sym(']'))
            return newnode(N_NIL, 0, 0, 0);
        first = -1; last = -1;
        for (;;) {
            e = parse_expr();
            if (first < 0) first = e;
            else nnext[last] = e;
            last = e;
            if (accept_sym('|')) {
                t = parse_expr();
                break;
            }
            if (accept_sym(',')) continue;
            t = newnode(N_NIL, 0, 0, 0);
            break;
        }
        expect_sym(']', "expected ]");
        n = t;
        {
            int elems[24], cnt, i;
            cnt = 0; e = first;
            while (e >= 0 && cnt < 24) {
                elems[cnt++] = e;
                e = nnext[e];
            }
            for (i = cnt - 1; i >= 0; i--) {
                nnext[elems[i]] = -1;
                n = newnode(N_CONS, elems[i], n, 0);
            }
        }
        return n;
    }
    if (accept_sym('{')) {
        first = -1; last = -1;
        if (!accept_sym('}')) {
            for (;;) {
                e = parse_expr();
                if (first < 0) first = e;
                else nnext[last] = e;
                last = e;
                if (accept_sym(',')) continue;
                expect_sym('}', "expected }");
                break;
            }
        }
        return newnode(N_TUPLE, first, 0, 0);
    }
    errline = lx_tokline;
    seterr("bad expression");
    lex_next();
    return newnode(N_INT, 0, 0, 0);
}
