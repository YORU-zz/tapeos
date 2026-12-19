/* cc23.c - CC: logic_expr, cond_cmp_ix */
#include "cc.h"

/* defined in other TUs (or below) */
int new_label(void);
void def_label(int lab);
void emit_call_name(char *name);
void next_tok(void);
void set_result(int type);
void emit_jp_cc(int lab, int jp_op, int jr_op);
void emit_jp_label(int lab);
void emit_ld_hl_imm(int v);
int is_local_sym(int s);
int ix_ok(int disp, int size);
void emit_ix_byte(int b);
void emit_ix_helper3(char *name, int b1, int b2, int b3);
void emit_ixg_helper(char *name, int code, int disp, int sym, int off);
void emit_gix_helper(char *name, int code, int sym, int off, int disp);
void gen_test_jump(int lab, int jump_if_zero);
int binop_code(int op, int uns);
void seek_tok(int pos, int line);
int bin_expr(int level);
void parse_condition_range(int lab, int jump_if_zero, int start, int end, int line);

int logic_expr(int op)
{
    int start;
    int line;
    int jump_if_zero;
    int operand_end;
    int ltarget;
    int lend;
    if (gen_off) {
        /* inside a trial parse: plain path, no
           nested trials (records still set) */
        int s2;
        int jiz;
        s2 = tok_pos;
        jiz = op == TK_AND;
        if (jiz)
            bin_expr(8);
        else
            logic_expr(TK_AND);
        while (tok == op) {
            int op_pos;
            int right_start;
            op_pos = tok_pos;
            gen_test_jump(0, jiz);
            next_tok();
            right_start = tok_pos;
            if (jiz)
                bin_expr(8);
            else
                logic_expr(TK_AND);
            log_op = op;
            log_left_start = s2;
            log_op_pos = op_pos;
            log_right_start = right_start;
            log_right_end = tok_pos;
            gen_test_jump(0, jiz);
            emit_ld_hl_imm(jiz ? 1 : 0);
            emit_ld_hl_imm(jiz ? 0 : 1);
            set_result(3);
        }
        return e_type;
    }
    start = tok_pos;
    line = tok_line;
    jump_if_zero = op == TK_AND;
    {
        int save_suppress;
        save_suppress = err_suppress;
        gen_off++;
        err_suppress = 1;
        if (jump_if_zero)
            bin_expr(8);
        else
            logic_expr(TK_AND);
        gen_off--;
        err_suppress = save_suppress;
    }
    operand_end = tok_pos;
    if (tok != op) {
        seek_tok(start, line);
        if (jump_if_zero)
            bin_expr(8);
        else
            logic_expr(TK_AND);
        return e_type;
    }
    ltarget = new_label();
    lend = new_label();
    parse_condition_range(ltarget, jump_if_zero,
        start, operand_end, line);
    while (tok == op) {
        int op_pos;
        int right_start;
        int right_end;
        op_pos = tok_pos;
        next_tok();
        right_start = tok_pos;
        {
            int save_suppress;
            save_suppress = err_suppress;
            gen_off++;
            err_suppress = 1;
            if (jump_if_zero)
                bin_expr(8);
            else
                logic_expr(TK_AND);
            gen_off--;
            err_suppress = save_suppress;
        }
        right_end = tok_pos;
        parse_condition_range(ltarget, jump_if_zero,
            right_start, right_end, line);
        log_op = op;
        log_left_start = start;
        log_op_pos = op_pos;
        log_right_start = right_start;
        log_right_end = right_end;
    }
    emit_ld_hl_imm(jump_if_zero ? 1 : 0);
    emit_jp_label(lend);
    def_label(ltarget);
    emit_ld_hl_imm(jump_if_zero ? 0 : 1);
    def_label(lend);
    set_result(3);
    return e_type;
}

/* cond_cmp_jump IX-relative compare cases.
   Returns 1 when it emitted the jump. */
