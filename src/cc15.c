/* cc15.c - CC: scale_hl, scale_de, gen_test_jump, call_args, ,
   cleanup_args, primary_expr, emit_incdec_long, ,
   emit_incdec_float */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
void error_id(char *msg, char *id);
int ptr_type(int base);
int func_type(int base);
int is_struct(int t);
int is_float(int t);
int is_wide(int t);
int find_sym(char *name);
int add_sym(char *name, int type, int kind, int scope);
void emit(int b);
void emit16(int v);
void emit_reloc(int sym, int add);
void emit_call_name(char *name);
int data_add(int b);
void next_tok(void);
int accept(int t);
void expect(int t, char *msg);
void str_copy(char *dst, char *src);
void set_result(int type);
void emit_jp_cc(int lab, int jp_op, int jr_op);
void emit_jp_label(int lab);
void emit_ld_hl_imm(int v);
void emit_ld_de_imm(int v);
int convert_type(int from, int to);
int is_local_sym(int s);
int ix_ok(int disp, int size);
void emit_ix_helper(char *name, int disp);
void emit_ix_push_inline(int size, int disp);
void emit_ix_test_inline(int disp);
void gen_rvalue(void);
int assign_expr(void);
int expr(void);

void scale_hl(int size)
{
    if (size == 1)
        return;
    if (size == 2) {
        emit(0x29);
        return;
    }
    if (size == 3) {
        emit(0x54);
        emit(0x5D);
        emit(0x29);
        emit(0x19);
        return;
    }
    if (size == 4 || size == 8 || size == 16 ||
        size == 32) {
        while (size > 1) {
            emit(0x29);
            size = size / 2;
        }
        return;
    }
    emit_ld_de_imm(size);
    emit_call_name("__mul");
}

void scale_de(int size)
{
    if (size == 1)
        return;
    if (size == 2 || size == 4) {
        while (size > 1) {
            emit(0xCB);
            emit(0x23);
            emit(0xCB);
            emit(0x12);
            size = size / 2;
        }
        return;
    }
    emit(0xEB);
    scale_hl(size);
    emit(0xEB);
}

/* jump to lab if the current expression is zero
   (jump_if_zero) or nonzero; consumes the value */
void gen_test_jump(int lab, int jump_if_zero)
{
    if (e_pending && e_isconst) {
        int iszero;
        /* float: -0.0 is zero, so mask the sign;
           long: both halves must be zero */
        iszero = e_const == 0 &&
            (is_float(e_type) ?
            (e_const_hi & 32767) == 0 :
            e_const_hi == 0);
        if (iszero == jump_if_zero)
            emit_jp_label(lab);
        set_result(3);
        return;
    }
    if (e_pending && e_bit < 0 && is_local_sym(e_sym) &&
        !e_addr && ty_size[e_type] >= 2 &&
        !is_float(e_type) &&
        !is_struct(e_type) &&
        ty_kind[e_type] != TY_ARRAY &&
        ty_kind[e_type] != TY_FUNC &&
        ix_ok(sym_off[e_sym] + e_off,
            ty_size[e_type])) {
        if (opt_level >= 2 && !is_wide(e_type))
            emit_ix_test_inline(
                sym_off[e_sym] + e_off);
        else
            emit_ix_helper(is_wide(e_type) ?
                "__ixtestl" : "__ixtest",
                sym_off[e_sym] + e_off);
        emit_jp_cc(lab, jump_if_zero ? 0xCA : 0xC2,
            jump_if_zero ? 0x28 : 0x20);
        set_result(3);
        return;
    }
    gen_rvalue();
    if (is_float(e_type)) {
        /* ld a,d; and 0x7f; or e; or h; or l */
        emit(0x7A);
        emit(0xE6);
        emit(0x7F);
        emit(0xB3);
        emit(0xB4);
        emit(0xB5);
    } else if (is_wide(e_type)) {
        emit(0x7C);
        emit(0xB5);
        emit(0xB2);
        emit(0xB3);
    } else {
        emit(0x7C);
        emit(0xB5);
    }
    emit_jp_cc(lab, jump_if_zero ? 0xCA : 0xC2,
        jump_if_zero ? 0x28 : 0x20);
    set_result(3);
}

