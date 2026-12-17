/* cc26.c - CC: assign_pend_eq, assign_pend_long */
#include "cc.h"

/* defined in other TUs (or below) */
int is_struct(int t);
int is_unsigned(int t);
int is_long(int t);
int is_float(int t);
int is_wide(int t);
void emit(int b);
void emit_reloc(int sym, int add);
void emit_call_name(char *name);
void restore_e(int *s);
void set_result(int type);
int convert_type(int from, int to);
int is_local_sym(int s);
int ix_ok(int disp, int size);
void emit_ix_byte(int b);
void emit_ix_helper(char *name, int disp);
void emit_ix_helper2(char *name, int d1, int d2);
void gen_rvalue(void);
void gen_store_direct(int s, int off, int type);
int binop_code(int op, int uns);
int trial_parse(int level, int *impure);
void seek_tok(int pos, int line);
int assign_op_to_binop(int op);
int assign_expr(void);
void emit_float_op(int op);

/* assign_expr: plain = to a pending scalar. */
int assign_pend_eq(int lt, int *left)
{
    if (is_local_sym(left[4]) &&
        ix_ok(sym_off[left[4]] + left[8],
            ty_size[lt])) {
        int save_pos;
        int save_line;
        int impure;
        int simple;
        int disp;
        disp = sym_off[left[4]] + left[8];
        save_pos = tok_pos;
        save_line = tok_line;
        simple = trial_parse(-1, &impure);
        if (simple && e_pending &&
            e_isconst && ty_size[lt] == 2 &&
            !is_long(lt)) {
            if (e_const == 0) {
                emit_ix_helper("__ixzero",
                    disp);
            } else {
                emit_call_name("__ixset");
                emit_ix_byte(disp);
                emit_ix_byte(e_const);
                emit_ix_byte((e_const >> 8));
            }
            set_result(lt);
            return e_type;
        }
        if (simple && e_pending &&
            !e_isconst && !e_addr &&
            e_lval && e_bit < 0 &&
            is_local_sym(e_sym) &&
            ty_size[e_type] == ty_size[lt] &&
            is_float(e_type) == is_float(lt) &&
            !is_struct(e_type) &&
            ty_kind[e_type] != TY_ARRAY &&
            ty_kind[e_type] != TY_FUNC &&
            ix_ok(sym_off[e_sym] + e_off,
                ty_size[lt]) &&
            (ty_size[lt] >= 2 ||
            ty_kind[lt] == TY_CHAR)) {
            emit_ix_helper2(
                is_wide(lt) ? "__ixcpyl" :
                ty_size[lt] == 1 ?
                "__ixcpyb" : "__ixcpy",
                disp,
                sym_off[e_sym] + e_off);
            set_result(lt);
            return e_type;
        }
        if (simple && e_pending &&
            !e_isconst && !e_addr &&
            e_lval && e_bit < 0 &&
            !is_local_sym(e_sym) &&
            e_sym >= 0 &&
            ty_size[e_type] == 2 &&
            ty_size[lt] == 2 &&
            ty_kind[e_type] != TY_FUNC &&
            ty_kind[e_type] != TY_ARRAY &&
            !is_struct(e_type)) {
            emit_call_name("__gixcpy");
            emit_reloc(e_sym, e_off);
            emit_ix_byte(disp);
            set_result(lt);
            return e_type;
        }
        seek_tok(save_pos, save_line);
    }
    if (!is_local_sym(left[4]) &&
        left[4] >= 0 && ty_size[lt] == 2) {
        int save_pos;
        int save_line;
        int impure;
        int simple;
        save_pos = tok_pos;
        save_line = tok_line;
        simple = trial_parse(-1, &impure);
        if (simple && e_pending &&
            !e_isconst && !e_addr &&
            e_lval && e_bit < 0 &&
            is_local_sym(e_sym) &&
            ty_size[e_type] == 2 &&
            ty_kind[e_type] != TY_FUNC &&
            ty_kind[e_type] != TY_ARRAY &&
            !is_struct(e_type) &&
            ix_ok(sym_off[e_sym] + e_off,
                2)) {
            emit_call_name("__ixgcpy");
            emit_ix_byte((sym_off[e_sym] +
                e_off));
            emit_reloc(left[4], left[8]);
            set_result(lt);
            return e_type;
        }
        seek_tok(save_pos, save_line);
    }
    assign_expr();
    gen_rvalue();
    convert_type(e_type, lt);
    gen_store_direct(left[4], left[8], lt);
    set_result(lt);
    return e_type;
}

/* assign_pend_comp wide-target path: long or
   float target, or an integer target with a float
   right side (compute in float, convert back).
   The right side is trial-parsed first so its
   type is known before the old value is pushed. */
int assign_pend_long(int op, int lt, int *left)
{
    int save_pos;
    int save_line;
    int impure;
    int rt;
    save_pos = tok_pos;
    save_line = tok_line;
    trial_parse(-1, &impure);
    rt = e_type;
    seek_tok(save_pos, save_line);
    if (is_float(lt) || is_float(rt)) {
        restore_e(left);
        gen_rvalue();
        if (!is_float(lt))
            convert_type(lt, 9);
        emit(0xD5);
        emit(0xE5);
        assign_expr();
        gen_rvalue();
        if (!is_float(e_type))
            convert_type(e_type, 9);
        emit_float_op(assign_op_to_binop(op));
        if (!is_float(lt))
            convert_type(9, lt);
        gen_store_direct(left[4], left[8], lt);
        set_result(lt);
        return e_type;
    }
    /* long compound: push old, lop, direct
       store */
    restore_e(left);
    gen_rvalue();
    emit(0xD5);
    emit(0xE5);
    assign_expr();
    gen_rvalue();
    {
        int bop;
        int rt2;
        int code;
        bop = assign_op_to_binop(op);
        rt2 = e_type;
        code = binop_code(bop, is_unsigned(lt) ||
            is_unsigned(rt2));
        if (is_long(rt2)) {
            emit(0x3E);
            emit(code);
            emit_call_name("__lop");
        } else {
            emit(0x06);
            emit(is_unsigned(rt2) ? 1 : 0);
            emit(0x3E);
            emit(code);
            emit_call_name("__lop_ri");
        }
    }
    gen_store_direct(left[4], left[8], lt);
    set_result(lt);
    return e_type;
}
