/* tgo3.c - Tiny Go statements + declarations. */
#include "tgo.h"


void copy_tok(char *d)
{
    int i;
    for (i = 0; toktext[i] && i < 63; i++) d[i] = toktext[i];
    d[i] = 0;
}
static int is_assign_op(void)
{
    return is_sym(":=") || is_sym("=") || is_sym("+=") ||
        is_sym("-=") || is_sym("*=") || is_sym("/=") ||
        is_sym("%=") || is_sym("&=") || is_sym("|=") ||
        is_sym("^=") || is_sym("<<=") || is_sym(">>=") ||
        is_sym("&^=");
}
void skip_balanced(char *open, char *close)
{
    int d;
    if (!accept_sym(open)) return;
    d = 1;
    while (d > 0 && tok != T_EOF) {
        if (is_sym(open)) d++;
        if (is_sym(close)) d--;
        next_tok();
    }
}
/* token-only scan: assignment / incdec / send?
 * returns 0 no, 1 assign, 2 incdec, 3 send */
int scan_stmt_form(void)
{
    int r;
    r = 0;
    lex_mark();
    if (tok == T_ID) {
        next_tok();
        if (is_sym("<-")) r = 3;
        else {
            for (;;) {
                if (is_sym("[")) skip_balanced("[", "]");
                else if (is_sym(".")) {
                    next_tok();
                    if (tok == T_ID) next_tok();
                } else break;
            }
            if (is_assign_op()) r = 1;
            else if (is_sym("++") || is_sym("--")) r = 2;
            else if (is_sym("<-")) r = 3;
            else if (is_sym(",")) {
                r = 1;
                while (accept_sym(",")) {
                    if (tok != T_ID) { r = 0; break; }
                    next_tok();
                    if (is_sym("[")) skip_balanced("[", "]");
                }
                if (r && !is_assign_op()) r = 0;
            }
        }
    }
    lex_rewind();
    return r;
}
int scan_has_semi(void)
{
    int d, r;
    d = 0; r = 0;
    lex_mark();
    while (tok != T_EOF) {
        if (is_sym("(") || is_sym("[")) d++;
        else if (is_sym(")") || is_sym("]")) d--;
        else if (d == 0 && is_sym(";")) { r = 1; break; }
        else if (d == 0 && is_sym("{")) break;
        next_tok();
    }
    lex_rewind();
    return r;
}

/* store top of stack into named var; declare=1
 * creates a local (:= / var), global=1 a global */
void store_name(char *name, int declare, int global)
{
    int i;
    if (s_eq(name, "_")) { emit(OP_POP, 0); return; }
    if (global) { emit(OP_STOREG, find_glob(name)); return; }
    if (declare) { emit(OP_STOREL, alloc_local(name)); return; }
    i = find_local(name);
    if (i >= 0) { emit(OP_STOREL, i); return; }
    /* must be an existing global */
    for (i = 0; i < nglob; i++)
        if (s_eq(globname[i], name)) {
            emit(OP_STOREG, i);
            return;
        }
    errline = tokline;
    seterr("undefined variable");
    emit(OP_POP, 0);
}
void load_name(char *name)
{
    int i;
    i = find_local(name);
    if (i >= 0) { emit(OP_LOADL, i); return; }
    emit(OP_LOADG, find_glob(name));
}

/* var/const declaration; global=1 at top level
 * (code goes to init buffer).  Keyword consumed. */
void parse_var_decl(int global, int isconst)
{
    char names[8][64];
    int nn, i, z, nexpr;
    if (accept_sym("(")) {
        iota_val = 0;
        while (!is_sym(")") && tok != T_EOF) {
            if (accept_sym(";")) continue;
            parse_var_decl(global, isconst);
            iota_val++;
            accept_sym(";");
        }
        expect_sym(")");
        iota_val = 0;
        return;
    }
    nn = 0;
    for (;;) {
        expect_id();
        copy_tok(names[nn]);
        if (nn < 7) nn++;
        next_tok();
        if (!accept_sym(",")) break;
    }
    z = 0;
    if (!is_sym("=") && !is_sym(";") && !is_sym(")") &&
        !is_sym("}") && tok != T_EOF && !toknl)
        z = parse_type_zero();
    else if (!is_sym("=") && (tok == T_ID || is_sym("[") ||
             is_sym("*") || is_sym("<-")))
        z = parse_type_zero();
    nexpr = 0;
    if (accept_sym("=")) {
        for (;;) {
            parse_expr();
            nexpr++;
            if (!accept_sym(",")) break;
        }
    } else if (isconst && iota_val > 0) {
        /* const block spec without expression
         * repeats the iota progression */
        for (i = 0; i < nn; i++) emit(OP_PUSH, iota_val);
        nexpr = nn;
    } else {
        for (i = 0; i < nn; i++) emit_zero(z);
        nexpr = nn;
    }
    if (nexpr != nn) {
        errline = tokline;
        seterr("assignment count mismatch");
    }
    for (i = nn - 1; i >= 0; i--)
        store_name(names[i], 1, global);
    (void)isconst;
}

