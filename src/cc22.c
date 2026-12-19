/* cc22.c - CC: emit_float_op, emit_float_convert, ,
   binary_general, do_binary, op_at_level, bin_expr */
#include "cc.h"

/* defined in other TUs (or below) */
int is_ptr(int t);
int is_intkind(int t);
int is_unsigned(int t);
int is_long(int t);
int is_float(int t);
int is_wide(int t);
int decay(int t);
void emit(int b);
void error(char *msg);
void emit_call_name(char *name);
int convert_type(int from, int to);
int binop_code(int op, int uns);
void next_tok(void);
void save_e(int *s);
void restore_e(int *s);
void set_result(int type);
void gen_rvalue(void);
int can_load_de(void);
void scale_hl(int size);
int binop_code(int op, int uns);
int is_compare(int op);
void parse_level(int level);
int trial_parse(int level, int *impure);
void seek_tok(int pos, int line);
int binop_uns(int lt, int rt);
int binop_tail(int op, int lt, int rt, int uns);
int binary_simple(int op, int lt, int rt, int uns, int *left, int *right);
int is_local_sym(int s);
int ix_ok(int disp, int size);
int is_struct(int t);


/* Float binary operation.  The left operand is
   already pushed (push de / push hl, so it sits
   deeper on the stack), the right operand is in
   DE:HL; push it and call the library.  In C
   parameter terms the library therefore sees
   (right, left): __fsub and friends must be
   written for that stack layout.  Result in
   DE:HL, or HL 0/1 for comparisons.  Invalid
   operators are an error and emit __fadd so code
   generation can continue. */
char *fop_names[11] = {
    "__fadd", "__fsub", "__fmul", "__fdiv", 0,
    "__feq", "__fne", "__flt", "__fle", "__fgt",
    "__fge"
};

void emit_float_op(int op)
{
    char *name;
    int code;
    code = binop_code(op, 0);
    if (code > 10 || code == 4) {
        error("float operator not supported");
        name = "__fadd";
    } else {
        name = fop_names[code];
    }
    emit(0xD5);
    emit(0xE5);
    emit_call_name(name);
    emit(0xC1);
    emit(0xC1);
    emit(0xC1);
    emit(0xC1);
}

/* convert_type float branch, kept out of the
   resident TU.  Value in HL or DE:HL on entry,
   converted value in HL or DE:HL on exit; the
   library calls take a normal C argument frame. */
