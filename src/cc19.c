/* cc19.c - CC: binop_code, emit_binop_int, is_compare, parse_level, ,
   trial_parse */
#include "cc.h"

/* defined in other TUs (or below) */
void emit(int b);
void emit_call_name(char *name);
int unary_expr(void);
void emit_sbc_hl_de(void);
int bin_expr(int level);
int assign_expr(void);

/* binary operators */
int binop_code(int op, int uns)
{
    int code;
    code = 0;
    if (op == '+') code = 0;
    else if (op == '-') code = 1;
    else if (op == '*') code = 2;
    else if (op == '/') code = 3;
    else if (op == '%') code = 4;
    else if (op == TK_EQ) code = 5;
    else if (op == TK_NE) code = 6;
    else if (op == '<') code = 7;
    else if (op == TK_LE) code = 8;
    else if (op == '>') code = 9;
    else if (op == TK_GE) code = 10;
    else if (op == TK_SHL) code = 11;
    else if (op == TK_SHR) code = 12;
    else if (op == '&') code = 13;
    else if (op == '|') code = 14;
    else if (op == '^') code = 15;
    if (uns && (code == 3 || code == 4 || code == 7 ||
        code == 8 || code == 9 || code == 10 ||
        code == 12))
        code += 16;
    return code;
}

void emit_binop_int(int op, int uns)
{
    /* HL = left, DE = right */
    if (op == '+') {
        emit(0x19);
    } else if (op == '-') {
        emit_sbc_hl_de();
    } else if (op == '*') {
        emit_call_name("__mul");
    } else if (op == '/') {
        emit_call_name(uns ? "__udiv" : "__div");
    } else if (op == '%') {
        emit_call_name(uns ? "__umod" : "__mod");
    } else if (op == TK_SHL) {
        emit_call_name("__shl");
    } else if (op == TK_SHR) {
        emit_call_name(uns ? "__ushr" : "__shr");
    } else if (op == '&') {
        emit_call_name("__and");
    } else if (op == '|') {
        emit_call_name("__or");
    } else if (op == '^') {
        emit_call_name("__xor");
    } else if (op == TK_EQ) {
        emit_call_name("__eq");
    } else if (op == TK_NE) {
        emit_call_name("__ne");
    } else if (op == '<') {
        emit_call_name(uns ? "__ult" : "__lt");
    } else if (op == TK_LE) {
        emit_call_name(uns ? "__ule" : "__le");
    } else if (op == '>') {
        emit_call_name(uns ? "__ugt" : "__gt");
    } else if (op == TK_GE) {
        emit_call_name(uns ? "__uge" : "__ge");
    }
}

int is_compare(int op)
{
    return op == TK_EQ || op == TK_NE || op == '<' ||
        op == '>' || op == TK_LE || op == TK_GE;
}

void parse_level(int level)
{
    if (level == 0) unary_expr();
    else if (level >= 1 && level <= 8) bin_expr(level);
    else assign_expr();
}

/* Parse the right operand with code generation off
   to see whether it is a simple primary / constant
   (then it can be loaded straight into DE) and
   whether it is pure (then it may be evaluated
   before a pending left operand). Tokens are left
   consumed past the operand; the caller either uses
   the trial result or rescans from a saved position.
   Errors are suppressed: a rescan reports them. */
int trial_parse(int level, int *impure)
{
    int save_impure;
    int save_suppress;
    save_impure = e_impure;
    save_suppress = err_suppress;
    gen_off++;
    err_suppress = 1;
    parse_level(level);
    gen_off--;
    err_suppress = save_suppress;
    *impure = e_impure != save_impure;
    e_impure = save_impure;
    return e_simple;
}

