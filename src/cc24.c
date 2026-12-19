/* cc24.c - CC: cond_cmp_jump, cond_range_inner, parse_condition_range */
#include "cc.h"

/* defined in other TUs (or below) */
int is_wide(int t);
int new_label(void);
void def_label(int lab);
void emit(int b);
void save_e(int *s);
void restore_e(int *s);
void emit_jp_cc(int lab, int jp_op, int jr_op);
int is_local_sym(int s);
int ix_ok(int disp, int size);
void gen_rvalue(void);
int can_load_de(void);
void gen_load_de(void);
void gen_test_jump(int lab, int jump_if_zero);
int is_compare(int op);
void parse_level(int level);
int trial_parse(int level, int *impure);
void seek_tok(int pos, int line);
void emit_sbc_hl_de(void);
int cond_cmp_ix(int lab, int jump_if_zero, int end, int line, int *cmp_rec, int op, int *left, int simple);
void parse_condition_range(int lab, int jump_if_zero, int start, int end, int line);
int expr(void);

/* Comparison-fusion part of cond_range_inner.
   Returns 1 when it emitted the jump. */
int cond_cmp_jump(int lab, int jump_if_zero, int start, int end, int line, int *cmp_rec)
{
    if (is_compare(cmp_rec[0]) &&
        cmp_rec[1] == start && cmp_rec[4] == end &&
        !is_wide(cmp_rec[7]) && !is_wide(cmp_rec[8])) {
        int op;
        int right[14];
        int left[14];
        int impure;
        int simple;
        int right_const0;
        op = cmp_rec[0];
        /* left operand must reparse exactly */
        seek_tok(cmp_rec[1], line);
        {
            int save_suppress;
            save_suppress = err_suppress;
            gen_off++;
            err_suppress = 1;
            parse_level(cmp_rec[5]);
            gen_off--;
            err_suppress = save_suppress;
        }
        if (tok_pos == cmp_rec[2] &&
            (op == TK_EQ || op == TK_NE ||
            cmp_rec[6] || op == '<' || op == TK_GE ||
            op == '>' || op == TK_LE)) {
            save_e(left);
            seek_tok(cmp_rec[3], line);
            simple = trial_parse(cmp_rec[5], &impure);
            right_const0 = e_pending && e_isconst &&
                e_const == 0 && tok_pos == cmp_rec[4];
            simple = simple && can_load_de() &&
                tok_pos == cmp_rec[4];
            save_e(right);
            if (cond_cmp_ix(lab, jump_if_zero, end,
                line, cmp_rec, op, left, simple))
                return 1;
            if (!cmp_rec[6] && right_const0 &&
                (op == '<' || op == TK_GE)) {
                int jp_z;
                seek_tok(cmp_rec[1], line);
                parse_level(cmp_rec[5]);
                if (e_pending && e_bit < 0 &&
                    is_local_sym(e_sym) && !e_addr &&
                    ty_kind[e_type] != TY_ARRAY &&
                    ty_kind[e_type] != TY_FUNC &&
                    ty_size[e_type] == 2 &&
                    ix_ok(sym_off[e_sym] + e_off, 2)) {
                    emit(0xDD);
                    emit(0x7E);
                    emit((sym_off[e_sym] + e_off + 1) &
                        255);
                } else {
                    gen_rvalue();
                    emit(0x7C);
                }
                emit(0xE6);
                emit(128);
                jp_z = (op == '<') == (jump_if_zero != 0);
                emit_jp_cc(lab, jp_z ? 0xCA : 0xC2,
                    jp_z ? 0x28 : 0x20);
                seek_tok(end, line);
                return 1;
            }
            if (op == TK_EQ || op == TK_NE ||
                cmp_rec[6]) {
                seek_tok(cmp_rec[1], line);
                parse_level(cmp_rec[5]);
                gen_rvalue();
                if (simple) {
                    restore_e(right);
                    gen_load_de();
                } else {
                    emit(0xE5);
                    seek_tok(cmp_rec[3], line);
                    parse_level(cmp_rec[5]);
                    gen_rvalue();
                    emit(0xEB);
                    emit(0xE1);
                }
                if (op == '>' || op == TK_LE) {
                    emit(0xEB);
                    op = op == '>' ? '<' : TK_GE;
                }
                emit_sbc_hl_de();
                if (op == TK_EQ) {
                    emit_jp_cc(lab,
                        jump_if_zero ? 0xC2 : 0xCA,
                        jump_if_zero ? 0x20 : 0x28);
                } else if (op == TK_NE) {
                    emit_jp_cc(lab,
                        jump_if_zero ? 0xCA : 0xC2,
                        jump_if_zero ? 0x28 : 0x20);
                } else if (op == '<') {
                    emit_jp_cc(lab,
                        jump_if_zero ? 0xD2 : 0xDA,
                        jump_if_zero ? 0x30 : 0x38);
                } else {
                    emit_jp_cc(lab,
                        jump_if_zero ? 0xDA : 0xD2,
                        jump_if_zero ? 0x38 : 0x30);
                }
                seek_tok(end, line);
                return 1;
            }
        }
    }
    return 0;
}

