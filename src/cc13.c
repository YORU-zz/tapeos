/* cc13.c - CC: save_e, restore_e, set_result, emit_jp_cc, ,
   emit_jp_label, emit_jp_zero, emit_jp_nz, emit_ld_hl_imm, ,
   emit_ld_de_imm, emit_add_imm, convert_type, gen_load, is_local_sym, ,
   ix_ok, emit_ix_byte, emit_ix_helper, emit_ix_helper2, ,
   emit_ix_helper3, emit_ixg_helper, emit_gix_helper, emit_ix_load, ,
   emit_global_load, gen_sym_addr */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int is_ptr(int t);
int is_unsigned(int t);
int is_wide(int t);
int emit_float_convert(int from, int to);
int label_off(int lab);
void add_reloc(int off, int sym, int add, int kind);
void emit(int b);
void emit16(int v);
void emit_reloc(int sym, int add);
void emit_label_ref(int lab);
void emit_call_name(char *name);

void save_e(int *s)
{
    s[0] = e_type;
    s[1] = e_lval;
    s[2] = e_isconst;
    s[3] = e_const;
    s[4] = e_sym;
    s[5] = e_bit;
    s[6] = e_pending;
    s[7] = e_addr;
    s[8] = e_off;
    s[9] = e_simple;
    s[10] = e_str;
    s[11] = e_const_hi;
    s[12] = e_sub_sym;
    s[13] = e_sub_off;
}

void restore_e(int *s)
{
    e_type = s[0];
    e_lval = s[1];
    e_isconst = s[2];
    e_const = s[3];
    e_sym = s[4];
    e_bit = s[5];
    e_pending = s[6];
    e_addr = s[7];
    e_off = s[8];
    e_simple = s[9];
    e_str = s[10];
    e_const_hi = s[11];
    e_sub_sym = s[12];
    e_sub_off = s[13];
}

void set_result(int type)
{
    e_type = type;
    e_lval = 0;
    e_isconst = 0;
    e_sym = -1;
    e_bit = -1;
    e_pending = 0;
    e_addr = 0;
    e_off = 0;
    e_simple = 0;
    e_str = -1;
    e_const_hi = 0;
    e_sub_sym = -1;
    e_sub_off = 0;
}

void emit_jp_cc(int lab, int jp_op, int jr_op)
{
    int target;
    int disp;
    target = label_off(lab);
    if (target != -1) {
        disp = target - (code_len + 2);
        if (disp >= -128 && disp <= 127) {
            emit(jr_op);
            emit(disp & 255);
            return;
        }
    }
    emit(jp_op);
    emit_label_ref(lab);
}

void emit_jp_label(int lab)
{
    emit_jp_cc(lab, 0xC3, 0x18);
}

void emit_jp_zero(int lab)
{
    emit(0x7C);
    emit(0xB5);
    emit_jp_cc(lab, 0xCA, 0x28);
}

void emit_jp_nz(int lab)
{
    emit(0x7C);
    emit(0xB5);
    emit_jp_cc(lab, 0xC2, 0x20);
}

void emit_ld_hl_imm(int v)
{
    emit(0x21);
    emit16(v);
}

void emit_ld_de_imm(int v)
{
    emit(0x11);
    emit16(v);
}

/* HL += v, short forms for small v */
void emit_add_imm(int v)
{
    if (v == 0)
        return;
    if (v >= 1 && v <= 3) {
        while (v > 0) {
            emit(0x23);
            v--;
        }
        return;
    }
    if (v >= -3 && v <= -1) {
        while (v < 0) {
            emit(0x2B);
            v++;
        }
        return;
    }
    emit_ld_de_imm(v);
    emit(0x19);
}

int convert_type(int from, int to)
{
    if (ty_kind[to] == TY_FLOAT ||
        ty_kind[from] == TY_FLOAT)
        return emit_float_convert(from, to);
    if (is_wide(to) && !is_wide(from)) {
        if (is_unsigned(from) || is_ptr(from)) {
            emit(0x11);
            emit16(0);
        } else {
            /* ld a,h; add a,a; sbc a,a; ld d,a; ld e,a */
            emit(0x7C);
            emit(0x87);
            emit(0x9F);
            emit(0x57);
            emit(0x5F);
        }
    } else if (ty_kind[to] == TY_CHAR) {
        /* ld a,l; add a,a; sbc a,a; ld h,a */
        emit(0x7D);
        emit(0x87);
        emit(0x9F);
        emit(0x67);
    } else if (ty_kind[to] == TY_UCHAR) {
        emit(0x26);
        emit(0x00);
    }
    return to;
}

/* load from address in HL */
void gen_load(int type)
{
    if (ty_kind[type] == TY_CHAR) {
        emit_call_name("__ldhlb");
    } else if (ty_kind[type] == TY_UCHAR) {
        emit(0x6E);
        emit(0x26);
        emit(0x00);
    } else if (is_wide(type)) {
        emit_call_name("__ldhll");
    } else {
        emit_call_name("__ldhl");
    }
}

