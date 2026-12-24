/* cc13.c - CC: save_e, restore_e, set_result, emit_jp_cc, ,
   emit_jp_label, emit_jp_zero, emit_jp_nz, emit_ld_hl_imm, ,
   emit_ld_de_imm, emit_add_imm, convert_type, gen_load, is_local_sym, ,
   ix_ok, emit_ix_byte, emit_ix_helper, emit_ix_helper2, ,
   emit_ix_helper3, emit_ixg_helper, emit_gix_helper, emit_ix_load, cc_main, ,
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
void con_puts(char *s);
int str_eq(char *a, char *b);
int bget16(int region, int idx);
void bput16(int region, int idx, int v);
int pool_eq(int off, char *s);
int pool_add(char *s);
int insn_len(int p);
int label_at(int pos);
int compile_file(char *inname, char *outname,
    int asm_out);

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
        if (opt_size) {
            /* -Os: call form is one byte
               shorter; same A/flags/HL */
            emit_call_name("__sexthl");
            return to;
        }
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

/* load from address in HL.  At -O2 the word and
   char forms are inlined (5-6 bytes against the
   3-byte call, roughly half the T-states); the
   long form stays a helper call. */
void gen_load(int type)
{
    if (ty_kind[type] == TY_CHAR) {
        if (opt_level >= 2) {
            /* ld a,(hl); ld l,a; add a,a;
               sbc a,a; ld h,a */
            emit(0x7E);
            emit(0x6F);
            emit(0x87);
            emit(0x9F);
            emit(0x67);
        } else
            emit_call_name("__ldhlb");
    } else if (ty_kind[type] == TY_UCHAR) {
        emit(0x6E);
        emit(0x26);
        emit(0x00);
    } else if (is_wide(type)) {
        emit_call_name("__ldhll");
    } else if (opt_level >= 2) {
        /* ld a,(hl); inc hl; ld h,(hl); ld l,a */
        emit(0x7E);
        emit(0x23);
        emit(0x66);
        emit(0x6F);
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

/* -O2 inline IX-relative forms.  Each preserves
   at least the registers its helper form does
   (the helpers clobber AF, the store form BC;
   the inline forms clobber neither), so callers
   see no weaker contract.  disp must satisfy
   ix_ok for the access size. */
void emit_ix_load_inline(int type, int disp,
    int de_reg)
{
    if (ty_kind[type] == TY_CHAR) {
        /* ld a,(ix+d); ld l/e,a; add a,a;
           sbc a,a; ld h/d,a */
        emit(0xDD);
        emit(0x7E);
        emit(disp & 255);
        emit(de_reg ? 0x5F : 0x6F);
        emit(0x87);
        emit(0x9F);
        emit(de_reg ? 0x57 : 0x67);
    } else if (ty_kind[type] == TY_UCHAR) {
        /* ld l/e,(ix+d); ld h/d,0 */
        emit(0xDD);
        emit(de_reg ? 0x5E : 0x6E);
        emit(disp & 255);
        emit(de_reg ? 0x16 : 0x26);
        emit(0x00);
    } else {
        /* ld l/e,(ix+d); ld h/d,(ix+d+1) */
        emit(0xDD);
        emit(de_reg ? 0x5E : 0x6E);
        emit(disp & 255);
        emit(0xDD);
        emit(de_reg ? 0x56 : 0x66);
        emit((disp + 1) & 255);
    }
}

/* push word (size 2) or sign-extended char
   (size 1) at IX+disp; HL ends holding the
   value, as with __ixpush/__ixpushb */
void emit_ix_push_inline(int size, int disp)
{
    if (size == 1) {
        emit(0xDD);
        emit(0x7E);
        emit(disp & 255);
        emit(0x6F);
        emit(0x87);
        emit(0x9F);
        emit(0x67);
    } else {
        emit(0xDD);
        emit(0x6E);
        emit(disp & 255);
        emit(0xDD);
        emit(0x66);
        emit((disp + 1) & 255);
    }
    emit(0xE5);
}

/* store HL to IX+disp, preserving HL and BC */
void emit_ix_store_inline(int disp)
{
    emit(0xDD);
    emit(0x75);
    emit(disp & 255);
    emit(0xDD);
    emit(0x74);
    emit((disp + 1) & 255);
}

/* flags from word at IX+disp (Z set iff zero),
   preserving HL */
void emit_ix_test_inline(int disp)
{
    emit(0xDD);
    emit(0x7E);
    emit(disp & 255);
    emit(0xDD);
    emit(0xB6);
    emit((disp + 1) & 255);
}

/* word at IX+disp ++, value discarded */
void emit_ix_inc_inline(int disp)
{
    /* inc (ix+d); jr nz,+3; inc (ix+d+1) */
    emit(0xDD);
    emit(0x34);
    emit(disp & 255);
    emit(0x20);
    emit(0x03);
    emit(0xDD);
    emit(0x34);
    emit((disp + 1) & 255);
}

/* ld l/h or e/d from (ix+disp), sign-extending char */
void emit_ix_load(int type, int disp, int de_reg)
{
    if (opt_level >= 2 && !is_wide(type) &&
        ix_ok(disp, ty_size[type])) {
        emit_ix_load_inline(type, disp, de_reg);
        return;
    }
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
        if (opt_size && sym_off[s] >= -128 &&
            sym_off[s] <= 127 &&
            (sym_off[s] >= 4 || sym_off[s] <= -4)) {
            /* -Os: push ix/pop hl/ld de,disp/
               add hl,de is 7 bytes; the helper
               form is 4.  Only where the inline
               form already clobbers DE (|disp|
               >= 4); the helper preserves A, BC
               and flags. */
            emit_ix_helper("__ixaddr", sym_off[s]);
            return;
        }
        emit(0xDD);
        emit(0xE5);
        emit(0xE1);
        emit_add_imm(sym_off[s]);
    } else {
        emit(0x21);
        emit_reloc(s, 0);
    }
}


/* cc_main lives in the resident TU: the
   cc33+cc34+cc32 overlay group had no seat
   room left for the -O option parsing, and
   the resident image has kilobytes spare.
   compile_file stays in the overlay. */
int cc_main(int argc, char **argv)
{
    int i;
    int asm_out;
    if (pf_init() != 0) {
        con_puts("CC: NO GRAM\r\n");
        return 1;
    }
    if (argc >= 1 && (str_eq(argv[0], "-V") ||
        str_eq(argv[0], "--version"))) {
        con_puts("CC - K&R C COMPILER\r\n");
        return 0;
    }
    /* -S and -O0/-O1/-O2/-O/-Os may appear in
       any order before SRC.I OUT.  The default
       is -O1 (the historical peephole); -O0
       skips it.  -Os is the size form: the
       extended peephole (threading, ret-ify,
       branch inversion, dead code) plus
       helper forms that are shorter than the
       inline sequences, without the -O2
       inlining that trades size for speed.
       -O2/-O inline the IX-relative and
       dereference helpers and extend the
       peephole (docs/programs/cc.md). */
    opt_level = 1;
    opt_size = 0;
    asm_out = 0;
    i = 0;
    while (i < argc && argv[i][0] == '-' &&
        argv[i][1]) {
        if (str_eq(argv[i], "-S"))
            asm_out = 1;
        else if (str_eq(argv[i], "-O0")) {
            opt_level = 0;
            opt_size = 0;
        } else if (str_eq(argv[i], "-O1")) {
            opt_level = 1;
            opt_size = 0;
        } else if (str_eq(argv[i], "-Os") ||
            str_eq(argv[i], "-OS")) {
            opt_level = 1;
            opt_size = 1;
        } else if (str_eq(argv[i], "-O2") ||
            str_eq(argv[i], "-O")) {
            opt_level = 2;
            opt_size = 0;
        } else {
            con_puts("USAGE: CC [-S] "
                     "[-O0|-O1|-Os|-O2] SRC.I OUT\r\n");
            return 1;
        }
        i++;
    }
    if (argc - i < 2) {
        con_puts("USAGE: CC [-S] "
                 "[-O0|-O1|-Os|-O2] SRC.I OUT\r\n");
        return 1;
    }
    return compile_file(argv[i], argv[i + 1],
        asm_out);
}
