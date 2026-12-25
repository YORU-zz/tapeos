/* terl2.c - Tiny Erlang lexer + parser.
 * Module form: -module(m). -export([...]).
 * name(Pat,...) [when Guard] -> Body;
 * name(...) -> Body.
 * Expressions: pattern match =, case/if/
 * receive/fun, spawn via BIF, Pid ! Msg,
 * lists [H|T], tuples, strings, atoms. */
#include "terl.h"



static int is_digit(int c)
{ return c >= '0' && c <= '9'; }
static int is_lower(int c)
{ return c >= 'a' && c <= 'z'; }
static int is_upper(int c)
{ return c >= 'A' && c <= 'Z'; }
static int is_idc(int c)
{
    return is_lower(c) || is_upper(c) ||
           is_digit(c) || c == '_' || c == '@';
}
void lex_next(void)
{
    int c, i;
    for (;;) {
        c = *lx_sp & 255;
        if (c == 0) { lx_tok = T_EOF; return; }
        if (c == '\n') { lx_line++; lx_sp++; continue; }
        if (c <= 32) { lx_sp++; continue; }
        if (c == '%') {
            while (*lx_sp && *lx_sp != '\n') lx_sp++;
            continue;
        }
        break;
    }
    lx_tokline = lx_line;
    c = *lx_sp & 255;
    if (is_lower(c)) {
        i = 0;
        while (is_idc(*lx_sp & 255)) {
            if (i < 63) lx_tokbuf[i++] = *lx_sp;
            lx_sp++;
        }
        lx_tokbuf[i] = 0;
        lx_tok = T_ATOM;
        lx_tokval = intern_atom(lx_tokbuf, i);
        return;
    }
    if (is_upper(c) || c == '_') {
        i = 0;
        while (is_idc(*lx_sp & 255)) {
            if (i < 63) lx_tokbuf[i++] = *lx_sp;
            lx_sp++;
        }
        lx_tokbuf[i] = 0;
        if (i == 1 && lx_tokbuf[0] == '_') {
            lx_tok = T_ANON;
            lx_tokval = lx_anon++;
            return;
        }
        lx_tok = T_VAR;
        lx_tokval = intern_var(lx_tokbuf, i);
        return;
    }
    if (is_digit(c)) {
        int v, base, d;
        v = 0;
        while (is_digit(*lx_sp & 255)) {
            v = v * 10 + (*lx_sp - '0');
            lx_sp++;
        }
        if (*lx_sp == '#' && v >= 2 && v <= 36) {
            base = v; v = 0; lx_sp++;
            for (;;) {
                c = *lx_sp & 255;
                if (is_digit(c)) d = c - '0';
                else if (is_upper(c)) d = c - 'A' + 10;
                else if (is_lower(c)) d = c - 'a' + 10;
                else break;
                if (d >= base) break;
                v = v * base + d;
                lx_sp++;
            }
        }
        lx_tok = T_NUM; lx_tokval = v;
        return;
    }
    if (c == '"') {
        i = 0; lx_sp++;
        while (*lx_sp && *lx_sp != '"') {
            if (*lx_sp == '\\' && lx_sp[1]) {
                lx_sp++;
                if (*lx_sp == 'n') lx_tokbuf[i++] = '\n';
                else if (*lx_sp == 't') lx_tokbuf[i++] = '\t';
                else if (*lx_sp == 'r') lx_tokbuf[i++] = '\r';
                else lx_tokbuf[i++] = *lx_sp;
                lx_sp++;
            } else {
                if (*lx_sp == '\n') lx_line++;
                if (i < 63) lx_tokbuf[i++] = *lx_sp;
                lx_sp++;
            }
            if (i >= 63) break;
        }
        if (*lx_sp == '"') lx_sp++;
        lx_tokbuf[i] = 0;
        lx_tok = T_STR;
        lx_tokval = intern_str(lx_tokbuf, i);
        return;
    }
    if (c == '\'') {
        i = 0; lx_sp++;
        while (*lx_sp && *lx_sp != '\'') {
            if (*lx_sp == '\\' && lx_sp[1]) lx_sp++;
            if (i < 63) lx_tokbuf[i++] = *lx_sp;
            lx_sp++;
        }
        if (*lx_sp == '\'') lx_sp++;
        lx_tokbuf[i] = 0;
        lx_tok = T_ATOM;
        lx_tokval = intern_atom(lx_tokbuf, i);
        return;
    }
    if (c == '$') {
        lx_sp++;
        if (*lx_sp == '\\' && lx_sp[1]) {
            lx_sp++;
            if (*lx_sp == 'n') lx_tokval = '\n';
            else if (*lx_sp == 't') lx_tokval = '\t';
            else lx_tokval = *lx_sp & 255;
            lx_sp++;
        } else {
            lx_tokval = *lx_sp & 255;
            if (*lx_sp) lx_sp++;
        }
        lx_tok = T_NUM;
        return;
    }
    /* symbols, longest first */
    lx_tok = T_SYM;
    if (lx_sp[0] == '-' && lx_sp[1] == '>') {
        lx_toksym = 1000; lx_sp += 2; return;
    }
    if (lx_sp[0] == '=' && lx_sp[1] == ':' && lx_sp[2] == '=') {
        lx_toksym = 1001; lx_sp += 3; return;
    }
    if (lx_sp[0] == '=' && lx_sp[1] == '/' && lx_sp[2] == '=') {
        lx_toksym = 1002; lx_sp += 3; return;
    }
    if (lx_sp[0] == '=' && lx_sp[1] == '=') {
        lx_toksym = 1003; lx_sp += 2; return;
    }
    if (lx_sp[0] == '/' && lx_sp[1] == '=') {
        lx_toksym = 1004; lx_sp += 2; return;
    }
    if (lx_sp[0] == '=' && lx_sp[1] == '<') {
        lx_toksym = 1005; lx_sp += 2; return;
    }
    if (lx_sp[0] == '>' && lx_sp[1] == '=') {
        lx_toksym = 1006; lx_sp += 2; return;
    }
    if (lx_sp[0] == '+' && lx_sp[1] == '+') {
        lx_toksym = 1007; lx_sp += 2; return;
    }
    if (lx_sp[0] == '-' && lx_sp[1] == '-') {
        lx_toksym = 1008; lx_sp += 2; return;
    }
    if (lx_sp[0] == '<' && lx_sp[1] == '<') {
        lx_toksym = 1009; lx_sp += 2; return;
    }
    if (lx_sp[0] == '>' && lx_sp[1] == '>') {
        lx_toksym = 1010; lx_sp += 2; return;
    }
    lx_toksym = c;
    lx_sp++;
}
int parse_expr(void);
int parse_body(void);
int parse_pattern(void)
{
    int n, h, t, first, last, e;
    if (lx_tok == T_NUM) {
        n = newnode(N_INT, lx_tokval, 0, 0);
        lex_next(); return n;
    }
    if (lx_tok == T_STR) {
        n = newnode(N_STR, lx_tokval, 0, 0);
        lex_next(); return n;
    }
    if (lx_tok == T_ANON) {
        n = newnode(N_ANON, lx_tokval, 0, 0);
        lex_next(); return n;
    }
    if (lx_tok == T_VAR) {
        int v;
        v = lx_tokval;
        lex_next();
        if (accept_sym('=')) {
            n = parse_pattern();
            return newnode(N_ALIAS, v, n, 0);
        }
        return newnode(N_VAR, v, 0, 0);
    }
    if (lx_tok == T_ATOM) {
        n = newnode(N_ATOM, lx_tokval, 0, 0);
        lex_next(); return n;
    }
    if (accept_sym('-')) {
        n = parse_pattern();
        if (ntype[n] == N_INT) na[n] = -na[n];
        return n;
    }
    if (accept_sym('[')) {
        if (accept_sym(']'))
            return newnode(N_NIL, 0, 0, 0);
        first = -1; last = -1;
        for (;;) {
            e = parse_pattern();
            if (first < 0) first = e;
            else nnext[last] = e;
            last = e;
            if (accept_sym('|')) {
                t = parse_pattern();
                break;
            }
            if (accept_sym(',')) continue;
            t = newnode(N_NIL, 0, 0, 0);
            break;
        }
        expect_sym(']', "expected ] in pattern");
        /* build cons chain from element list */
        n = t;
        /* reverse element chain into array walk:
         * collect via recursion-free second pass */
        {
            int elems[16], cnt, i;
            cnt = 0;
            e = first;
            while (e >= 0 && cnt < 16) {
                elems[cnt++] = e;
                e = nnext[e];
            }
            for (i = cnt - 1; i >= 0; i--) {
                nnext[elems[i]] = -1;
                n = newnode(N_CONS, elems[i], n, 0);
            }
        }
        (void)h;
        return n;
    }
    if (accept_sym('{')) {
        first = -1; last = -1;
        if (!accept_sym('}')) {
            for (;;) {
                e = parse_pattern();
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
    seterr("bad pattern");
    lex_next();
    return newnode(N_ANON, 0, 0, 0);
}
int parse_args(void)
{
    int first, last, e;
    first = -1; last = -1;
    expect_sym('(', "expected (");
    if (accept_sym(')')) return -1;
    for (;;) {
        e = parse_expr();
        if (first < 0) first = e;
        else nnext[last] = e;
        last = e;
        if (accept_sym(',')) continue;
        expect_sym(')', "expected )");
        break;
    }
    return first;
}
int parse_clauses(int with_patterns);
