/* cc27.c - CC: assign_pend_comp */
#include "cc.h"

/* defined in other TUs (or below) */
int is_ptr(int t);
int is_unsigned(int t);
int is_long(int t);
int is_float(int t);
int decay(int t);
void emit(int b);
void emit_reloc(int sym, int add);
void emit_call_name(char *name);
void next_tok(void);
void save_e(int *s);
void restore_e(int *s);
void set_result(int type);
void emit_add_imm(int v);
int convert_type(int from, int to);
int is_local_sym(int s);
int ix_ok(int disp, int size);
void emit_ix_byte(int b);
void emit_ix_helper3(char *name, int b1, int b2, int b3);
void emit_gix_helper(char *name, int code, int sym, int off, int disp);
void gen_rvalue(void);
int can_load_de(void);
void gen_load_de(void);
void gen_store_direct(int s, int off, int type);
void scale_hl(int size);
void scale_de(int size);
int binop_code(int op, int uns);
void emit_binop_int(int op, int uns);
int trial_parse(int level, int *impure);
void emit_sbc_hl_de(void);
int assign_op_to_binop(int op);
int assign_pend_long(int op, int lt, int *left);
int assign_expr(void);

/* assign_expr: compound assign to a pending
   scalar (op is a TK_xxEQ token). */
