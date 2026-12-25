/* toz6.c - Tiny Oz parser (overlay).
 * Statement/expression grammar in Oz shape:
 * local/thread/if/case/for/while/try, proc/fun
 * declarations, {F Args} calls, records
 * label(field:val), tuples label(v v), lists
 * [a b] and H|T, unification X = E, cell
 * assignment C := E.  See docs/lang-tinyoz.md. */
#include "toz.h"

int parse_expr(void);
int parse_seq(void);
int parse_stmt(void);
int parse_pattern(void);
int chain_node(int head, int node);

int chain_node(int head, int node)
{
    int t;
    if (head < 0) return node;
    t = head;
    while (nnext[t] >= 0) t = nnext[t];
    nnext[t] = node;
    return head;
}
static int at_stop(void)
{
    if (lx_tok == T_EOF) return 1;
    if (lx_tok == T_SYM &&
        (lx_toksym == '}' || lx_toksym == ')' ||
         lx_toksym == ']'))
        return 1;
    if (lx_tok == T_ATOM &&
        (is_kw("end") || is_kw("else") ||
         is_kw("elseif") || is_kw("catch") ||
         is_kw("then") || is_kw("do") ||
         is_kw("in") || is_kw("of")))
        return 1;
    return 0;
}
int parse_seq(void)
{
    int head, node;
    head = -1;
    while (!at_stop() && !err) {
        node = parse_stmt();
        if (err) break;
        head = chain_node(head, node);
        accept_sym(';');
    }
    return newnode(N_SEQ, head, 0, 0);
}
static int parse_params(void)
{
    int head, v;
    head = -1;
    while (lx_tok == T_VAR || lx_tok == T_ANON) {
        if (lx_tok == T_ANON)
            v = newnode(N_ANON, 0, 0, 0);
        else
            v = newnode(N_VAR,
                        intern_var(lx_tokbuf,
                                   lx_tokval), 0, 0);
        head = chain_node(head, v);
        lex_next();
    }
    return head;
}
/* proc/fun after the keyword: {Name Params}
 * Body end.  name_out = var id, -2 for $,
 * -1 anonymous without name. */