/* assignment / incdec / send statement */
void parse_assign_stmt(void)
{
    char names[8][64];
    char op[8];
    int nn, i, form, index_target;
    form = scan_stmt_form();
    nn = 0; index_target = 0;
    /* parse targets */
    for (;;) {
        expect_id();
        copy_tok(names[nn]);
        next_tok();
        if (is_sym("[")) {
            if (nn != 0) seterr("index in multi-assign");
            load_name(names[nn]);
            next_tok();
            parse_expr();
            expect_sym("]");
            index_target = 1;
        }
        if (nn < 7) nn++;
        if (!accept_sym(",")) break;
    }
    if (form == 3) { /* send: target already loaded
                        if index, else load name */
        if (!index_target) load_name(names[0]);
        expect_sym("<-");
        parse_expr();
        emit(OP_SEND, 0);
        return;
    }
    if (form == 2) { /* ++ / -- */
        int inc;
        inc = is_sym("++");
        next_tok();
        if (index_target) {
            emit(OP_DUP2, 0);
            emit(OP_INDEX, 0);
            emit(OP_PUSH, 1);
            emit(inc ? OP_ADD : OP_SUB, 0);
            emit(OP_STOREIDX, 0);
        } else {
            load_name(names[0]);
            emit(OP_PUSH, 1);
            emit(inc ? OP_ADD : OP_SUB, 0);
            store_name(names[0], 0, 0);
        }
        return;
    }
    copy_tok(op);
    next_tok(); /* assign op */
    if (s_eq(op, ":=") || s_eq(op, "=")) {
        int declare;
        declare = s_eq(op, ":=");
        if (nn == 2 && accept_sym("<-")) {
            parse_expr();
            emit(OP_RECVOK, 0);
            store_name(names[1], declare, 0);
            store_name(names[0], declare, 0);
            return;
        }
        if (index_target) {
            parse_expr();
            emit(OP_STOREIDX, 0);
            return;
        }
        {
            int nexpr;
            nexpr = 0;
            for (;;) {
                parse_expr();
                nexpr++;
                if (!accept_sym(",")) break;
            }
            if (nexpr != nn) {
                errline = tokline;
                seterr("assignment count mismatch");
            }
            for (i = nn - 1; i >= 0; i--)
                store_name(names[i], declare, 0);
        }
        return;
    }
    /* compound assignment, single target */
    if (index_target) {
        emit(OP_DUP2, 0);
        emit(OP_INDEX, 0);
    } else {
        load_name(names[0]);
    }
    parse_expr();
    if (s_eq(op, "+=")) emit(OP_ADD, 0);
    else if (s_eq(op, "-=")) emit(OP_SUB, 0);
    else if (s_eq(op, "*=")) emit(OP_MUL, 0);
    else if (s_eq(op, "/=")) emit(OP_DIV, 0);
    else if (s_eq(op, "%=")) emit(OP_MOD, 0);
    else if (s_eq(op, "&=")) emit(OP_AND, 0);
    else if (s_eq(op, "|=")) emit(OP_OR, 0);
    else if (s_eq(op, "^=")) emit(OP_XOR, 0);
    else if (s_eq(op, "<<=")) emit(OP_SHL, 0);
    else if (s_eq(op, ">>=")) emit(OP_SHR, 0);
    else if (s_eq(op, "&^=")) {
        emit(OP_PUSH, -1); emit(OP_XOR, 0); emit(OP_AND, 0);
    }
    if (index_target) emit(OP_STOREIDX, 0);
    else store_name(names[0], 0, 0);
}

