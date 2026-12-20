/* cc14.c - CC: gen_addr_pending, gen_rvalue, can_load_de, gen_load_de, ,
   gen_store_direct, gen_store_from_stack */
#include "cc.h"

/* defined in other TUs (or below) */
int ptr_type(int base);
int is_struct(int t);
int is_float(int t);
int is_wide(int t);
void emit(int b);
void emit16(int v);
void emit_reloc(int sym, int add);
void emit_call_name(char *name);
void restore_e(int *s);
void set_result(int type);
void emit_ld_hl_imm(int v);
void emit_ld_de_imm(int v);
void emit_add_imm(int v);
void gen_load(int type);
int is_local_sym(int s);
int ix_ok(int disp, int size);
void emit_ix_byte(int b);
void emit_ix_helper(char *name, int disp);
void emit_ix_helper2(char *name, int d1, int d2);
void emit_ix_load(int type, int disp, int de_reg);
void emit_ix_store_inline(int disp);
void emit_global_load(int s, int type, int off, int de_reg);
void gen_sym_addr(int s);
void gen_rvalue(void);
void gen_load_de(void);
void scale_hl(int size);

/* materialize a pending address (or constant) in HL */
void gen_addr_pending(void)
{
    if (e_sub_sym >= 1000) {
        emit_ix_helper("__ixld",
            e_sub_off % 256 - 128);
        e_sub_sym -= 1000;
        e_sub_off = e_sub_off / 256;
    }
    if (e_sub_sym == -5) {
        emit_ix_helper("__ixld", sub_base[13]);
        e_sub_sym = -2;
    }
    if (e_sub_sym >= 0) {
        scale_hl(ty_size[e_type]);
        if (is_local_sym(e_sub_sym)) {
            emit(0xE5);
            gen_sym_addr(e_sub_sym);
            emit_add_imm(e_sub_off);
            emit(0xD1);
            emit(0x19);
        } else {
            emit(0x11);
            emit_reloc(e_sub_sym, e_sub_off);
            emit(0x19);
        }
        e_sub_sym = -1;
        return;
    }
    if (e_sub_sym == -2) {
        int t;
        t = e_type;
        scale_hl(ty_size[t]);
        emit(0xE5);
        restore_e(sub_base);
        gen_rvalue();
        emit(0xD1);
        emit(0x19);
        e_type = t;
        e_lval = 1;
        e_pending = 0;
        e_simple = 0;
        e_sub_sym = -1;
        return;
    }
    if (!e_pending)
        return;
    if (e_sym >= 0) {
        if (is_local_sym(e_sym)) {
            gen_sym_addr(e_sym);
            emit_add_imm(e_off);
        } else {
            emit(0x21);
            emit_reloc(e_sym, e_off);
        }
    } else {
        emit_ld_hl_imm(e_const);
    }
    e_pending = 0;
    e_simple = 0;
}

