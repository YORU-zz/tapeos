/* tlucid2.c - Tiny Lucid lexer + parser.
 * Grammar (precedence low to high):
 *   expr    := asa [where defs end]
 *   asa     := fby {(asa|upon|wvr|whenever) fby}
 *   fby     := or [fby fby]        (right assoc)
 *   or/and/comparison/add/mul      (pointwise)
 *   unary   := (-|not|first|next|current) unary
 *   primary := number | string | true | false
 *            | name | name(args) | (expr)
 *            | if expr then expr else expr fi
 *   def     := name = expr ;
 *            | name(params) = expr ;
 *   stmt    := def | show ... ; | print ... ;
 *            | quit ; | expr ;   (bare: show 10)
 * show/print take an optional string label:
 *   show "nat", nat, 10;   print "x", x;
 * Comments: // line and block comments. */
#include "tlucid.h"

static char *sp;
static int tok, tokval, line;
static char tokbuf[64];
#define T_EOF 0
#define T_NAME 1
#define T_NUM 2
#define T_STR 3
#define T_SYM 4
/* symbol codes are the character itself for
 * single chars; two-char operators: */
#define S_EQEQ 256
#define S_NE 257
#define S_LE 258
#define S_GE 259

static int is_alpha(int c)
{
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') || c == '_';
}
static int is_digit(int c)
{ return c >= '0' && c <= '9'; }
static void lex_next(void)
{
    int c, i, v;
    for (;;) {
        c = *sp & 255;
        if (c == ' ' || c == '\t' || c == '\r') {
            sp++;
        } else if (c == '\n') {
            sp++; line++;
        } else if (c == '/' && sp[1] == '/') {
            while (*sp && *sp != '\n') sp++;
        } else if (c == '/' && sp[1] == '*') {
            sp += 2;
            while (*sp &&
                   !(sp[0] == '*' && sp[1] == '/')) {
                if (*sp == '\n') line++;
                sp++;
            }
            if (*sp) sp += 2;
        } else break;
    }
    c = *sp & 255;
    if (!c) { tok = T_EOF; return; }
    if (is_alpha(c)) {
        i = 0;
        while (is_alpha(*sp & 255) ||
               is_digit(*sp & 255)) {
            if (i < 63) tokbuf[i++] = *sp;
            sp++;
        }
        tokbuf[i] = 0;
        tok = T_NAME;
        return;
    }
    if (is_digit(c)) {
        v = 0;
        if (c == '0' && (sp[1] == 'x' ||
                         sp[1] == 'X')) {
            sp += 2;
            while (is_digit(*sp & 255) ||
                   (*sp >= 'a' && *sp <= 'f') ||
                   (*sp >= 'A' && *sp <= 'F')) {
                c = *sp & 255;
                v = v * 16 + (is_digit(c) ? c - '0' :
                    (c >= 'a' ? c - 'a' + 10 :
                                c - 'A' + 10));
                sp++;
            }
        } else {
            while (is_digit(*sp & 255)) {
                v = v * 10 + (*sp - '0');
                sp++;
            }
        }
        tokval = v & 65535;
        if (tokval >= 32768) tokval -= 65536;
        tok = T_NUM;
        return;
    }
    if (c == '"') {
        sp++;
        i = 0;
        while (*sp && *sp != '"') {
            c = *sp & 255;
            if (c == '\\' && sp[1]) {
                sp++;
                c = *sp & 255;
                if (c == 'n') c = '\n';
                else if (c == 't') c = '\t';
                else if (c == 'r') c = '\r';
            }
            if (i < 63) tokbuf[i++] = (char)c;
            sp++;
        }
        if (*sp == '"') sp++;
        else { errline = line; seterr("unterminated string"); }
        tokbuf[i] = 0;
        tokval = intern_str(tokbuf, i);
        tok = T_STR;
        return;
    }
    sp++;
    tok = T_SYM;
    tokval = c;
    if (c == '=' && *sp == '=') { sp++; tokval = S_EQEQ; }
    else if (c == '!' && *sp == '=') { sp++; tokval = S_NE; }
    else if (c == '<' && *sp == '=') { sp++; tokval = S_LE; }
    else if (c == '>' && *sp == '=') { sp++; tokval = S_GE; }
    else if (c == '<' && *sp == '>') { sp++; tokval = S_NE; }
}
static int is_kw(char *s)
{ return tok == T_NAME && s_eq(tokbuf, s); }
static int accept_kw(char *s)
{
    if (is_kw(s)) { lex_next(); return 1; }
    return 0;
}
static int accept_sym(int s)
{
    if (tok == T_SYM && tokval == s) {
        lex_next(); return 1;
    }
    return 0;
}
static void expect_sym(int s, char *m)
{
    if (!accept_sym(s)) {
        errline = line; seterr(m);
    }
}
static void expect_kw(char *s)
{
    if (!accept_kw(s)) {
        errline = line; seterr("expected keyword");
    }
}
static int parse_expr(void);
static int parse_defs(int inwhere);
static int mkbin(int op, int l, int r)
{ return newnode(N_BIN, op, l, r); }
static int parse_primary(void)
{
    int n, name, args, tail, a;
    if (err) return 0;
    if (tok == T_NUM) {
        n = newnode(N_NUM, tokval, -1, -1);
        lex_next();
        return n;
    }
    if (tok == T_STR) {
        n = newnode(N_STR, tokval, -1, -1);
        lex_next();
        return n;
    }
    if (accept_sym('(')) {
        n = parse_expr();
        expect_sym(')', "expected )");
        return n;
    }
    if (accept_kw("if")) {
        int cond, th, el;
        cond = parse_expr();
        expect_kw("then");
        th = parse_expr();
        expect_kw("else");
        el = parse_expr();
        expect_kw("fi");
        return newnode(N_IF, cond, th, el);
    }
    if (is_kw("true")) {
        lex_next();
        return newnode(N_NUM, 1, -1, -1);
    }
    if (is_kw("false")) {
        lex_next();
        return newnode(N_NUM, 0, -1, -1);
    }
    if (tok == T_NAME) {
        name = intern_name(tokbuf, s_len(tokbuf));
        lex_next();
        if (accept_sym('(')) {
            args = -1; tail = -1;
            if (!accept_sym(')')) {
                for (;;) {
                    a = newnode(N_ARG, parse_expr(),
                                -1, -1);
                    if (args < 0) args = a;
                    else nnext[tail] = a;
                    tail = a;
                    if (accept_sym(',')) continue;
                    expect_sym(')', "expected )");
                    break;
                }
            }
            return newnode(N_CALL, name, args, -1);
        }
        return newnode(N_VAR, name, -1, -1);
    }
    errline = line;
    seterr("expected expression");
    return 0;
}
static int parse_unary(void)
{
    if (accept_sym('-'))
        return newnode(N_UN, U_NEG,
                       parse_unary(), -1);
    if (accept_kw("not"))
        return newnode(N_UN, U_NOT,
                       parse_unary(), -1);
    if (accept_kw("first"))
        return newnode(N_UN, U_FIRST,
                       parse_unary(), -1);
    if (accept_kw("next"))
        return newnode(N_UN, U_NEXT,
                       parse_unary(), -1);
    if (accept_kw("current"))
        return newnode(N_UN, U_CURRENT,
                       parse_unary(), -1);
    return parse_primary();
}
static int parse_mul(void)
{
    int l, op;
    l = parse_unary();
    for (;;) {
        if (accept_sym('*')) op = OP_MUL;
        else if (accept_sym('/')) op = OP_DIV;
        else if (accept_sym('%')) op = OP_MOD;
        else if (accept_kw("div")) op = OP_DIV;
        else if (accept_kw("mod")) op = OP_MOD;
        else return l;
        l = mkbin(op, l, parse_unary());
    }
}
static int parse_add(void)
{
    int l, op;
    l = parse_mul();
    for (;;) {
        if (accept_sym('+')) op = OP_ADD;
        else if (accept_sym('-')) op = OP_SUB;
        else return l;
        l = mkbin(op, l, parse_mul());
    }
}
static int parse_cmp(void)
{
    int l, op;
    l = parse_add();
    for (;;) {
        if (tok == T_SYM && tokval == S_EQEQ) op = OP_EQ;
        else if (tok == T_SYM && tokval == S_NE) op = OP_NE;
        else if (tok == T_SYM && tokval == S_LE) op = OP_LE;
        else if (tok == T_SYM && tokval == S_GE) op = OP_GE;
        else if (tok == T_SYM && tokval == '<') op = OP_LT;
        else if (tok == T_SYM && tokval == '>') op = OP_GT;
        else if (is_kw("eq")) op = OP_EQ;
        else if (is_kw("ne")) op = OP_NE;
        else if (is_kw("lt")) op = OP_LT;
        else if (is_kw("le")) op = OP_LE;
        else if (is_kw("gt")) op = OP_GT;
        else if (is_kw("ge")) op = OP_GE;
        else return l;
        lex_next();
        l = mkbin(op, l, parse_add());
    }
}
static int parse_and(void)
{
    int l;
    l = parse_cmp();
    while (accept_kw("and"))
        l = mkbin(OP_AND, l, parse_cmp());
    return l;
}
static int parse_or(void)
{
    int l;
    l = parse_and();
    while (accept_kw("or"))
        l = mkbin(OP_OR, l, parse_and());
    return l;
}
static int parse_fby(void)
{
    int l;
    l = parse_or();
    if (accept_kw("fby"))
        return mkbin(OP_FBY, l, parse_fby());
    return l;
}
static int parse_expr(void)
{
    int l, op, defs;
    l = parse_fby();
    for (;;) {
        if (accept_kw("asa")) op = OP_ASA;
        else if (accept_kw("upon")) op = OP_UPON;
        else if (accept_kw("wvr")) op = OP_WVR;
        else if (accept_kw("whenever")) op = OP_WVR;
        else break;
        l = mkbin(op, l, parse_fby());
    }
    if (accept_kw("where")) {
        defs = parse_defs(1);
        expect_kw("end");
        l = newnode(N_WHERE, l, defs, -1);
    }
    return l;
}
/* one definition; caller has checked the
 * lookahead shape name [=|(] */