int assign_pend_comp(int op, int lt, int *left)
{
    if (is_float(lt))
        return assign_pend_long(op, lt, left);
    if (!is_long(lt)) {
        int save_pos;
        int save_line;
        int impure;
        int simple;
        int right[14];
        int rt;
        save_pos = tok_pos;
        save_line = tok_line;
        simple = trial_parse(-1, &impure);
        rt = decay(e_type);
        save_e(right);
        if (is_float(rt)) {
            pp_pos = save_pos;
            cur_line = save_line;
            next_tok();
            return assign_pend_long(op, lt, left);
        }
        if (simple && can_load_de() &&
            !is_long(rt)) {
            int bop;
            bop = assign_op_to_binop(op);
            if (is_local_sym(left[4]) &&
                ty_size[lt] == 2 &&
                e_pending && !e_isconst &&
                !e_addr && e_lval &&
                e_bit < 0 &&
                ty_kind[e_type] != TY_ARRAY &&
                ty_kind[e_type] != TY_FUNC &&
                is_local_sym(e_sym) &&
                ty_size[rt] == 2 &&
                ix_ok(sym_off[left[4]] +
                    left[8], 2) &&
                ix_ok(sym_off[e_sym] + e_off,
                    2) &&
                !(is_ptr(lt) &&
                ty_size[ty_base[lt]] > 1)) {
                emit_ix_helper3("__ixeq",
                    binop_code(bop,
                        is_unsigned(lt) ||
                        is_unsigned(rt)),
                    sym_off[left[4]] + left[8],
                    sym_off[e_sym] + e_off);
                set_result(lt);
                return e_type;
            }
            if (is_local_sym(left[4]) &&
                ty_size[lt] == 2 &&
                ix_ok(sym_off[left[4]] +
                    left[8], 2) &&
                e_pending && e_isconst &&
                !(is_ptr(lt) &&
                bop != '+' && bop != '-')) {
                int v;
                v = e_const;
                if (is_ptr(lt))
                    v *= ty_size[ty_base[lt]];
                emit_call_name("__ixeqimm");
                emit_ix_byte(binop_code(bop,
                    is_unsigned(lt) ||
                    is_unsigned(rt)));
                emit_ix_byte((sym_off[left[4]] +
                    left[8]));
                emit_ix_byte(v);
                emit_ix_byte((v >> 8));
                set_result(lt);
                return e_type;
            }
            if (is_local_sym(left[4]) &&
                ty_size[lt] == 2 &&
                ix_ok(sym_off[left[4]] +
                    left[8], 2) &&
                e_pending && !e_isconst &&
                !e_addr && e_lval &&
                e_bit < 0 &&
                !is_local_sym(e_sym) &&
                e_sym >= 0 &&
                ty_size[rt] == 2 &&
                ty_kind[e_type] != TY_FUNC &&
                ty_kind[e_type] != TY_ARRAY &&
                sym_kind[e_sym] == SY_GLOBAL &&
                !(is_ptr(lt) &&
                ty_size[ty_base[lt]] > 1)) {
                emit_call_name("__ixgeq");
                emit_ix_byte(binop_code(bop,
                    is_unsigned(lt) ||
                    is_unsigned(rt)));
                emit_ix_byte((sym_off[left[4]] +
                    left[8]));
                emit_reloc(e_sym, e_off);
                set_result(lt);
                return e_type;
            }
            if (!is_local_sym(left[4]) &&
                left[4] >= 0 &&
                ty_size[lt] == 2 &&
                e_pending && !e_isconst &&
                !e_addr && e_lval &&
                e_bit < 0 &&
                ty_kind[e_type] != TY_ARRAY &&
                ty_kind[e_type] != TY_FUNC &&
                is_local_sym(e_sym) &&
                ty_size[rt] == 2 &&
                ix_ok(sym_off[e_sym] + e_off,
                    2) &&
                !(is_ptr(lt) &&
                ty_size[ty_base[lt]] > 1)) {
                emit_gix_helper("__gixeq",
                    binop_code(bop,
                        is_unsigned(lt) ||
                        is_unsigned(rt)),
                    left[4], left[8],
                    sym_off[e_sym] + e_off);
                set_result(lt);
                return e_type;
            }
            restore_e(left);
            gen_rvalue();
            restore_e(right);
            if (is_ptr(lt) &&
                (bop == '+' || bop == '-')) {
                if (e_pending && e_isconst) {
                    emit_add_imm(
                        (bop == '+' ? e_const :
                        -e_const) *
                        ty_size[ty_base[lt]]);
                } else {
                    gen_load_de();
                    scale_de(
                        ty_size[ty_base[lt]]);
                    if (bop == '+') {
                        emit(0x19);
                    } else {
                        emit_sbc_hl_de();
                    }
                }
            } else if (e_pending && e_isconst &&
                (bop == '+' || bop == '-')) {
                emit_add_imm(bop == '+' ?
                    e_const : -e_const);
            } else {
                gen_load_de();
                emit_binop_int(bop,
                    is_unsigned(lt) ||
                    is_unsigned(rt));
            }
            convert_type(is_ptr(lt) ? lt :
                (is_unsigned(lt) ||
                is_unsigned(rt) ? 7 : 3), lt);
            gen_store_direct(left[4], left[8],
                lt);
            set_result(lt);
            return e_type;
        }
        /* push old value, parse right for real */
        restore_e(left);
        gen_rvalue();
        emit(0xE5);
        pp_pos = save_pos;
        cur_line = save_line;
        next_tok();
        assign_expr();
        gen_rvalue();
        {
            int bop;
            int rt2;
            bop = assign_op_to_binop(op);
            rt2 = e_type;
            if (is_ptr(lt) &&
                (bop == '+' || bop == '-')) {
                scale_hl(ty_size[ty_base[lt]]);
                emit(0xEB);
                emit(0xE1);
                if (bop == '+') {
                    emit(0x19);
                } else {
                    emit_sbc_hl_de();
                }
            } else if (is_long(rt2)) {
                int code;
                code = binop_code(bop,
                    is_unsigned(lt) ||
                    is_unsigned(rt2));
                emit(0x06);
                emit(is_unsigned(lt) ? 1 : 0);
                emit(0x3E);
                emit(code);
                emit_call_name("__lop_i");
            } else {
                emit(0xEB);
                emit(0xE1);
                emit_binop_int(bop,
                    is_unsigned(lt) ||
                    is_unsigned(rt2));
            }
            convert_type(is_long(rt2) ? 4 : 3,
                lt);
        }
        gen_store_direct(left[4], left[8], lt);
        set_result(lt);
        return e_type;
    }
    return assign_pend_long(op, lt, left);
}