void gen_rvalue(void)
{
    if (e_sub_sym >= 1000) {
        int t;
        int base_sym;
        int base_off;
        int idx_disp;
        t = e_type;
        base_sym = e_sub_sym - 1000;
        base_off = e_sub_off / 256;
        idx_disp = e_sub_off % 256 - 128;
        if (is_local_sym(base_sym)) {
            emit_ix_helper2(
                ty_kind[t] == TY_CHAR ?
                "__ixixagetb" :
                ty_kind[t] == TY_UCHAR ?
                "__ixixagetu" : "__ixixagetw",
                sym_off[base_sym] + base_off,
                idx_disp);
        } else {
            emit_call_name(
                ty_kind[t] == TY_CHAR ?
                "__ixgagetb" :
                ty_kind[t] == TY_UCHAR ?
                "__ixgagetu" : "__ixgagetw");
            emit_ix_byte(idx_disp);
            emit_reloc(base_sym, base_off);
        }
        set_result(t);
        return;
    }
    if (e_sub_sym == -5) {
        int t;
        t = e_type;
        emit_ix_helper2(
            ty_kind[t] == TY_CHAR ? "__ixpagetb" :
            ty_kind[t] == TY_UCHAR ? "__ixpagetu" :
            "__ixpagetw",
            sub_base[13],
            sym_off[sub_base[4]] + sub_base[8]);
        set_result(t);
        return;
    }
    if (e_sub_sym >= 0) {
        int t;
        t = e_type;
        if (is_local_sym(e_sub_sym)) {
            emit_ix_helper(
                ty_kind[t] == TY_CHAR ? "__ixagetb" :
                ty_kind[t] == TY_UCHAR ? "__ixagetu" :
                "__ixagetw",
                sym_off[e_sub_sym] + e_sub_off);
        } else {
            emit(0x11);
            emit_reloc(e_sub_sym, e_sub_off);
            if (ty_kind[t] == TY_CHAR)
                emit_call_name("__agetb");
            else if (ty_kind[t] == TY_UCHAR)
                emit_call_name("__agetu");
            else
                emit_call_name("__agetw");
        }
        set_result(t);
        return;
    }
    if (e_sub_sym == -2) {
        int t;
        t = e_type;
        restore_e(sub_base);
        gen_load_de();
        if (ty_kind[t] == TY_CHAR)
            emit_call_name("__agetb");
        else if (ty_kind[t] == TY_UCHAR)
            emit_call_name("__agetu");
        else
            emit_call_name("__agetw");
        set_result(t);
        return;
    }
    if (e_pending) {
        if (e_isconst) {
            int t;
            t = e_type;
            emit_ld_hl_imm(e_const);
            if (is_wide(t))
                emit_ld_de_imm(e_const_hi);
            if (is_float(t)) {
                /* literal constructor call (MATHLIB.A):
                   normal C frame, bits as the argument */
                emit(0xD5);
                emit(0xE5);
                emit_call_name("__fconst");
                emit(0xC1);
                emit(0xC1);
            }
            set_result(t);
            return;
        }
        if (e_bit >= 0) {
            gen_addr_pending();
            emit_ld_de_imm(e_bit);
            emit_call_name("__bf_get");
            set_result(e_type);
            return;
        }
        if (ty_kind[e_type] == TY_ARRAY) {
            int t;
            t = ptr_type(ty_base[e_type]);
            gen_addr_pending();
            set_result(t);
            return;
        }
        if (ty_kind[e_type] == TY_FUNC) {
            int t;
            t = ptr_type(e_type);
            gen_addr_pending();
            set_result(t);
            return;
        }
        if (is_struct(e_type) || e_addr) {
            int t;
            t = e_type;
            gen_addr_pending();
            set_result(t);
            return;
        }
        /* pending scalar value */
        if (is_local_sym(e_sym) &&
            ix_ok(sym_off[e_sym] + e_off,
                ty_size[e_type])) {
            int t;
            t = e_type;
            emit_ix_load(t, sym_off[e_sym] + e_off, 0);
            set_result(t);
            return;
        }
        if (!is_local_sym(e_sym) && e_sym >= 0) {
            int t;
            t = e_type;
            emit_global_load(e_sym, t, e_off, 0);
            set_result(t);
            return;
        }
        gen_addr_pending();
        gen_load(e_type);
        set_result(e_type);
        return;
    }
    if (!e_lval)
        return;
    if (ty_kind[e_type] == TY_ARRAY) {
        e_type = ptr_type(ty_base[e_type]);
        e_lval = 0;
        e_simple = 0;
        return;
    }
    if (ty_kind[e_type] == TY_FUNC) {
        e_type = ptr_type(e_type);
        e_lval = 0;
        e_simple = 0;
        return;
    }
    if (is_struct(e_type)) {
        e_lval = 0;
        e_simple = 0;
        return;
    }
    if (e_bit >= 0) {
        emit_ld_de_imm(e_bit);
        emit_call_name("__bf_get");
        set_result(e_type);
        return;
    }
    gen_load(e_type);
    set_result(e_type);
}

/* can the pending/simple right operand be loaded
   into DE without clobbering HL? */
