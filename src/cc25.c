/* cc25.c - CC: parse_condition, assign_op_to_binop, assign_probe, ,
   assign_subscript */
#include "cc.h"

/* defined in other TUs (or below) */
int is_long(int t);
int new_label(void);
void def_label(int lab);
void emit(int b);
void emit_reloc(int sym, int add);
void emit_call_name(char *name);
void next_tok(void);
int accept(int t);
void expect(int t, char *msg);
void restore_e(int *s);
void set_result(int type);
void emit_jp_label(int lab);
int convert_type(int from, int to);
int is_local_sym(int s);
void emit_ix_byte(int b);
void emit_ix_helper(char *name, int disp);
void emit_ix_helper2(char *name, int d1, int d2);
void gen_rvalue(void);
void gen_load_de(void);
void seek_tok(int pos, int line);
int logic_expr(int op);
void parse_condition_range(int lab, int jump_if_zero, int start, int end, int line);
int assign_expr(void);
int expr(void);

void parse_condition(int lab, int jump_if_zero)
{
    int start;
    int end;
    int line;
    start = tok_pos;
    line = tok_line;
    {
        int save_suppress;
        save_suppress = err_suppress;
        gen_off++;
        err_suppress = 1;
        expr();
        gen_off--;
        err_suppress = save_suppress;
    }
    end = tok_pos;
    parse_condition_range(lab, jump_if_zero,
        start, end, line);
}

int assign_op_to_binop(int op)
{
    if (op == TK_ADDEQ) return '+';
    if (op == TK_SUBEQ) return '-';
    if (op == TK_MULEQ) return '*';
    if (op == TK_DIVEQ) return '/';
    if (op == TK_MODEQ) return '%';
    if (op == TK_ANDEQ) return '&';
    if (op == TK_OREQ) return '|';
    if (op == TK_XOREQ) return '^';
    if (op == TK_SHLEQ) return TK_SHL;
    return TK_SHR;
}

/* assign_expr prologue: trial-parse for ?: and
   the gen_off path. Returns 1 when the whole
   assignment expression is already handled. */
int assign_probe(void)
{
    if (gen_off) {
        logic_expr(TK_OR);
        if (accept('?')) {
            expr();
            expect(':', "expected : in ?:");
            assign_expr();
            set_result(3);
        } else if (tok == '=' || tok == TK_ADDEQ ||
            tok == TK_SUBEQ || tok == TK_MULEQ ||
            tok == TK_DIVEQ || tok == TK_MODEQ ||
            tok == TK_ANDEQ || tok == TK_OREQ ||
            tok == TK_XOREQ || tok == TK_SHLEQ ||
            tok == TK_SHREQ) {
            next_tok();
            assign_expr();
            set_result(3);
        }
        return 1;
    } else {
        int start;
        int line;
        int cond_end;
        start = tok_pos;
        line = tok_line;
        {
            int save_suppress;
            save_suppress = err_suppress;
            gen_off++;
            err_suppress = 1;
            logic_expr(TK_OR);
            gen_off--;
            err_suppress = save_suppress;
        }
        cond_end = tok_pos;
        if (tok == '?') {
            int lelse;
            int lend;
            int tt;
            lelse = new_label();
            lend = new_label();
            parse_condition_range(lelse, 1,
                start, cond_end, line);
            next_tok();
            expr();
            gen_rvalue();
            tt = e_type;
            emit_jp_label(lend);
            def_label(lelse);
            expect(':', "expected : in ?:");
            assign_expr();
            gen_rvalue();
            if (is_long(tt) && !is_long(e_type))
                convert_type(e_type, tt);
            def_label(lend);
            set_result(is_long(tt) ? tt : e_type);
            return 1;
        }
        seek_tok(start, line);
    }
    return 0;
}

/* assign_expr subscript-store special cases.
   Returns e_type when handled, -1 otherwise. */
int assign_subscript(int op, int lt, int *left)
{
    if (op == '=' && e_sub_sym >= 1000) {
        int base_sym;
        int base_off;
        int idx_disp;
        base_sym = e_sub_sym - 1000;
        base_off = e_sub_off / 256;
        idx_disp = e_sub_off % 256 - 128;
        assign_expr();
        gen_rvalue();
        convert_type(e_type, lt);
        emit(0xE5);
        if (is_local_sym(base_sym)) {
            emit_ix_helper2(ty_size[lt] == 1 ?
                "__ixixaputb" : "__ixixaputw",
                sym_off[base_sym] + base_off,
                idx_disp);
        } else {
            emit_call_name(ty_size[lt] == 1 ?
                "__ixgaputb" : "__ixgaputw");
            emit_ix_byte(idx_disp);
            emit_reloc(base_sym, base_off);
        }
        set_result(lt);
        return e_type;
    }
    if (op == '=' && e_sub_sym == -5) {
        int idx_disp;
        int ptr_disp;
        idx_disp = sub_base[13];
        ptr_disp = sym_off[sub_base[4]] +
            sub_base[8];
        assign_expr();
        gen_rvalue();
        convert_type(e_type, lt);
        emit(0xE5);
        emit_ix_helper2(ty_size[lt] == 1 ?
            "__ixpaputb" : "__ixpaputw",
            idx_disp, ptr_disp);
        set_result(lt);
        return e_type;
    }
    if (op == '=' && e_sub_sym >= 0) {
        emit(0xE5);
        assign_expr();
        gen_rvalue();
        convert_type(e_type, lt);
        emit(0xE3);
        if (is_local_sym(left[12])) {
            emit_ix_helper(ty_size[lt] == 1 ?
                "__ixaputb" : "__ixaputw",
                sym_off[left[12]] + left[13]);
        } else {
            emit(0x11);
            emit_reloc(left[12], left[13]);
            emit_call_name(ty_size[lt] == 1 ?
                "__aputb" : "__aputw");
        }
        set_result(lt);
        return e_type;
    }
    if (op == '=' && e_sub_sym == -2) {
        int basecopy[14];
        int i;
        i = 0;
        while (i < 14) {
            basecopy[i] = sub_base[i];
            i++;
        }
        emit(0xE5);
        restore_e(basecopy);
        gen_load_de();
        emit(0xD5);
        assign_expr();
        gen_rvalue();
        convert_type(e_type, lt);
        emit(0xD1);
        emit(0xE3);
        emit_call_name(ty_size[lt] == 1 ?
            "__aputb" : "__aputw");
        set_result(lt);
        return e_type;
    }
    return -1;
}