int emit_float_convert(int from, int to)
{
    char *name;
    if (is_float(from) && is_float(to))
        return to;
    if (is_float(to)) {
        if (is_ptr(from) || !is_intkind(from)) {
            error("cannot convert to float");
            name = "__utof";
            emit(0xE5);
        } else if (is_long(from)) {
            name = is_unsigned(from) ?
                "__ultof" : "__ltof";
            emit(0xD5);
            emit(0xE5);
        } else {
            name = is_unsigned(from) ?
                "__utof" : "__itof";
            emit(0xE5);
        }
        emit_call_name(name);
        emit(0xC1);
        if (is_long(from))
            emit(0xC1);
        return to;
    }
    /* from float */
    if (ty_kind[to] == TY_VOID)
        return to;
    if (is_ptr(to) || !is_intkind(to)) {
        error("cannot convert from float");
        name = "__ftou";
    } else if (is_long(to)) {
        name = is_unsigned(to) ?
            "__ftoul" : "__ftol";
    } else {
        name = is_unsigned(to) ?
            "__ftou" : "__ftoi";
    }
    emit(0xD5);
    emit(0xE5);
    emit_call_name(name);
    emit(0xC1);
    emit(0xC1);
    if (ty_kind[to] == TY_CHAR) {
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

/* do_binary pure/general paths. */
int binary_general(int op, int level, int lt, int rt, int *left, int save_pos, int save_line, int impure)
{
    int uns;
    if (left[6] && !impure && !is_wide(lt) &&
        !is_wide(rt) && left[12] == -1 &&
        left[5] < 0 &&
        (left[2] ||
        (left[4] >= 0 &&
        ty_kind[left[0]] != TY_ARRAY &&
        ty_kind[left[0]] != TY_FUNC &&
        !is_struct(left[0]) &&
        (!left[7] || !is_local_sym(left[4])) &&
        (is_local_sym(left[4]) ?
        ix_ok(sym_off[left[4]] + left[8],
            ty_size[left[0]]) :
        (left[7] || ty_size[left[0]] >= 2))))) {
        /* pure right operand first, then the pending
           left operand: saves push/pop.  Only for a
           left operand whose materialization
           preserves DE (a subscript or far-local
           address formation clobbers DE with the
           address immediate, destroying the right
           operand held there) */
        seek_tok(save_pos, save_line);
        parse_level(level);
        gen_rvalue();
        rt = e_type;
        uns = binop_uns(lt, rt);
        if (is_ptr(lt) && is_intkind(rt) &&
            (op == '+' || op == '-'))
            scale_hl(ty_size[ty_base[lt]]);
        emit(0xEB);
        restore_e(left);
        gen_rvalue();
        if (is_intkind(lt) && is_ptr(rt) &&
            op == '+')
            scale_hl(ty_size[ty_base[rt]]);
        return binop_tail(op, lt, rt, uns);
    }
    /* general path: push left, parse right */
    restore_e(left);
    gen_rvalue();
    lt = e_type;
    if (is_float(lt) || is_float(rt)) {
        if (is_ptr(lt) || is_ptr(rt))
            error("float operator not supported");
        if (!is_float(lt))
            convert_type(is_ptr(lt) ? 7 : lt, 9);
        emit(0xD5);
        emit(0xE5);
        seek_tok(save_pos, save_line);
        parse_level(level);
        gen_rvalue();
        rt = e_type;
        if (!is_float(rt))
            convert_type(is_ptr(rt) ? 7 : rt, 9);
        emit_float_op(op);
        if (is_compare(op))
            set_result(3);
        else if (is_ptr(lt) || is_ptr(rt))
            set_result(is_ptr(lt) ? lt : rt);
        else
            set_result(9);
        return e_type;
    }
    if (is_long(lt)) {
        emit(0xD5);
        emit(0xE5);
    } else {
        emit(0xE5);
    }
    seek_tok(save_pos, save_line);
    parse_level(level);
    gen_rvalue();
    rt = e_type;
    uns = binop_uns(lt, rt);
    if (is_long(lt) || is_long(rt)) {
        int code;
        code = binop_code(op, uns);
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
        set_result(is_compare(op) ? 3 :
            (uns ? 8 : 4));
        return e_type;
    }
    if (is_ptr(lt) && is_intkind(rt) &&
        (op == '+' || op == '-'))
        scale_hl(ty_size[ty_base[lt]]);
    emit(0xEB);
    emit(0xE1);
    if (is_intkind(lt) && is_ptr(rt) && op == '+')
        scale_hl(ty_size[ty_base[rt]]);
    return binop_tail(op, lt, rt, uns);
}

/* generic binary: left already parsed, op consumed,
   parse right with given precedence function level */
int do_binary(int op, int level, int left_start,
    int op_pos)
{
    int left[14];
    int right[14];
    int lt;
    int rt;
    int uns;
    int save_pos;
    int save_line;
    int impure;
    int simple;
    if (!e_pending)
        gen_rvalue();
    lt = decay(e_type);
    save_e(left);
    save_pos = tok_pos;
    save_line = tok_line;
    cmp_op = op;
    cmp_left_start = left_start;
    cmp_op_pos = op_pos;
    cmp_right_start = save_pos;
    cmp_level = level;
    simple = trial_parse(level, &impure);
    rt = decay(e_type);
    cmp_right_end = tok_pos;
    cmp_lt = lt;
    cmp_rt = rt;
    cmp_uns = binop_uns(lt, rt);
    uns = cmp_uns;
    save_e(right);
    if (simple && can_load_de() && !is_wide(lt) &&
        !is_wide(rt))
        return binary_simple(op, lt, rt, uns,
            left, right);
    return binary_general(op, level, lt, rt,
        left, save_pos, save_line, impure);
}

int op_at_level(int op, int level)
{
    if (level == 1)
        return op == '*' || op == '/' || op == '%';
    if (level == 2)
        return op == '+' || op == '-';
    if (level == 3)
        return op == TK_SHL || op == TK_SHR;
    if (level == 4)
        return op == '<' || op == '>' ||
            op == TK_LE || op == TK_GE;
    if (level == 5)
        return op == TK_EQ || op == TK_NE;
    if (level == 6)
        return op == '&';
    if (level == 7)
        return op == '^';
    return op == '|';
}

int bin_expr(int level)
{
    int start;
    start = tok_pos;
    parse_level(level - 1);
    while (op_at_level(tok, level)) {
        int op;
        int op_pos;
        op = tok;
        op_pos = tok_pos;
        next_tok();
        do_binary(op, level - 1, start, op_pos);
    }
    return e_type;
}

