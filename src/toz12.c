/* toz12.c - Tiny Oz expression and pattern
 * parser (overlay, same group as toz6). */
#include "toz.h"
int parse_stmt(void);
int parse_expr(void);
int parse_pattern(void);
int parse_funlike(int isproc, int *name_out);
int parse_seq(void);
int parse_if(void);
int parse_case(void);
int parse_local(void);
int parse_try(void);
int chain_node(int head, int node);
static int parse_fields(int ispat)
{
    int head, idx;
    head = -1;
    idx = 1;
    while (!(lx_tok == T_SYM && lx_toksym == ')') &&
           lx_tok != T_EOF && !err) {
        int key, isatom, val;
        key = idx; isatom = 0;
        if (lx_tok == T_ATOM) {
            /* lookahead is hard: an atom followed
             * by ':' is a feature; records use
             * label(field:val), tuples label(v).
             * Save state by peeking raw text. */
            char *save;
            int savetok, saveval, saveline;
            char savebuf[64];
            int i;
            save = lx_sp; savetok = lx_tok;
            saveval = lx_tokval; saveline = lx_line;
            for (i = 0; i < 64; i++)
                savebuf[i] = lx_tokbuf[i];
            {
                int atom;
                atom = intern_atom(lx_tokbuf,
                                   lx_tokval);
                lex_next();
                if (accept_sym(':')) {
                    key = atom; isatom = 1;
                    val = ispat ? parse_pattern()
                                : parse_expr();
                } else {
                    /* restore and parse as expr */
                    lx_sp = save; lx_tok = savetok;
                    lx_tokval = saveval;
                    lx_line = saveline;
                    for (i = 0; i < 64; i++)
                        lx_tokbuf[i] = savebuf[i];
                    val = ispat ? parse_pattern()
                                : parse_expr();
                }
            }
        } else if (lx_tok == T_NUM) {
            char *save;
            int savetok, saveval, saveline, num;
            char savebuf[64];
            int i;
            save = lx_sp; savetok = lx_tok;
            saveval = lx_tokval; saveline = lx_line;
            for (i = 0; i < 64; i++)
                savebuf[i] = lx_tokbuf[i];
            num = lx_tokval;
            lex_next();
            if (accept_sym(':')) {
                key = num; isatom = 0;
                val = ispat ? parse_pattern()
                            : parse_expr();
            } else {
                lx_sp = save; lx_tok = savetok;
                lx_tokval = saveval;
                lx_line = saveline;
                for (i = 0; i < 64; i++)
                    lx_tokbuf[i] = savebuf[i];
                val = ispat ? parse_pattern()
                            : parse_expr();
            }
        } else {
            val = ispat ? parse_pattern()
                        : parse_expr();
        }
        head = chain_node(head,
                     newnode(N_FIELD, key, val,
                             isatom));
        idx++;
        accept_sym(',');
    }
    return head;
}
static int parse_primary(void)
{
    int node, name;
    if (lx_tok == T_NUM) {
        node = newnode(N_INT, lx_tokval, 0, 0);
        lex_next();
        return node;
    }
    if (lx_tok == T_STR) {
        node = newnode(N_STR,
                       intern_str(lx_tokbuf,
                                  lx_tokval), 0, 0);
        lex_next();
        return node;
    }
    if (lx_tok == T_ANON) {
        lex_next();
        return newnode(N_ANON, 0, 0, 0);
    }
    if (lx_tok == T_VAR) {
        node = newnode(N_VAR,
                       intern_var(lx_tokbuf,
                                  lx_tokval), 0, 0);
        lex_next();
        return node;
    }
    if (is_kw("if")) return parse_if();
    if (is_kw("case")) return parse_case();
    if (is_kw("local")) return parse_local();
    if (is_kw("try")) return parse_try();
    if (is_kw("thread")) return parse_stmt();
    if (is_kw("fun") || is_kw("proc")) {
        int isproc;
        isproc = is_kw("proc");
        lex_next();
        return parse_funlike(isproc, &name);
    }
    if (lx_tok == T_ATOM) {
        int atom;
        atom = intern_atom(lx_tokbuf, lx_tokval);
        lex_next();
        if (accept_sym('(')) {
            int fields;
            fields = parse_fields(0);
            expect_sym(')', "expected )");
            return newnode(N_REC, atom, fields, 0);
        }
        return newnode(N_ATOM, atom, 0, 0);
    }
    if (accept_sym('(')) {
        node = parse_expr();
        expect_sym(')', "expected )");
        return node;
    }
    if (accept_sym('[')) {
        int head, tail;
        if (accept_sym(']'))
            return newnode(N_NIL, 0, 0, 0);
        head = -1;
        for (;;) {
            node = parse_expr();
            head = chain_node(head, node);
            if (accept_sym('|')) {
                tail = parse_expr();
                expect_sym(']', "expected ]");
                return newnode(N_LIST, head, tail, 0);
            }
            if (accept_sym(']'))
                return newnode(N_LIST, head, -1, 0);
            accept_sym(',');
        }
    }
    if (accept_sym('{')) {
        int callee, args;
        callee = parse_expr();
        args = -1;
        while (!(lx_tok == T_SYM &&
                 lx_toksym == '}') &&
               lx_tok != T_EOF && !err) {
            node = parse_expr();
            args = chain_node(args, node);
            accept_sym(',');
        }
        expect_sym('}', "expected }");
        return newnode(N_CALL, callee, args, 0);
    }
    errline = lx_line;
    seterr("unexpected token");
    lex_next();
    return newnode(N_NIL, 0, 0, 0);
}
static int parse_postfix(void)
{
    int node;
    node = parse_primary();
    while (lx_tok == T_SYM && lx_toksym == '.') {
        lex_next();
        if (lx_tok == T_NUM) {
            node = newnode(N_FEAT, node,
                           lx_tokval, 0);
            lex_next();
        } else if (lx_tok == T_ATOM) {
            node = newnode(N_FEAT, node,
                           intern_atom(lx_tokbuf,
                                       lx_tokval),
                           1);
            lex_next();
        } else {
            errline = lx_line;
            seterr("expected feature");
            break;
        }
    }
    return node;
}
static int parse_unary(void)
{
    if (accept_sym('-'))
        return newnode(N_UN, OP_NEG,
                       parse_unary(), 0);
    if (accept_sym('@'))
        return newnode(N_UN, OP_AT,
                       parse_unary(), 0);
    if (is_kw("not")) {
        lex_next();
        return newnode(N_UN, OP_NOT,
                       parse_unary(), 0);
    }
    return parse_postfix();
}
static int binop_of(int level)
{
    if (level == 1 && is_kw("orelse")) return OP_OR;
    if (level == 2 && is_kw("andthen")) return OP_AND;
    if (level == 3 && lx_tok == T_SYM) {
        if (lx_toksym == 256) return OP_EQ;
        if (lx_toksym == 257) return OP_NE;
        if (lx_toksym == '<') return OP_LT;
        if (lx_toksym == 258) return OP_LE;
        if (lx_toksym == '>') return OP_GT;
        if (lx_toksym == 259) return OP_GE;
    }
    if (level == 5 && lx_tok == T_SYM) {
        if (lx_toksym == '+') return OP_ADD;
        if (lx_toksym == '-') return OP_SUB;
    }
    if (level == 6) {
        if (lx_tok == T_SYM && lx_toksym == '*')
            return OP_MUL;
        if (is_kw("div")) return OP_DIV;
        if (is_kw("mod")) return OP_MOD;
    }
    return 0;
}
static int parse_level(int level)
{
    int node, op, rhs;
    if (level > 6) return parse_unary();
    if (level == 4) {
        node = parse_level(5);
        if (accept_sym('|')) {
            rhs = parse_level(4);
            return newnode(N_CONS, node, rhs, 0);
        }
        return node;
    }
    node = parse_level(level + 1);
    for (;;) {
        op = binop_of(level);
        if (!op) break;
        lex_next();
        rhs = parse_level(level + 1);
        node = newnode(N_BIN, op, node, rhs);
    }
    return node;
}
int parse_expr(void)
{
    return parse_level(1);
}
static int parse_pat_primary(void)
{
    int node;
    if (lx_tok == T_ANON) {
        lex_next();
        return newnode(N_ANON, 0, 0, 0);
    }
    if (accept_sym('!')) {
        if (lx_tok == T_VAR) {
            node = newnode(N_PIN,
                           intern_var(lx_tokbuf,
                                      lx_tokval),
                           0, 0);
            lex_next();
            return node;
        }
        errline = lx_line;
        seterr("expected variable after !");
        return newnode(N_ANON, 0, 0, 0);
    }
    if (lx_tok == T_VAR) {
        node = newnode(N_VAR,
                       intern_var(lx_tokbuf,
                                  lx_tokval), 0, 0);
        lex_next();
        return node;
    }
    if (lx_tok == T_NUM) {
        node = newnode(N_INT, lx_tokval, 0, 0);
        lex_next();
        return node;
    }
    if (accept_sym('-')) {
        if (lx_tok == T_NUM) {
            node = newnode(N_INT, -lx_tokval, 0, 0);
            lex_next();
            return node;
        }
        errline = lx_line;
        seterr("expected number");
        return newnode(N_NIL, 0, 0, 0);
    }
    if (lx_tok == T_STR) {
        node = newnode(N_STR,
                       intern_str(lx_tokbuf,
                                  lx_tokval), 0, 0);
        lex_next();
        return node;
    }
    if (lx_tok == T_ATOM) {
        int atom;
        atom = intern_atom(lx_tokbuf, lx_tokval);
        lex_next();
        if (accept_sym('(')) {
            int fields;
            fields = parse_fields(1);
            expect_sym(')', "expected )");
            return newnode(N_REC, atom, fields, 0);
        }
        return newnode(N_ATOM, atom, 0, 0);
    }
    if (accept_sym('(')) {
        node = parse_pattern();
        expect_sym(')', "expected )");
        return node;
    }
    if (accept_sym('[')) {
        int head, tail;
        if (accept_sym(']'))
            return newnode(N_NIL, 0, 0, 0);
        head = -1;
        for (;;) {
            node = parse_pattern();
            head = chain_node(head, node);
            if (accept_sym('|')) {
                tail = parse_pattern();
                expect_sym(']', "expected ]");
                return newnode(N_LIST, head, tail, 0);
            }
            if (accept_sym(']'))
                return newnode(N_LIST, head, -1, 0);
            accept_sym(',');
        }
    }
    errline = lx_line;
    seterr("bad pattern");
    lex_next();
    return newnode(N_ANON, 0, 0, 0);
}
int parse_pattern(void)
{
    int node, rhs;
    node = parse_pat_primary();
    if (accept_sym('|')) {
        rhs = parse_pattern();
        return newnode(N_CONS, node, rhs, 0);
    }
    return node;
}
int parse_program(char *src)
{
    int seq;
    lex_init(src);
    seq = parse_seq();
    if (!err && lx_tok != T_EOF) {
        errline = lx_line;
        seterr("trailing tokens");
    }
    if (err) return -1;
    return seq;
}
int parse_repl(char *src)
{
    return parse_program(src);
}
