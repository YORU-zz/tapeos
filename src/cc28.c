/* cc28.c - CC: assign_general, assign_expr, expr, parse_discard_expr */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int is_ptr(int t);
int is_struct(int t);
int is_unsigned(int t);
int is_long(int t);
int is_float(int t);
int is_wide(int t);
void emit(int b);
void emit16(int v);
void emit_call_name(char *name);
void next_tok(void);
int accept(int t);
void save_e(int *s);
void restore_e(int *s);
void set_result(int type);
int convert_type(int from, int to);
void gen_addr_pending(void);
void gen_rvalue(void);
void gen_store_from_stack(int type);
void scale_hl(int size);
int binop_code(int op, int uns);
void emit_binop_int(int op, int uns);
void seek_tok(int pos, int line);
void emit_sbc_hl_de(void);
int logic_expr(int op);
int assign_op_to_binop(int op);
int assign_probe(void);
int assign_subscript(int op, int lt, int *left);
int assign_pend_eq(int lt, int *left);
int assign_pend_comp(int op, int lt, int *left);
int assign_expr(void);
void emit_float_op(int op);
int trial_parse(int level, int *impure);

/* assign_expr general path: address on stack. */
int assign_general(int op, int lt, int lbit)
{
    int rt_trial;
    rt_trial = 3;
    if (op != '=') {
        /* trial-parse the right side so a float
           right side is known before the old value
           is pushed (it must convert to float) */
        int left_save[14];
        int sub_save[14];
        int save_pos;
        int save_line;
        int impure;
        int i;
        save_e(left_save);
        i = 0;
        while (i < 14) {
            sub_save[i] = sub_base[i];
            i++;
        }
        save_pos = tok_pos;
        save_line = tok_line;
        trial_parse(-1, &impure);
        rt_trial = e_type;
        seek_tok(save_pos, save_line);
        restore_e(left_save);
        i = 0;
        while (i < 14) {
            sub_base[i] = sub_save[i];
            i++;
        }
    }
    /* general path: address on stack */
    gen_addr_pending();
    emit(0xE5);
    if (op != '=') {
        e_lval = 1;
        e_bit = lbit;
        gen_rvalue();
        if (is_float(lt) || is_float(rt_trial)) {
            if (!is_float(lt))
                convert_type(lt, 9);
            emit(0xD5);
            emit(0xE5);
        } else if (is_long(lt)) {
            emit(0xD5);
            emit(0xE5);
        } else {
            emit(0xE5);
        }
    }
    assign_expr();
    gen_rvalue();
    if (op == '=') {
        if (is_struct(lt)) {
            emit(0xD1);
            emit(0x01);
            emit16(ty_size[lt]);
            emit_call_name("__memcpy");
        } else {
            convert_type(e_type, lt);
            e_bit = lbit;
            gen_store_from_stack(lt);
        }
    } else {
        int bop;
        int rt;
        rt = e_type;
        bop = assign_op_to_binop(op);
        if (is_float(lt) || is_float(rt)) {
            if (!is_float(rt))
                convert_type(rt, 9);
            emit_float_op(bop);
            if (!is_float(lt))
                convert_type(9, lt);
            e_bit = lbit;
            gen_store_from_stack(lt);
            set_result(lt);
            return e_type;
        }
        if (is_ptr(lt) && (bop == '+' || bop == '-')) {
            scale_hl(ty_size[ty_base[lt]]);
            emit(0xEB);
            emit(0xE1);
            if (bop == '+') {
                emit(0x19);
            } else {
                emit_sbc_hl_de();
            }
        } else if (is_long(lt) || is_long(rt)) {
            int code;
            int uns;
            uns = is_unsigned(lt) || is_unsigned(rt);
            code = binop_code(bop, uns);
            if (is_long(lt) && is_long(rt)) {
                emit(0x3E);
                emit(code);
                emit_call_name("__lop");
            } else if (is_long(lt)) {
                emit(0x06);
                emit(is_unsigned(rt) ? 1 : 0);
                emit(0x3E);
                emit(code);
                emit_call_name("__lop_ri");
            } else {
                emit(0x06);
                emit(is_unsigned(lt) ? 1 : 0);
                emit(0x3E);
                emit(code);
                emit_call_name("__lop_i");
            }
        } else {
            emit(0xEB);
            emit(0xE1);
            emit_binop_int(bop,
                is_unsigned(lt) || is_unsigned(rt));
        }
        convert_type(is_long(lt) || is_long(rt) ?
            4 : 3, lt);
        e_bit = lbit;
        gen_store_from_stack(lt);
    }
    set_result(lt);
    return e_type;
}

int assign_expr(void)
{
    if (assign_probe())
        return e_type;
    logic_expr(TK_OR);
    if (tok == '=' || tok == TK_ADDEQ ||
        tok == TK_SUBEQ || tok == TK_MULEQ ||
        tok == TK_DIVEQ || tok == TK_MODEQ ||
        tok == TK_ANDEQ || tok == TK_OREQ ||
        tok == TK_XOREQ || tok == TK_SHLEQ ||
        tok == TK_SHREQ) {
        int op;
        int lt;
        int lbit;
        int left[14];
        op = tok;
        next_tok();
        e_impure++;
        if (!e_lval)
            error("assignment to non-lvalue");
        lt = e_type;
        lbit = e_bit;
        save_e(left);
        if (assign_subscript(op, lt, left) >= 0)
            return e_type;
        if (e_pending && lbit < 0 && !is_struct(lt) &&
            ty_kind[lt] != TY_ARRAY &&
            ty_kind[lt] != TY_FUNC) {
            if (op == '=')
                return assign_pend_eq(lt, left);
            return assign_pend_comp(op, lt, left);
        }
        return assign_general(op, lt, lbit);
    }
    return e_type;
}

int expr(void)
{
    assign_expr();
    while (accept(',')) {
        assign_expr();
    }
    return e_type;
}

/* expression whose value is discarded (statement,
   for-step): a top-level ++/-- updates memory
   directly instead of preserving the old value */
void parse_discard_expr(void)
{
    int start;
    int end;
    int line;
    start = tok_pos;
    line = tok_line;
    {
        int save_suppress;
        save_suppress = err_suppress;
        gen_off++;
        err_suppress = 1;
        expr();
        gen_off--;
        err_suppress = save_suppress;
    }
    end = tok_pos;
    seek_tok(start, line);
    if (inc_start == start && inc_end == end) {
        discard_start = start;
        discard_end = end;
        e_discard = 1;
        expr();
        e_discard = 0;
    } else {
        expr();
    }
}