int can_load_de(void)
{
    if (e_bit >= 0 || is_wide(e_type) ||
        is_struct(e_type))
        return 0;
    if (e_str >= 0)
        return 1;
    if (!e_pending)
        return 0;
    if (e_isconst)
        return 1;
    if (e_sym < 0)
        return 0;
    if (is_local_sym(e_sym)) {
        if (e_addr || ty_kind[e_type] == TY_ARRAY ||
            ty_kind[e_type] == TY_FUNC)
            return 1;
        return ix_ok(sym_off[e_sym] + e_off,
            ty_size[e_type] == 1 ? 1 : 2);
    }
    return 1;
}

void gen_load_de(void)
{
    if (e_str >= 0) {
        emit(0x11);
        emit_reloc(-10000, e_str);
        return;
    }
    if (e_isconst) {
        emit_ld_de_imm(e_const);
        return;
    }
    if (is_local_sym(e_sym)) {
        if (e_addr || ty_kind[e_type] == TY_ARRAY ||
            ty_kind[e_type] == TY_FUNC) {
            int disp;
            disp = sym_off[e_sym] + e_off;
            emit(0xDD);
            emit(0xE5);
            emit(0xD1);
            if (disp != 0) {
                /* DE += disp, preserving HL */
                emit(0xE5);
                emit_ld_hl_imm(disp);
                emit(0x19);
                emit(0xEB);
                emit(0xE1);
            }
        } else {
            emit_ix_load(e_type,
                sym_off[e_sym] + e_off, 1);
        }
        return;
    }
    if (e_addr || ty_kind[e_type] == TY_ARRAY ||
        ty_kind[e_type] == TY_FUNC) {
        emit(0x11);
        emit_reloc(e_sym, e_off);
        return;
    }
    emit_global_load(e_sym, e_type, e_off, 1);
}

/* store HL (DE:HL for long) to sym+off, preserving
   the value registers */
void gen_store_direct(int s, int off, int type)
{
    if (is_local_sym(s)) {
        int disp;
        disp = sym_off[s] + off;
        if (ix_ok(disp, ty_size[type])) {
            if (is_wide(type)) {
                emit_ix_helper("__ixstl", disp);
            } else if (ty_size[type] >= 2) {
                if (opt_level >= 2)
                    emit_ix_store_inline(disp);
                else
                    emit_ix_helper("__ixst", disp);
            } else {
                emit(0xDD);
                emit(0x75);
                emit(disp & 255);
            }
            return;
        }
        /* far local: address via BC */
        emit(0xE5);
        if (is_wide(type))
            emit(0xD5);
        gen_sym_addr(s);
        emit_add_imm(off);
        emit(0x44);
        emit(0x4D);
        if (is_wide(type))
            emit(0xD1);
        emit(0xE1);
        emit(0x7D);
        emit(0x02);
        if (ty_size[type] >= 2) {
            emit(0x03);
            emit(0x7C);
            emit(0x02);
        }
        if (is_wide(type)) {
            emit(0x03);
            emit(0x7B);
            emit(0x02);
            emit(0x03);
            emit(0x7A);
            emit(0x02);
        }
        return;
    }
    if (ty_size[type] == 1) {
        emit(0x7D);
        emit(0x32);
        emit_reloc(s, off);
    } else if (is_wide(type)) {
        emit(0x22);
        emit_reloc(s, off);
        emit(0xED);
        emit(0x53);
        emit_reloc(s, off + 2);
    } else {
        emit(0x22);
        emit_reloc(s, off);
    }
}

/* address pushed, value in HL (or DE:HL): store,
   preserve value */
void gen_store_from_stack(int type)
{
    if (e_bit >= 0) {
        emit(0x01);
        emit16(e_bit);
        emit(0xD1);
        emit_call_name("__bf_put");
        e_bit = -1;
        return;
    }
    if (is_wide(type)) {
        emit(0xC1);
        emit(0x7D);
        emit(0x02);
        emit(0x03);
        emit(0x7C);
        emit(0x02);
        emit(0x03);
        emit(0x7B);
        emit(0x02);
        emit(0x03);
        emit(0x7A);
        emit(0x02);
        return;
    }
    emit(0xD1);
    if (ty_size[type] == 1) {
        emit(0x7D);
        emit(0x12);
    } else {
        emit(0x7D);
        emit(0x12);
        emit(0x13);
        emit(0x7C);
        emit(0x12);
    }
}

