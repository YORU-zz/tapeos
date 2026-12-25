/* terl7.c - Tiny Erlang parser: operators,
 * clauses, module. */
#include "terl.h"
int parse_unary(void)
{
    int n;
    if (accept_sym('-')) {
        n = parse_unary();
        if (ntype[n] == N_INT) {
            na[n] = -na[n];
            return n;
        }
        return newnode(N_UNOP, OP_NEG, n, 0);
    }
    if (accept_sym('+')) return parse_unary();
    if (is_atom_kw("not")) {
        lex_next();
        return newnode(N_UNOP, OP_NOT,
                       parse_unary(), 0);
    }
    if (is_atom_kw("bnot")) {
        lex_next();
        return newnode(N_UNOP, OP_BNOT,
                       parse_unary(), 0);
    }
    return parse_primary();
}
int parse_mul(void)
{
    int l, r, op;
    l = parse_unary();
    for (;;) {
        op = 0;
        if (lx_tok == T_SYM && lx_toksym == '*') op = OP_MUL;
        else if (lx_tok == T_SYM && lx_toksym == '/')
            op = OP_DIV;
        else if (is_atom_kw("div")) op = OP_DIV;
        else if (is_atom_kw("rem")) op = OP_REM;
        else if (is_atom_kw("band")) op = OP_BAND;
        else if (is_atom_kw("and")) op = OP_AND;
        if (!op) break;
        lex_next();
        r = parse_unary();
        l = newnode(N_BINOP, op, l, r);
    }
    return l;
}
int parse_add(void)
{
    int l, r, op;
    l = parse_mul();
    for (;;) {
        op = 0;
        if (lx_tok == T_SYM && lx_toksym == '+') op = OP_ADD;
        else if (lx_tok == T_SYM && lx_toksym == '-')
            op = OP_SUB;
        else if (is_atom_kw("bor")) op = OP_BOR;
        else if (is_atom_kw("bxor")) op = OP_BXOR;
        else if (is_atom_kw("bsl")) op = OP_BSL;
        else if (is_atom_kw("bsr")) op = OP_BSR;
        else if (is_atom_kw("or")) op = OP_OR;
        else if (is_atom_kw("xor")) op = OP_XOR;
        if (!op) break;
        lex_next();
        r = parse_mul();
        l = newnode(N_BINOP, op, l, r);
    }
    return l;
}
int parse_append(void)
{
    int l, r, op;
    l = parse_add();
    op = 0;
    if (lx_tok == T_SYM && lx_toksym == 1007) op = OP_APPEND;
    else if (lx_tok == T_SYM && lx_toksym == 1008)
        op = OP_SUBTRACT;
    if (op) {
        lex_next();
        r = parse_append();
        return newnode(N_BINOP, op, l, r);
    }
    return l;
}
int parse_cmp(void)
{
    int l, r, op;
    l = parse_append();
    op = 0;
    if (lx_tok == T_SYM) {
        if (lx_toksym == 1003 || lx_toksym == 1001) op = OP_EQ;
        else if (lx_toksym == 1004 || lx_toksym == 1002)
            op = OP_NE;
        else if (lx_toksym == '<') op = OP_LT;
        else if (lx_toksym == 1005) op = OP_LE;
        else if (lx_toksym == '>') op = OP_GT;
        else if (lx_toksym == 1006) op = OP_GE;
    }
    if (op) {
        lex_next();
        r = parse_append();
        return newnode(N_BINOP, op, l, r);
    }
    return l;
}
int parse_andalso(void)
{
    int l, r;
    l = parse_cmp();
    while (is_atom_kw("andalso")) {
        lex_next();
        r = parse_cmp();
        l = newnode(N_BINOP, OP_ANDALSO, l, r);
    }
    return l;
}
int parse_orelse(void)
{
    int l, r;
    l = parse_andalso();
    while (is_atom_kw("orelse")) {
        lex_next();
        r = parse_andalso();
        l = newnode(N_BINOP, OP_ORELSE, l, r);
    }
    return l;
}
int parse_expr(void)
{
    int l, r;
    /* pattern match: try pattern lookahead is
     * hard; parse orelse, then if '=' follows
     * and lhs is pattern-shaped, convert.
     * Pattern-shaped nodes share kinds with
     * expressions except VAR/ANON/ALIAS, and
     * CONS/TUPLE of patterns.  A call lhs with
     * '=' is an error in Erlang too. */
    l = parse_orelse();
    if (lx_tok == T_SYM && lx_toksym == '!') {
        lex_next();
        r = parse_expr();
        return newnode(N_SEND, l, r, 0);
    }
    if (lx_tok == T_SYM && lx_toksym == '=') {
        lex_next();
        r = parse_expr();
        return newnode(N_MATCH, l, r, 0);
    }
    return l;
}
int parse_body(void)
{
    int first, last, e;
    first = -1; last = -1;
    for (;;) {
        e = parse_expr();
        if (first < 0) first = e;
        else nnext[last] = e;
        last = e;
        if (accept_sym(',')) continue;
        break;
    }
    return first;
}
int parse_guard(void)
{
    int g, r;
    g = parse_expr();
    for (;;) {
        if (accept_sym(',')) {
            r = parse_expr();
            g = newnode(N_BINOP, OP_AND, g, r);
            continue;
        }
        if (accept_sym(';')) {
            r = parse_expr();
            g = newnode(N_BINOP, OP_OR, g, r);
            continue;
        }
        break;
    }
    return g;
}
/* with_patterns: 1 = case/receive (one pattern),
 * 0 = if (guard only), 2 = fun (pattern list) */
