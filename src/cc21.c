/* cc21.c - CC: binary_simple */
#include "cc.h"

/* defined in other TUs (or below) */
int is_ptr(int t);
int is_intkind(int t);
void restore_e(int *s);
void set_result(int type);
void emit_add_imm(int v);
int is_local_sym(int s);
int ix_ok(int disp, int size);
void emit_ix_helper3(char *name, int b1, int b2, int b3);
void emit_ixg_helper(char *name, int code, int disp, int sym, int off);
void gen_rvalue(void);
void gen_load_de(void);
void scale_hl(int size);
void scale_de(int size);
int binop_code(int op, int uns);
int is_compare(int op);
int fold_const(int op, int lt, int rt, int a, int b, int *result, int *rtype);
int binop_tail(int op, int lt, int rt, int uns);

/* do_binary simple path: right operand loads
   straight into DE. */
int binary_simple(int op, int lt, int rt, int uns, int *left, int *right)
{
    /* right operand loads straight into DE;
       tokens are already past it */
    if (left[6] && left[2] && e_pending &&
        e_isconst) {
        int v;
        int rtype;
        if (fold_const(op, lt, rt, left[3],
            e_const, &v, &rtype)) {
            set_result(rtype);
            e_pending = 1;
            e_isconst = 1;
            e_const = v;
            e_simple = 1;
            return e_type;
        }
    }
    if (left[6] && !left[2] && !left[7] &&
        left[1] && left[5] < 0 &&
        is_local_sym(left[4]) &&
        ty_size[lt] == 2 &&
        ty_kind[left[0]] != TY_ARRAY &&
        ty_kind[left[0]] != TY_FUNC &&
        e_pending && !e_isconst && !e_addr &&
        e_lval && e_bit < 0 &&
        ty_kind[e_type] != TY_ARRAY &&
        ty_kind[e_type] != TY_FUNC &&
        is_local_sym(e_sym) &&
        ty_size[rt] == 2 &&
        ix_ok(sym_off[left[4]] + left[8], 2) &&
        ix_ok(sym_off[e_sym] + e_off, 2) &&
        !(is_ptr(lt) && is_ptr(rt) &&
        ty_size[ty_base[lt]] > 1) &&
        !(is_ptr(lt) && is_intkind(rt) &&
        ty_size[ty_base[lt]] > 1) &&
        !(is_intkind(lt) && is_ptr(rt) &&
        ty_size[ty_base[rt]] > 1)) {
        emit_ix_helper3("__ixbin",
            binop_code(op, uns),
            sym_off[left[4]] + left[8],
            sym_off[e_sym] + e_off);
        set_result(is_compare(op) ? 3 :
            (is_ptr(lt) ? lt :
            is_ptr(rt) ? rt : (uns ? 7 : 3)));
        return e_type;
    }
    if (left[6] && !left[2] && !left[7] &&
        left[1] && left[5] < 0 &&
        is_local_sym(left[4]) &&
        ty_size[lt] == 2 &&
        ty_kind[left[0]] != TY_ARRAY &&
        ty_kind[left[0]] != TY_FUNC &&
        e_pending && !e_isconst && !e_addr &&
        e_lval && e_bit < 0 &&
        !is_local_sym(e_sym) && e_sym >= 0 &&
        ty_size[rt] == 2 &&
        ty_kind[e_type] != TY_FUNC &&
        ty_kind[e_type] != TY_ARRAY &&
        sym_kind[e_sym] == SY_GLOBAL &&
        ix_ok(sym_off[left[4]] + left[8], 2) &&
        !(is_ptr(lt) && is_intkind(rt) &&
        ty_size[ty_base[lt]] > 1) &&
        !(is_ptr(lt) && is_ptr(rt) &&
        ty_size[ty_base[lt]] > 1)) {
        emit_ixg_helper("__ixgbin",
            binop_code(op, uns),
            sym_off[left[4]] + left[8],
            e_sym, e_off);
        set_result(is_compare(op) ? 3 :
            (is_ptr(lt) ? lt : (uns ? 7 : 3)));
        return e_type;
    }
    restore_e(left);
    gen_rvalue();
    restore_e(right);
    if (is_ptr(lt) && is_intkind(rt) &&
        (op == '+' || op == '-')) {
        if (e_pending && e_isconst) {
            emit_add_imm((op == '+' ? e_const :
                -e_const) * ty_size[ty_base[lt]]);
            set_result(lt);
            return e_type;
        }
        gen_load_de();
        scale_de(ty_size[ty_base[lt]]);
        return binop_tail(op, lt, rt, uns);
    }
    if (is_intkind(lt) && is_ptr(rt) &&
        op == '+')
        scale_hl(ty_size[ty_base[rt]]);
    if (e_pending && e_isconst &&
        (op == '+' || op == '-')) {
        emit_add_imm(op == '+' ? e_const :
            -e_const);
        set_result(is_ptr(lt) ? lt :
            (uns ? 7 : 3));
        return e_type;
    }
    gen_load_de();
    return binop_tail(op, lt, rt, uns);
}