/* '(' consumed, tok is first arg token or ')'.
   Evaluates args right-to-left by rescanning the
   preprocessed text, pushes each, returns arg bytes.
   Consumes ')'. */
int call_args(void)
{
    int arg_start[16];
    int arg_line[16];
    int nargs;
    int depth;
    int end_pos;
    int end_line;
    int argbytes;
    int i;
    nargs = 0;
    depth = 0;
    if (tok != ')') {
        arg_start[nargs] = tok_pos;
        arg_line[nargs] = tok_line;
        nargs = 1;
        while (tok != TK_EOF) {
            if (tok == '(' || tok == '[' || tok == '{')
                depth++;
            if (tok == ')' || tok == ']' || tok == '}') {
                if (depth == 0)
                    break;
                depth--;
            }
            if (tok == ',' && depth == 0) {
                next_tok();
                if (nargs < 16) {
                    arg_start[nargs] = tok_pos;
                    arg_line[nargs] = tok_line;
                    nargs++;
                }
                continue;
            }
            next_tok();
        }
    }
    end_pos = pp_pos;
    end_line = cur_line;
    argbytes = 0;
    i = nargs - 1;
    while (i >= 0) {
        pp_pos = arg_start[i];
        cur_line = arg_line[i];
        next_tok();
        assign_expr();
        if (e_pending && !e_isconst && !e_addr &&
            e_lval && e_bit < 0 &&
            is_local_sym(e_sym) &&
            !is_struct(e_type) &&
            ty_kind[e_type] != TY_ARRAY &&
            ty_kind[e_type] != TY_FUNC &&
            ty_kind[e_type] != TY_UCHAR &&
            ix_ok(sym_off[e_sym] + e_off,
                ty_size[e_type])) {
            if (opt_level >= 2 &&
                !is_wide(e_type))
                emit_ix_push_inline(
                    ty_size[e_type],
                    sym_off[e_sym] + e_off);
            else
                emit_ix_helper(is_wide(e_type) ?
                    "__ixpushl" :
                    ty_size[e_type] == 1 ?
                    "__ixpushb" : "__ixpush",
                    sym_off[e_sym] + e_off);
            argbytes += is_wide(e_type) ? 4 : 2;
            i--;
            continue;
        }
        gen_rvalue();
        if (is_struct(e_type)) {
            /* Struct by value (B35): HL holds the
               struct address (an lvalue, an
               assignment result, or a struct-return
               buffer).  __pushstruct copies the
               rounded-even size onto the stack so
               the first byte sits lowest in the
               argument slot, matching the callee's
               parameter offsets in cc31.c.  The pad
               byte of an odd-sized struct is copied
               from the byte after it and never read
               by the callee. */
            int sz;
            sz = (ty_size[e_type] + 1) & -2;
            if (sz == 0)
                sz = 2;
            if (sz > 510)
                error("struct argument too large");
            emit(0x06);         /* ld b, sz / 2 */
            emit(sz / 2);
            emit_call_name("__pushstruct");
            argbytes += sz;
        } else if (is_wide(e_type)) {
            emit(0xD5);
            emit(0xE5);
            argbytes += 4;
        } else {
            if (ty_size[e_type] == 1)
                convert_type(e_type, 3);
            emit(0xE5);
            argbytes += 2;
        }
        i--;
    }
    pp_pos = end_pos;
    cur_line = end_line;
    tok = ')';
    tok_pos = end_pos;
    next_tok();
    return argbytes;
}