static int parse_def(void)
{
    int name, params, tail, p, body;
    name = intern_name(tokbuf, s_len(tokbuf));
    lex_next();
    params = -1;
    if (accept_sym('(')) {
        tail = -1;
        params = -2; /* mark function, may be 0-ary */
        if (!accept_sym(')')) {
            for (;;) {
                if (tok != T_NAME) {
                    errline = line;
                    seterr("expected parameter");
                    return 0;
                }
                p = newnode(N_PARAM,
                    intern_name(tokbuf,
                                s_len(tokbuf)),
                    -1, -1);
                lex_next();
                if (params == -2) params = p;
                else nnext[tail] = p;
                tail = p;
                if (accept_sym(',')) continue;
                expect_sym(')', "expected )");
                break;
            }
        }
        if (params == -2) params = -3;
    }
    expect_sym('=', "expected = in definition");
    body = parse_expr();
    if (!accept_sym(';') && !is_kw("end") &&
        tok != T_EOF) {
        errline = line;
        seterr("expected ; after definition");
    }
    /* nc: -1 variable, -3 zero-ary function,
     * else parameter list head.  instantiate()
     * treats nc>=0 as function; zero-ary is
     * normalised there via bparams=-3, but the
     * kind test needs care: see parse_defs. */
    return newnode(N_DEF, name, body, params);
}
static int parse_defs(int inwhere)
{
    int head, tail, d;
    head = -1; tail = -1;
    while (!err && tok != T_EOF &&
           !(inwhere && is_kw("end"))) {
        if (tok != T_NAME) {
            errline = line;
            seterr("expected definition");
            break;
        }
        d = parse_def();
        if (head < 0) head = d;
        else nnext[tail] = d;
        tail = d;
    }
    return head;
}
/* lookahead: is the statement starting here a
 * definition?  Scan the source text without
 * disturbing the lexer state. */
