/* tgo6.c - Tiny Go operator expressions. */
#include "tgo.h"
void parse_primary(void);
static void parse_postfix(void)
{
    parse_primary();
    for (;;) {
        if (toknl) break;
        if (accept_sym("[")) {
            if (accept_sym(":")) {
                emit(OP_PUSH, 0);
                if (is_sym("]")) emit(OP_PUSH, -1);
                else parse_expr();
                expect_sym("]");
                emit(OP_SLICE, 0);
            } else {
                parse_expr();
                if (accept_sym(":")) {
                    if (is_sym("]")) emit(OP_PUSH, -1);
                    else parse_expr();
                    expect_sym("]");
                    emit(OP_SLICE, 0);
                } else {
                    expect_sym("]");
                    emit(OP_INDEX, 0);
                }
            }
            continue;
        }
        if (is_sym("(")) {
            int argc;
            parse_call_args(&argc);
            emit(OP_CALLIND, argc);
            continue;
        }
        if (is_sym(".")) {
            seterr("fields/methods not supported");
            next_tok();
            if (tok == T_ID) next_tok();
            continue;
        }
        break;
    }
}

static void parse_unary(void)
{
    if (accept_sym("-")) { parse_unary(); emit(OP_NEG, 0); return; }
    if (accept_sym("+")) { parse_unary(); return; }
    if (accept_sym("!")) { parse_unary(); emit(OP_NOT, 0); return; }
    if (accept_sym("^")) {
        parse_unary();
        emit(OP_PUSH, -1);
        emit(OP_XOR, 0);
        return;
    }
    if (accept_sym("<-")) { parse_unary(); emit(OP_RECV, 0); return; }
    if (accept_sym("*")) { parse_unary(); return; }
    if (accept_sym("&")) { parse_unary(); return; }
    parse_postfix();
}

static int binprec(char *s)
{
    if (s_eq(s, "||")) return 1;
    if (s_eq(s, "&&")) return 2;
    if (s_eq(s, "==") || s_eq(s, "!=") || s_eq(s, "<") ||
        s_eq(s, "<=") || s_eq(s, ">") || s_eq(s, ">="))
        return 3;
    if (s_eq(s, "+") || s_eq(s, "-") || s_eq(s, "|") ||
        s_eq(s, "^")) return 4;
    if (s_eq(s, "*") || s_eq(s, "/") || s_eq(s, "%") ||
        s_eq(s, "<<") || s_eq(s, ">>") || s_eq(s, "&") ||
        s_eq(s, "&^")) return 5;
    return 0;
}
static void parse_binary(int minp)
{
    char op[8];
    int p, i, jz, jmp;
    parse_unary();
    for (;;) {
        if (toknl) break;
        if (tok != T_SYM) break;
        p = binprec(toktext);
        if (p == 0 || p < minp) break;
        for (i = 0; toktext[i]; i++) op[i] = toktext[i];
        op[i] = 0;
        next_tok();
        if (s_eq(op, "&&")) {
            jz = emit(OP_JZ, 0);
            parse_binary(p + 1);
            jmp = emit(OP_JMP, 0);
            patch(jz, cur_pc());
            emit(OP_PUSHB, 0);
            patch(jmp, cur_pc());
            continue;
        }
        if (s_eq(op, "||")) {
            jz = emit(OP_JZ, 0);
            emit(OP_PUSHB, 1);
            jmp = emit(OP_JMP, 0);
            patch(jz, cur_pc());
            parse_binary(p + 1);
            patch(jmp, cur_pc());
            continue;
        }
        parse_binary(p + 1);
        if (s_eq(op, "+")) emit(OP_ADD, 0);
        else if (s_eq(op, "-")) emit(OP_SUB, 0);
        else if (s_eq(op, "*")) emit(OP_MUL, 0);
        else if (s_eq(op, "/")) emit(OP_DIV, 0);
        else if (s_eq(op, "%")) emit(OP_MOD, 0);
        else if (s_eq(op, "==")) emit(OP_EQ, 0);
        else if (s_eq(op, "!=")) emit(OP_NE, 0);
        else if (s_eq(op, "<")) emit(OP_LT, 0);
        else if (s_eq(op, "<=")) emit(OP_LE, 0);
        else if (s_eq(op, ">")) emit(OP_GT, 0);
        else if (s_eq(op, ">=")) emit(OP_GE, 0);
        else if (s_eq(op, "&")) emit(OP_AND, 0);
        else if (s_eq(op, "|")) emit(OP_OR, 0);
        else if (s_eq(op, "^")) emit(OP_XOR, 0);
        else if (s_eq(op, "<<")) emit(OP_SHL, 0);
        else if (s_eq(op, ">>")) emit(OP_SHR, 0);
        else if (s_eq(op, "&^")) {
            emit(OP_PUSH, -1); emit(OP_XOR, 0); emit(OP_AND, 0);
        }
    }
}
void parse_expr(void) { parse_binary(1); }

/* finish compile: append init code + call main */
int finish_compile(void)
{
    int i, mi, base;
    mi = find_func("main");
    if (funcpc[mi] < 0) {
        seterr("func main not defined");
        errline = 1;
        return -1;
    }
    for (i = 0; i < nfunc; i++) {
        if (funcpc[i] < 0) {
            seterr("undefined func");
            errline = 1;
            return -1;
        }
    }
    base = ncode;
    entrypc = base;
    for (i = 0; i < ninit; i++) {
        int op, arg;
        op = initprog[i * 2];
        arg = initprog[i * 2 + 1];
        if (op == OP_JMP || op == OP_JZ) arg += base;
        if (ncode < MAXCODE) {
            prog[ncode * 2] = op;
            prog[ncode * 2 + 1] = arg;
            ncode++;
        }
    }
    emit(OP_CALL, mi * 16);
    emit(OP_HALT, 0);
    return 0;
}
void reset_compiler(void)
{
    ncode = 0; nfunc = 0; nglob = 0; nloc = 0;
    curdepth = 0; in_init = 0; iota_val = 0;
    ninit = 0; nstr = 0; strpool_used = 0;
    err = 0; errmsg = ""; errline = 1;
    nbreak = 0; ncont = 0; loop_depth = 0;
}