int is_local_sym(int s)
{
    return s >= 0 && (sym_kind[s] == SY_LOCAL ||
        sym_kind[s] == SY_PARAM);
}

int ix_ok(int disp, int size)
{
    return disp >= -128 && disp + size - 1 <= 127;
}

/* call an IX-relative helper with a disp byte;
   the kind-73 reloc marks the disp byte so the
   peephole pass does not decode it as code */
void emit_ix_byte(int b)
{
    add_reloc(code_len, -10000, 0, 73);
    emit(b & 255);
}

void emit_ix_helper(char *name, int disp)
{
    emit_call_name(name);
    emit_ix_byte(disp);
}

void emit_ix_helper2(char *name, int d1, int d2)
{
    emit_call_name(name);
    emit_ix_byte(d1);
    emit_ix_byte(d2);
}

void emit_ix_helper3(char *name, int b1, int b2,
    int b3)
{
    emit_ix_helper2(name, b1, b2);
    emit_ix_byte(b3);
}

/* call name / db code / db disp / dw addr */
void emit_ixg_helper(char *name, int code, int disp,
    int sym, int off)
{
    emit_ix_helper2(name, code, disp);
    emit_reloc(sym, off);
}

/* call name / db code / dw addr / db disp */
void emit_gix_helper(char *name, int code, int sym,
    int off, int disp)
{
    emit_call_name(name);
    emit_ix_byte(code);
    emit_reloc(sym, off);
    emit_ix_byte(disp);
}

/* ld l/h or e/d from (ix+disp), sign-extending char */
void emit_ix_load(int type, int disp, int de_reg)
{
    if (ix_ok(disp, ty_size[type])) {
        if (ty_kind[type] == TY_CHAR)
            emit_ix_helper(de_reg ?
                "__ixldbde" : "__ixldb", disp);
        else if (ty_kind[type] == TY_UCHAR)
            emit_ix_helper(de_reg ?
                "__ixldude" : "__ixldu", disp);
        else if (is_wide(type))
            emit_ix_helper("__ixldl", disp);
        else
            emit_ix_helper(de_reg ?
                "__ixldde" : "__ixld", disp);
        return;
    }
    /* far local (disp outside the signed-byte
       helper range, e.g. past a >127-byte local
       array): form IX+disp explicitly instead of
       truncating disp into an (IX+d) byte */
    if (de_reg) {
        emit(0xE5);
        emit(0xDD);
        emit(0xE5);
        emit(0xE1);
        emit_add_imm(disp);
        if (ty_kind[type] == TY_CHAR) {
            emit(0x7E);
            emit(0x5F);
            emit(0x87);
            emit(0x9F);
            emit(0x57);
        } else if (ty_kind[type] == TY_UCHAR) {
            emit(0x5E);
            emit(0x16);
            emit(0x00);
        } else {
            emit(0x5E);
            emit(0x23);
            emit(0x56);
        }
        emit(0xE1);
        return;
    }
    if (!is_wide(type))
        emit(0xD5);
    emit(0xDD);
    emit(0xE5);
    emit(0xE1);
    emit_add_imm(disp);
    if (ty_kind[type] == TY_CHAR) {
        emit(0x7E);
        emit(0x6F);
        emit(0x87);
        emit(0x9F);
        emit(0x67);
    } else if (ty_kind[type] == TY_UCHAR) {
        emit(0x6E);
        emit(0x26);
        emit(0x00);
    } else if (is_wide(type)) {
        emit(0x4E);
        emit(0x23);
        emit(0x46);
        emit(0x23);
        emit(0x5E);
        emit(0x23);
        emit(0x56);
        emit(0x60);
        emit(0x69);
    } else {
        emit(0x7E);
        emit(0x23);
        emit(0x66);
        emit(0x6F);
    }
    if (!is_wide(type))
        emit(0xD1);
}

/* load global s+off into HL (de_reg 0) or DE (1).
   Referenced by name: the linker resolves the final
   definition (data, BSS, extern, static LOC), so a
   tentative definition later given an initializer,
   or a BSS variable, needs no special encoding. */
void emit_global_load(int s, int type, int off,
    int de_reg)
{
    if (ty_kind[type] == TY_CHAR) {
        emit_call_name(de_reg ?
            "__gldbde" : "__gldb");
        emit_reloc(s, off);
    } else if (ty_kind[type] == TY_UCHAR) {
        emit_call_name(de_reg ?
            "__gldude" : "__gldu");
        emit_reloc(s, off);
    } else if (is_wide(type)) {
        emit(0x2A);
        emit_reloc(s, off);
        emit(0xED);
        emit(0x5B);
        emit_reloc(s, off + 2);
    } else if (de_reg) {
        emit(0xED);
        emit(0x5B);
        emit_reloc(s, off);
    } else {
        emit(0x2A);
        emit_reloc(s, off);
    }
}

void gen_sym_addr(int s)
{
    if (is_local_sym(s)) {
        emit(0xDD);
        emit(0xE5);
        emit(0xE1);
        emit_add_imm(sym_off[s]);
    } else {
        emit(0x21);
        emit_reloc(s, 0);
    }
}

