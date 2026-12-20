/* cc16.c - CC: gen_incdec_discard, postfix_subscript */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int ptr_type(int base);
int is_ptr(int t);
int is_struct(int t);
int is_long(int t);
int is_float(int t);
int decay(int t);
void emit(int b);
void emit_reloc(int sym, int add);
void expect(int t, char *msg);
void save_e(int *s);
void restore_e(int *s);
void set_result(int type);
void emit_add_imm(int v);
int is_local_sym(int s);
int ix_ok(int disp, int size);
void emit_ix_helper(char *name, int disp);
void emit_ix_inc_inline(int disp);
void gen_sym_addr(int s);
void gen_rvalue(void);
void gen_store_direct(int s, int off, int type);
void scale_hl(int size);
void emit_incdec_long(int delta);
void emit_incdec_float(int delta);
int convert_type(int from, int to);
int expr(void);

/* ++/-- whose value is discarded: update memory
   directly where that is shorter */
void gen_incdec_discard(int delta, int step, int lt)
{
    int s;
    int off;
    s = e_sym;
    off = e_off;
    if (is_local_sym(s) && step == 1 &&
        ix_ok(sym_off[s] + off, ty_size[lt])) {
        int disp;
        disp = sym_off[s] + off;
        if (ty_size[lt] == 1) {
            emit(0xDD);
            emit(delta > 0 ? 0x34 : 0x35);
            emit(disp & 255);
            return;
        }
        if (ty_size[lt] == 2) {
            if (opt_level >= 2 && delta > 0)
                emit_ix_inc_inline(disp);
            else
                emit_ix_helper(delta > 0 ?
                    "__ixinc" : "__ixdec", disp);
            return;
        }
    }
    if (!is_local_sym(s) && step == 1 &&
        ty_size[lt] == 1) {
        emit(0x3A);
        emit_reloc(s, off);
        emit(delta > 0 ? 0x3C : 0x3D);
        emit(0x32);
        emit_reloc(s, off);
        return;
    }
    if (!is_local_sym(s) && step == 1 &&
        ty_size[lt] == 2) {
        emit(0x2A);
        emit_reloc(s, off);
        emit(delta > 0 ? 0x23 : 0x2B);
        emit(0x22);
        emit_reloc(s, off);
        return;
    }
    gen_rvalue();
    if (is_float(lt))
        emit_incdec_float(delta);
    else if (is_long(lt))
        emit_incdec_long(delta);
    else
        emit_add_imm(delta * step);
    gen_store_direct(s, off, lt);
}

/* postfix_expr subscript case ([ already
   accepted); returns to the postfix loop. */
void postfix_subscript(void)
{
    int base[14];
    int bt;
    int elem;
    save_e(base);
    bt = decay(e_type);
    if (!is_ptr(bt)) {
        error("subscript of non-pointer");
        bt = ptr_type(3);
    }
    elem = ty_base[bt];
    if (!e_pending) {
        gen_rvalue();
        emit(0xE5);
        expr();
        expect(']', "expected ]");
        gen_rvalue();
        if (is_float(e_type))
            convert_type(e_type, 3);
        scale_hl(ty_size[elem]);
        emit(0xD1);
        emit(0x19);
    } else {
        int force_general;
        expr();
        expect(']', "expected ]");
        force_general = 0;
        if (is_float(e_type)) {
            /* a float index converts to int, then
               takes the general address path */
            gen_rvalue();
            convert_type(e_type, 3);
            force_general = 1;
        }
        if (!force_general && e_pending && e_isconst) {
            int idx;
            idx = e_const;
            restore_e(base);
            if (ty_kind[e_type] == TY_ARRAY) {
                e_off += idx * ty_size[elem];
                e_type = elem;
                e_lval = 1;
                e_addr = 0;
                e_bit = -1;
                e_simple = 1;
                return;
            }
            gen_rvalue();
            emit_add_imm(idx * ty_size[elem]);
        } else if (!force_general &&
            ty_kind[base[0]] == TY_ARRAY &&
            ty_size[elem] <= 2 &&
            !is_struct(elem) &&
            (!is_local_sym(base[4]) ||
            ix_ok(sym_off[base[4]] + base[8],
                1))) {
            if (e_pending && !e_isconst &&
                !e_addr && e_lval &&
                e_bit < 0 &&
                is_local_sym(e_sym) &&
                ty_size[e_type] == 2 &&
                ix_ok(sym_off[e_sym] + e_off,
                    2) && base[8] >= 0) {
                int idx_disp;
                idx_disp = sym_off[e_sym] +
                    e_off;
                set_result(elem);
                e_lval = 1;
                e_sub_sym = base[4] + 1000;
                e_sub_off = base[8] * 256 +
                    idx_disp + 128;
                return;
            }
            gen_rvalue();
            set_result(elem);
            e_lval = 1;
            e_sub_sym = base[4];
            e_sub_off = base[8];
            return;
        } else if (!force_general && is_ptr(base[0]) &&
            ty_size[elem] <= 2 &&
            !is_struct(elem) && base[6] && base[9] &&
            !base[7]) {
            int i;
            int idx_disp;
            idx_disp = -999;
            if (e_pending && !e_isconst &&
                !e_addr && e_lval &&
                e_bit < 0 &&
                is_local_sym(e_sym) &&
                ty_size[e_type] == 2 &&
                ix_ok(sym_off[e_sym] + e_off,
                    2) &&
                is_local_sym(base[4]) &&
                ix_ok(sym_off[base[4]] +
                    base[8], 2))
                idx_disp = sym_off[e_sym] +
                    e_off;
            if (idx_disp == -999)
                gen_rvalue();
            i = 0;
            while (i < 14) {
                sub_base[i] = base[i];
                i++;
            }
            set_result(elem);
            e_lval = 1;
            if (idx_disp != -999) {
                sub_base[13] = idx_disp;
                e_sub_sym = -5;
            } else {
                e_sub_sym = -2;
            }
            return;
        } else {
            gen_rvalue();
            scale_hl(ty_size[elem]);
            if (ty_kind[base[0]] == TY_ARRAY &&
                !is_local_sym(base[4])) {
                emit(0x11);
                emit_reloc(base[4], base[8]);
                emit(0x19);
            } else if (ty_kind[base[0]] ==
                TY_ARRAY) {
                emit(0xE5);
                gen_sym_addr(base[4]);
                emit_add_imm(base[8]);
                emit(0xD1);
                emit(0x19);
            } else {
                emit(0xE5);
                restore_e(base);
                gen_rvalue();
                emit(0xD1);
                emit(0x19);
            }
        }
    }
    set_result(elem);
    e_lval = 1;
    return;
}