/* Parse a condition and jump to lab if it is zero
   (jump_if_zero) or nonzero, fusing comparisons,
   &&, || and ! into the conditional jump where the
   shape of the whole condition allows it. The token
   range [start, end) is the condition text. */
void cond_range_inner(int lab, int jump_if_zero, int start, int end, int line)
{
    int cmp_rec[9];
    int log_rec[5];
    int not_rec[3];
    seek_tok(start, line);
    {
        int save_suppress;
        save_suppress = err_suppress;
        gen_off++;
        err_suppress = 1;
        expr();
        gen_off--;
        err_suppress = save_suppress;
    }
    if (tok_pos != end ||
        (e_pending && e_isconst)) {
        seek_tok(start, line);
        expr();
        gen_test_jump(lab, jump_if_zero);
        seek_tok(end, line);
        return;
    }
    cmp_rec[0] = cmp_op;
    cmp_rec[1] = cmp_left_start;
    cmp_rec[2] = cmp_op_pos;
    cmp_rec[3] = cmp_right_start;
    cmp_rec[4] = cmp_right_end;
    cmp_rec[5] = cmp_level;
    cmp_rec[6] = cmp_uns;
    cmp_rec[7] = cmp_lt;
    cmp_rec[8] = cmp_rt;
    log_rec[0] = log_op;
    log_rec[1] = log_left_start;
    log_rec[2] = log_op_pos;
    log_rec[3] = log_right_start;
    log_rec[4] = log_right_end;
    not_rec[0] = not_start;
    not_rec[1] = not_operand_start;
    not_rec[2] = not_operand_end;
    if ((log_rec[0] == TK_AND || log_rec[0] == TK_OR) &&
        log_rec[1] == start && log_rec[4] == end) {
        if (log_rec[0] == TK_AND && jump_if_zero) {
            parse_condition_range(lab, 1,
                log_rec[1], log_rec[2], line);
            parse_condition_range(lab, 1,
                log_rec[3], log_rec[4], line);
        } else if (log_rec[0] == TK_OR &&
            !jump_if_zero) {
            parse_condition_range(lab, 0,
                log_rec[1], log_rec[2], line);
            parse_condition_range(lab, 0,
                log_rec[3], log_rec[4], line);
        } else {
            int lskip;
            lskip = new_label();
            parse_condition_range(lskip,
                log_rec[0] == TK_AND ? 1 : 0,
                log_rec[1], log_rec[2], line);
            parse_condition_range(lab, jump_if_zero,
                log_rec[3], log_rec[4], line);
            def_label(lskip);
        }
        seek_tok(end, line);
        return;
    }
    if (not_rec[0] == start && not_rec[2] == end) {
        parse_condition_range(lab, !jump_if_zero,
            not_rec[1], not_rec[2], line);
        seek_tok(end, line);
        return;
    }
    if (cond_cmp_jump(lab, jump_if_zero, start,
        end, line, cmp_rec))
        return;
    seek_tok(start, line);
    expr();
    gen_test_jump(lab, jump_if_zero);
    seek_tok(end, line);
}

void parse_condition_range(int lab, int jump_if_zero,
    int start, int end, int line)
{
    int save_limit;
    save_limit = tok_limit;
    tok_limit = end;
    cond_range_inner(lab, jump_if_zero,
        start, end, line);
    tok_limit = save_limit;
    seek_tok(end, line);
}