int parse_funlike(int isproc, int *name_out)
{
    int params, body;
    *name_out = -1;
    expect_sym('{', "expected {");
    if (accept_sym('$')) *name_out = -2;
    else if (lx_tok == T_VAR) {
        *name_out = intern_var(lx_tokbuf, lx_tokval);
        lex_next();
    }
    params = parse_params();
    expect_sym('}', "expected }");
    body = parse_seq();
    expect_kw("end");
    return newnode(N_FUN, params, body,
                   isproc + (*name_out + 2) * 2);
}
int parse_if(void)
{
    int cond, then_s, else_s;
    lex_next(); /* if / elseif */
    cond = parse_expr();
    expect_kw("then");
    then_s = parse_seq();
    if (is_kw("elseif")) {
        int inner;
        inner = parse_if();
        else_s = newnode(N_SEQ, inner, 0, 0);
    } else if (accept_kw("else")) {
        else_s = parse_seq();
        expect_kw("end");
    } else {
        else_s = newnode(N_SEQ, -1, 0, 0);
        expect_kw("end");
    }
    return newnode(N_IF, cond, then_s, else_s);
}
int parse_case(void)
{
    int scrut, clauses, pat, body, cl;
    lex_next(); /* case */
    scrut = parse_expr();
    expect_kw("of");
    clauses = -1;
    for (;;) {
        if (accept_kw("else")) {
            body = parse_seq();
            cl = newnode(N_CLAUSE, -1, body, 0);
            clauses = chain_node(clauses, cl);
            break;
        }
        pat = parse_pattern();
        expect_kw("then");
        body = parse_seq();
        cl = newnode(N_CLAUSE, pat, body, 0);
        clauses = chain_node(clauses, cl);
        if (accept_sym('[')) {
            expect_sym(']', "expected []");
            continue;
        }
        if (is_kw("else")) continue;
        break;
    }
    expect_kw("end");
    return newnode(N_CASE, scrut, clauses, 0);
}
int parse_local(void)
{
    int decls, body, v, init;
    lex_next(); /* local */
    decls = -1;
    while (lx_tok == T_VAR) {
        v = intern_var(lx_tokbuf, lx_tokval);
        lex_next();
        init = -1;
        if (accept_sym('=')) init = parse_expr();
        decls = chain_node(decls,
                      newnode(N_VAR, v, init, 0));
    }
    expect_kw("in");
    body = parse_seq();
    expect_kw("end");
    /* local X = E in S  ==  local X in X = E S */
    {
        int d, inits;
        inits = -1;
        for (d = decls; d >= 0; d = nnext[d]) {
            if (nb[d] >= 0) {
                int u;
                u = newnode(N_UNIFY,
                            newnode(N_VAR, na[d], 0, 0),
                            nb[d], 0);
                inits = chain_node(inits, u);
            }
        }
        if (inits >= 0) {
            int t;
            t = inits;
            while (nnext[t] >= 0) t = nnext[t];
            nnext[t] = na[body];
            na[body] = inits;
        }
    }
    return newnode(N_LOCAL, decls, body, 0);
}
int parse_try(void)
{
    int body, var, cbody;
    lex_next(); /* try */
    body = parse_seq();
    expect_kw("catch");
    var = -1;
    if (lx_tok == T_VAR) {
        var = intern_var(lx_tokbuf, lx_tokval);
        lex_next();
    } else if (lx_tok == T_ANON) {
        lex_next();
    }
    expect_kw("then");
    cbody = parse_seq();
    expect_kw("end");
    return newnode(N_TRY, body, var, cbody);
}
int parse_stmt(void)
{
    int node, name;
    if (is_kw("local")) return parse_local();
    if (is_kw("declare")) {
        lex_next();
        node = parse_seq();
        expect_kw("end");
        return node;
    }
    if (is_kw("thread")) {
        lex_next();
        node = parse_seq();
        expect_kw("end");
        return newnode(N_THREAD, node, 0, 0);
    }
    if (is_kw("if")) return parse_if();
    if (is_kw("case")) return parse_case();
    if (is_kw("try")) return parse_try();
    if (is_kw("skip")) {
        lex_next();
        return newnode(N_SKIP, 0, 0, 0);
    }
    if (is_kw("raise")) {
        lex_next();
        node = parse_expr();
        expect_kw("end");
        return newnode(N_RAISE, node, 0, 0);
    }
    if (is_kw("for")) {
        int var, lo, spec, body, step;
        lex_next();
        var = -1;
        if (lx_tok == T_VAR) {
            var = intern_var(lx_tokbuf, lx_tokval);
            lex_next();
        }
        expect_kw("in");
        lo = parse_expr();
        if (accept_sym(261)) {
            int hi;
            hi = parse_expr();
            step = -1;
            if (accept_sym(';')) step = parse_expr();
            spec = newnode(N_RANGE, lo, hi, step);
        } else {
            spec = newnode(N_INLIST, lo, 0, 0);
        }
        expect_kw("do");
        body = parse_seq();
        expect_kw("end");
        return newnode(N_FOR, var, spec, body);
    }
    if (is_kw("while")) {
        int cond, body;
        lex_next();
        cond = parse_expr();
        expect_kw("do");
        body = parse_seq();
        expect_kw("end");
        return newnode(N_WHILE, cond, body, 0);
    }
    if (is_kw("proc") || is_kw("fun")) {
        int isproc;
        isproc = is_kw("proc");
        lex_next();
        return parse_funlike(isproc, &name);
    }
    node = parse_expr();
    if (accept_sym('=')) {
        int rhs;
        rhs = parse_expr();
        return newnode(N_UNIFY, node, rhs, 0);
    }
    if (accept_sym(260)) {
        int rhs;
        rhs = parse_expr();
        return newnode(N_ASSIGN, node, rhs, 0);
    }
    return node;
}