int parse_clauses(int with_patterns)
{
    int first, last, clause, pats, guard, body;
    first = -1; last = -1;
    for (;;) {
        pats = -1; guard = -1;
        if (with_patterns == 1) {
            pats = parse_pattern();
        } else if (with_patterns == 2) {
            int pf, pl, e;
            pf = -1; pl = -1;
            expect_sym('(', "fun clause needs (");
            if (!accept_sym(')')) {
                for (;;) {
                    e = parse_pattern();
                    if (pf < 0) pf = e;
                    else nnext[pl] = e;
                    pl = e;
                    if (accept_sym(',')) continue;
                    expect_sym(')', "expected )");
                    break;
                }
            }
            pats = pf;
        }
        if (is_atom_kw("when")) {
            lex_next();
            guard = parse_guard();
        }
        expect_sym(1000, "clause needs ->");
        body = parse_body();
        clause = newnode(N_CLAUSE, pats, guard, body);
        if (first < 0) first = clause;
        else nnext[last] = clause;
        last = clause;
        if (accept_sym(';')) {
            if (is_atom_kw("end") ||
                is_atom_kw("after")) break;
            continue;
        }
        break;
    }
    return first;
}
int find_func(int atom, int arity)
{
    int i;
    for (i = 0; i < nfunc; i++)
        if (funcatom[i] == atom &&
            funcarity[i] == arity) return i;
    return -1;
}
void skip_to_dot(void)
{
    while (lx_tok != T_EOF &&
           !(lx_tok == T_SYM && lx_toksym == '.'))
        lex_next();
    if (lx_tok != T_EOF) lex_next();
}
int parse_module(char *src)
{
    lx_sp = src;
    lx_line = 1;
    lx_anon = 0;
    nfunc = 0;
    lex_next();
    while (lx_tok != T_EOF && !err) {
        if (accept_sym('-')) {
            /* attribute: -module(x). etc */
            skip_to_dot();
            continue;
        }
        if (lx_tok != T_ATOM) {
            errline = lx_tokline;
            seterr("expected function name");
            break;
        }
        {
            int name, first, last;
            name = lx_tokval;
            first = -1; last = -1;
            for (;;) {
                int pf, pl, e, guard, body, clause;
                int arity;
                lex_next(); /* past name */
                pf = -1; pl = -1; arity = 0;
                expect_sym('(', "function needs (");
                if (!accept_sym(')')) {
                    for (;;) {
                        e = parse_pattern();
                        arity++;
                        if (pf < 0) pf = e;
                        else nnext[pl] = e;
                        pl = e;
                        if (accept_sym(',')) continue;
                        expect_sym(')', "expected )");
                        break;
                    }
                }
                guard = -1;
                if (is_atom_kw("when")) {
                    lex_next();
                    guard = parse_guard();
                }
                expect_sym(1000, "function needs ->");
                body = parse_body();
                clause = newnode(N_CLAUSE, pf,
                                 guard, body);
                if (first < 0) first = clause;
                else nnext[last] = clause;
                last = clause;
                if (accept_sym(';')) {
                    if (lx_tok == T_ATOM &&
                        lx_tokval == name) continue;
                    errline = lx_tokline;
                    seterr("clause name mismatch");
                    break;
                }
                expect_sym('.', "function needs .");
                if (nfunc < MAXFUNC) {
                    funcatom[nfunc] = name;
                    funcarity[nfunc] = arity;
                    funcclauses[nfunc] = first;
                    nfunc++;
                } else seterr("too many functions");
                break;
            }
        }
    }
    return err ? -1 : 0;
}
int parse_repl_expr(char *src, int *node_out)
{
    lx_sp = src;
    lx_line = 1;
    lex_next();
    if (lx_tok == T_EOF) { *node_out = -1; return 0; }
    *node_out = parse_body();
    if (lx_tok == T_SYM && lx_toksym == '.') lex_next();
    return err ? -1 : 0;
}