int cond_cmp_ix(int lab, int jump_if_zero, int end, int line, int *cmp_rec, int op, int *left, int simple)
{
    if (left[6] && !left[2] && !left[7] &&
        left[1] && left[5] < 0 &&
        is_local_sym(left[4]) &&
        ty_size[cmp_rec[7]] == 2 &&
        ix_ok(sym_off[left[4]] + left[8], 2) &&
        simple && e_pending &&
        tok_pos == cmp_rec[4] &&
        !e_isconst && !e_addr && e_lval &&
        e_bit < 0 && !is_local_sym(e_sym) &&
        e_sym >= 0 &&
        ty_size[cmp_rec[8]] == 2 &&
        ty_kind[e_type] != TY_FUNC &&
        ty_kind[e_type] != TY_ARRAY &&
        ty_kind[left[0]] != TY_FUNC &&
        ty_kind[left[0]] != TY_ARRAY &&
        sym_kind[e_sym] == SY_GLOBAL) {
        emit_ixg_helper("__ixgcmp",
            binop_code(op, cmp_rec[6]),
            sym_off[left[4]] + left[8],
            e_sym, e_off);
        emit_jp_cc(lab,
            jump_if_zero ? 0xCA : 0xC2,
            jump_if_zero ? 0x28 : 0x20);
        seek_tok(end, line);
        return 1;
    }
    if (left[6] && !left[2] && !left[7] &&
        left[1] && left[5] < 0 &&
        !is_local_sym(left[4]) &&
        left[4] >= 0 &&
        ty_size[cmp_rec[7]] == 2 &&
        ty_kind[left[0]] != TY_FUNC &&
        ty_kind[left[0]] != TY_ARRAY &&
        ty_kind[e_type] != TY_FUNC &&
        ty_kind[e_type] != TY_ARRAY &&
        sym_kind[left[4]] == SY_GLOBAL &&
        simple && e_pending &&
        tok_pos == cmp_rec[4] &&
        !e_isconst && !e_addr && e_lval &&
        e_bit < 0 && is_local_sym(e_sym) &&
        ty_size[cmp_rec[8]] == 2 &&
        ix_ok(sym_off[e_sym] + e_off, 2)) {
        emit_gix_helper("__gixcmp",
            binop_code(op, cmp_rec[6]),
            left[4], left[8],
            sym_off[e_sym] + e_off);
        emit_jp_cc(lab,
            jump_if_zero ? 0xCA : 0xC2,
            jump_if_zero ? 0x28 : 0x20);
        seek_tok(end, line);
        return 1;
    }
    if (left[6] && !left[2] && !left[7] &&
        left[1] && left[5] < 0 &&
        is_local_sym(left[4]) &&
        ty_size[cmp_rec[7]] == 2 &&
        ty_kind[left[0]] != TY_FUNC &&
        ty_kind[left[0]] != TY_ARRAY &&
        ty_kind[e_type] != TY_FUNC &&
        ty_kind[e_type] != TY_ARRAY &&
        ix_ok(sym_off[left[4]] + left[8], 2) &&
        simple && e_pending &&
        tok_pos == cmp_rec[4] &&
        ((e_isconst &&
        ty_size[cmp_rec[8]] <= 2) ||
        (!e_isconst && !e_addr && e_lval &&
        e_bit < 0 && is_local_sym(e_sym) &&
        ty_size[cmp_rec[8]] == 2 &&
        ix_ok(sym_off[e_sym] + e_off, 2)))) {
        if (e_isconst) {
            emit_call_name("__ixcmpimm");
            emit_ix_byte(binop_code(op, cmp_rec[6]));
            emit_ix_byte((sym_off[left[4]] +
                left[8]));
            emit_ix_byte(e_const);
            emit_ix_byte((e_const >> 8));
        } else {
            emit_ix_helper3("__ixcmp",
                binop_code(op, cmp_rec[6]),
                sym_off[left[4]] + left[8],
                sym_off[e_sym] + e_off);
        }
        emit_jp_cc(lab,
            jump_if_zero ? 0xCA : 0xC2,
            jump_if_zero ? 0x28 : 0x20);
        seek_tok(end, line);
        return 1;
    }
    return 0;
}

