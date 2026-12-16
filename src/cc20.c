/* cc20.c - CC: fold_const, seek_tok, emit_sbc_hl_de, binop_uns, ,
   binop_tail */
#include "cc.h"

/* defined in other TUs (or below) */
int is_ptr(int t);
int is_intkind(int t);
int is_unsigned(int t);
void emit(int b);
void emit_call_name(char *name);
void next_tok(void);
void set_result(int type);
void emit_ld_de_imm(int v);
int const_truncate(int v, int t);
void emit_binop_int(int op, int uns);
int is_compare(int op);

int fold_const(int op, int lt, int rt, int a, int b,
    int *result, int *rtype)
{
    int uns;
    int v;
    uns = is_unsigned(lt) || is_unsigned(rt);
    if (is_ptr(lt) && is_intkind(rt) &&
        (op == '+' || op == '-')) {
        v = op == '+' ?
            a + b * ty_size[ty_base[lt]] :
            a - b * ty_size[ty_base[lt]];
        *rtype = lt;
        *result = const_truncate(v, 3);
        return 1;
    }
    if (is_intkind(lt) && is_ptr(rt) && op == '+') {
        *rtype = rt;
        *result = const_truncate(
            a * ty_size[ty_base[rt]] + b, 3);
        return 1;
    }
    if (!is_intkind(lt) || !is_intkind(rt))
        return 0;
    a = const_truncate(a, uns ? 7 : 3);
    b = const_truncate(b, uns ? 7 : 3);
    if (op == '+') v = a + b;
    else if (op == '-') v = a - b;
    else if (op == '*') v = a * b;
    else if (op == '/') {
        if (b == 0) return 0;
        v = a / b;
    } else if (op == '%') {
        if (b == 0) return 0;
        v = a % b;
    } else if (op == TK_SHL) v = a << (b & 15);
    else if (op == TK_SHR) v = a >> (b & 15);
    else if (op == '&') v = a & b;
    else if (op == '|') v = a | b;
    else if (op == '^') v = a ^ b;
    else if (op == TK_EQ) v = a == b;
    else if (op == TK_NE) v = a != b;
    else if (op == '<') v = a < b;
    else if (op == TK_LE) v = a <= b;
    else if (op == '>') v = a > b;
    else if (op == TK_GE) v = a >= b;
    else return 0;
    *rtype = is_compare(op) ? 3 : (uns ? 7 : 3);
    *result = const_truncate(v, *rtype);
    return 1;
}

void seek_tok(int pos, int line)
{
    pp_pos = pos;
    cur_line = line;
    next_tok();
}

void emit_sbc_hl_de(void)
{
    emit(0xB7);
    emit(0xED);
    emit(0x52);
}

int binop_uns(int lt, int rt)
{
    return is_unsigned(lt) || is_unsigned(rt) ||
        is_ptr(lt) || is_ptr(rt);
}

/* HL = left, DE = right (already scaled for pointer
   arithmetic); emit the operation and set result */
int binop_tail(int op, int lt, int rt, int uns)
{
    if (is_ptr(lt) && is_intkind(rt) &&
        (op == '+' || op == '-')) {
        if (op == '+')
            emit(0x19);
        else
            emit_sbc_hl_de();
        set_result(lt);
        return e_type;
    }
    if (is_intkind(lt) && is_ptr(rt) && op == '+') {
        emit(0x19);
        set_result(rt);
        return e_type;
    }
    if (is_ptr(lt) && is_ptr(rt) && op == '-') {
        emit_sbc_hl_de();
        if (ty_size[ty_base[lt]] > 1) {
            emit_ld_de_imm(ty_size[ty_base[lt]]);
            emit_call_name("__div");
        }
        set_result(3);
        return e_type;
    }
    emit_binop_int(op, uns);
    set_result(is_compare(op) ? 3 :
        (is_ptr(lt) ? lt : (uns ? 7 : 3)));
    return e_type;
}