void cleanup_args(int argbytes, int iswide)
{
    if (!iswide && argbytes >= 16) {
        /* ex de,hl; ld hl,n; add hl,sp; ld sp,hl;
           ex de,hl -- preserves HL return value */
        emit(0xEB);
        emit_ld_hl_imm(argbytes);
        emit(0x39);
        emit(0xF9);
        emit(0xEB);
        return;
    }
    while (argbytes >= 2) {
        emit(0xC1);
        argbytes -= 2;
    }
}

int primary_expr(void)
{
    prim_start = tok_pos;
    set_result(3);
    if (tok == TK_NUM) {
        e_pending = 1;
        e_isconst = 1;
        e_const = tok_val;
        e_const_hi = tok_val_hi;
        e_simple = 1;
        if (tok_isfloat)
            e_type = 9;
        else if (tok_islong)
            e_type = tok_isuns ? 8 : 4;
        else if (tok_isuns)
            e_type = 7;
        next_tok();
        return e_type;
    }
    if (tok == TK_STR) {
        int off;
        off = data_len;
        while (tok == TK_STR) {
            int i;
            i = 0;
            while (i < tok_str_len) {
                data_add(tok_str[i] & 255);
                i++;
            }
            next_tok();
        }
        data_add(0);
        emit(0x21);
        emit_reloc(-10000, off);
        e_type = ptr_type(1);
        e_simple = gen_off ? 0 : 1;
        e_str = gen_off ? -1 : off;
        return e_type;
    }
    if (tok == TK_ID) {
        int s;
        char name[64];
        str_copy(name, tok_id);
        next_tok();
        s = find_sym(name);
        if (s < 0) {
            if (tok == '(') {
                s = add_sym(name, func_type(3),
                    SY_FUNC, 0);
                sym_flags[s] = SF_EXTERN;
            } else {
                error_id("undefined: ", name);
                s = add_sym(name, 3, SY_GLOBAL, 0);
                sym_flags[s] = SF_EXTERN;
            }
        }
        if (sym_kind[s] == SY_ENUMC) {
            e_pending = 1;
            e_isconst = 1;
            e_const = sym_val[s];
            e_simple = 1;
            e_type = 3;
            return e_type;
        }
        if (sym_kind[s] == SY_TYPEDEF) {
            error_id("type name as value: ", name);
            e_pending = 1;
            e_isconst = 1;
            e_const = 0;
            e_simple = 1;
            e_type = 3;
            return e_type;
        }
        e_sym = s;
        e_type = sym_type[s];
        e_lval = 1;
        e_pending = 1;
        e_simple = 1;
        return e_type;
    }
    if (accept('(')) {
        expr();
        expect(')', "expected )");
        return e_type;
    }
    error("expected expression");
    e_pending = 1;
    e_isconst = 1;
    e_const = 0;
    e_simple = 1;
    if (tok != TK_EOF)
        next_tok();
    return e_type;
}

void emit_incdec_long(int delta)
{
    if (delta > 0) {
        emit(0x23);
        emit(0x7C);
        emit(0xB5);
        emit(0x20);
        emit(0x01);
        emit(0x13);
    } else {
        /* dec hl; borrow into DE only when HL
           wrapped 0 -> 0xFFFF (h&l == 0xFF) */
        emit(0x2B);
        emit(0x7C);
        emit(0xA5);
        emit(0x3C);
        emit(0x20);
        emit(0x01);
        emit(0x1B);
    }
}


/* DE:HL float +/- 1.0: the value is the left
   operand (pushed first, deeper), the 1.0 bits
   the right operand, as in every __f* binary op */
void emit_incdec_float(int delta)
{
    emit(0xD5);
    emit(0xE5);
    emit_ld_hl_imm(0);
    emit_ld_de_imm(16256);      /* 1.0 = 0x3f800000 */
    emit(0xD5);
    emit(0xE5);
    emit_call_name(delta > 0 ? "__fadd" : "__fsub");
    emit(0xC1);
    emit(0xC1);
    emit(0xC1);
    emit(0xC1);
}