static int stmt_is_def(void)
{
    char *p;
    int depth;
    if (tok != T_NAME) return 0;
    if (is_kw("show") || is_kw("print") ||
        is_kw("quit") || is_kw("if") ||
        is_kw("first") || is_kw("next") ||
        is_kw("current") || is_kw("not") ||
        is_kw("true") || is_kw("false"))
        return 0;
    p = sp;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '=' && p[1] != '=') return 1;
    if (*p != '(') return 0;
    depth = 0;
    while (*p) {
        if (*p == '(') depth++;
        else if (*p == ')') {
            depth--;
            if (depth == 0) { p++; break; }
        }
        p++;
    }
    while (*p == ' ' || *p == '\t') p++;
    return *p == '=' && p[1] != '=';
}
static int parse_show(int isshow)
{
    int label, expr, count;
    lex_next(); /* show / print */
    label = -1; count = -1;
    if (tok == T_STR) {
        label = tokval;
        lex_next();
        if (accept_sym(';'))
            return newnode(isshow ? N_SHOW : N_PRINT,
                           newnode(N_STR, label, -1, -1),
                           -1, -1);
        expect_sym(',', "expected , after label");
    }
    expr = parse_expr();
    if (accept_sym(',')) count = parse_expr();
    expect_sym(';', "expected ;");
    return newnode(isshow ? N_SHOW : N_PRINT,
                   expr, count, label);
}
int parse_program(char *src)
{
    int head, tail, s;
    sp = src;
    line = 1;
    lex_next();
    head = -1; tail = -1;
    while (!err && tok != T_EOF) {
        if (accept_sym(';')) continue;
        if (is_kw("show")) s = parse_show(1);
        else if (is_kw("print")) s = parse_show(0);
        else if (is_kw("quit")) {
            lex_next();
            expect_sym(';', "expected ;");
            s = newnode(N_QUIT, -1, -1, -1);
        } else if (stmt_is_def()) {
            s = parse_def();
        } else {
            s = newnode(N_SHOW, parse_expr(),
                        -1, -1);
            expect_sym(';', "expected ;");
        }
        if (head < 0) head = s;
        else nnext[tail] = s;
        tail = s;
    }
    if (err) return -1;
    return head;
}
