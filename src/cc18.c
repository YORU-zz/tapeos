/* cc18.c - CC: unary_expr */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int ptr_type(int base);
int is_ptr(int t);
int is_struct(int t);
int is_intkind(int t);
int is_unsigned(int t);
int is_long(int t);
int is_float(int t);
int is_wide(int t);
void emit(int b);
void emit_call_name(char *name);
void next_tok(void);
int accept(int t);
void expect(int t, char *msg);
int tok_is(char *s);
int is_type_start(void);
void save_decl_flags(int *save);
void restore_decl_flags(int *save);
int parse_type(int *unused);
int parse_declarator(int basetype, char *name, int abstract_ok);
void set_result(int type);
void emit_add_imm(int v);
int convert_type(int from, int to);
int is_local_sym(int s);
int ix_ok(int disp, int size);
void emit_ix_helper(char *name, int disp);
void gen_addr_pending(void);
void gen_rvalue(void);
void gen_store_direct(int s, int off, int type);
void gen_store_from_stack(int type);
void emit_incdec_long(int delta);
void emit_incdec_float(int delta);
void gen_incdec_discard(int delta, int step, int lt);
int postfix_expr(void);
int const_truncate(int v, int t);

int unary_expr(void)
{
    if (accept('-')) {
        unary_expr();
        if (e_pending && e_isconst) {
            if (is_float(e_type)) {
                e_const_hi = e_const_hi ^ (1 << 15);
            } else if (is_long(e_type)) {
                int lo;
                lo = -e_const;
                e_const_hi = -e_const_hi -
                    (lo != 0 ? 1 : 0);
                e_const = lo;
            } else {
                e_const = const_truncate(-e_const,
                    e_type);
            }
            return e_type;
        }
        gen_rvalue();
        if (is_float(e_type)) {
            /* ld a,d; xor 0x80; ld d,a */
            emit(0x7A);
            emit(0xEE);
            emit(0x80);
            emit(0x57);
        } else if (is_long(e_type))
            emit_call_name("__lneg");
        else
            emit_call_name("__neg");
        set_result(e_type);
        return e_type;
    }
    if (accept('+')) {
        unary_expr();
        if (!(e_pending && e_isconst))
            gen_rvalue();
        return e_type;
    }
    if (tok == '!') {
        not_start = tok_pos;
        next_tok();
        not_operand_start = tok_pos;
        unary_expr();
        not_operand_end = tok_pos;
        if (e_pending && e_isconst) {
            e_const = !(e_const ||
                (is_float(e_type) ?
                (e_const_hi & 32767) : e_const_hi));
            e_const_hi = 0;
            e_type = 3;
            return e_type;
        }
        gen_rvalue();
        if (is_float(e_type)) {
            /* ld a,d; and 0x7f; or e; ld l,a;
               ld h,0; call __not */
            emit(0x7A);
            emit(0xE6);
            emit(0x7F);
            emit(0xB3);
            emit(0x6F);
            emit(0x26);
            emit(0x00);
            emit_call_name("__not");
        } else if (is_long(e_type))
            emit_call_name("__lnot");
        else
            emit_call_name("__not");
        set_result(3);
        return e_type;
    }
    if (accept('~')) {
        unary_expr();
        if (is_float(e_type))
            error("~ on float");
        if (e_pending && e_isconst) {
            if (is_long(e_type)) {
                e_const = ~e_const;
                e_const_hi = ~e_const_hi;
            } else {
                e_const = const_truncate(~e_const,
                    e_type);
            }
            return e_type;
        }
        gen_rvalue();
        if (is_long(e_type)) {
            emit(0x7C);
            emit(0x2F);
            emit(0x67);
            emit(0x7D);
            emit(0x2F);
            emit(0x6F);
            emit(0x7A);
            emit(0x2F);
            emit(0x57);
            emit(0x7B);
            emit(0x2F);
            emit(0x5F);
        } else {
            emit(0x7C);
            emit(0x2F);
            emit(0x67);
            emit(0x7D);
            emit(0x2F);
            emit(0x6F);
        }
        set_result(e_type);
        return e_type;
    }
    if (accept('*')) {
        unary_expr();
        gen_rvalue();
        if (is_ptr(e_type))
            e_type = ty_base[e_type];
        else
            error("deref of non-pointer");
        e_lval = 1;
        e_pending = 0;
        e_addr = 0;
        e_simple = 0;
        e_sym = -1;
        e_bit = -1;
        e_str = -1;
        return e_type;
    }
    if (accept('&')) {
        unary_expr();
        if (e_bit >= 0)
            error("& of bitfield");
        if (e_pending && e_sym >= 0 && e_lval) {
            e_type = ptr_type(e_type);
            e_lval = 0;
            e_addr = 1;
            e_simple = 1;
            return e_type;
        }
        if (!e_lval && ty_kind[e_type] != TY_FUNC &&
            ty_kind[e_type] != TY_ARRAY)
            error("& of non-lvalue");
        gen_addr_pending();
        e_type = ptr_type(e_type);
        e_lval = 0;
        e_addr = 0;
        e_simple = 0;
        e_sym = -1;
        e_str = -1;
        return e_type;
    }
    if (tok == TK_INC || tok == TK_DEC) {
        int delta;
        int step;
        int lt;
        delta = tok == TK_INC ? 1 : -1;
        inc_start = tok_pos;
        next_tok();
        e_impure++;
        unary_expr();
        inc_end = tok_pos;
        if (!e_lval)
            error("++ on non-lvalue");
        lt = e_type;
        step = is_ptr(lt) ? ty_size[ty_base[lt]] : 1;
        if (e_discard && inc_start == discard_start &&
            inc_end == discard_end && e_pending &&
            e_bit < 0 && !is_struct(lt) &&
            ty_kind[lt] != TY_ARRAY &&
            ty_kind[lt] != TY_FUNC) {
            gen_incdec_discard(delta, step, lt);
            set_result(lt);
            return e_type;
        }
        if (e_pending && e_bit < 0 && !is_struct(lt) &&
            ty_kind[lt] != TY_ARRAY &&
            ty_kind[lt] != TY_FUNC) {
            int s;
            int off;
            s = e_sym;
            off = e_off;
            if (is_local_sym(s) && step == 1 &&
                ty_size[lt] == 2 &&
                ix_ok(sym_off[s] + off, 2)) {
                emit_ix_helper(delta > 0 ?
                    "__ixincp" : "__ixdecp",
                    sym_off[s] + off);
                set_result(lt);
                return e_type;
            }
            gen_rvalue();
            if (is_float(lt))
                emit_incdec_float(delta);
            else if (is_long(lt))
                emit_incdec_long(delta);
            else
                emit_add_imm(delta * step);
            gen_store_direct(s, off, lt);
            set_result(lt);
            return e_type;
        }
        {
            int save_bit;
            save_bit = e_bit;
            gen_addr_pending();
            emit(0xE5);
            e_lval = 1;
            gen_rvalue();
            e_bit = save_bit;
        }
        if (is_float(lt))
            emit_incdec_float(delta);
        else if (is_long(lt))
            emit_incdec_long(delta);
        else if (e_bit < 0)
            emit_add_imm(delta * step);
        else
            emit(delta > 0 ? 0x23 : 0x2B);
        gen_store_from_stack(lt);
        set_result(lt);
        return e_type;
    }
    if (tok_is("sizeof")) {
        int t;
        next_tok();
        expect('(', "sizeof needs (");
        if (is_type_start()) {
            char name[64];
            int save[3];
            save_decl_flags(save);
            t = parse_type(0);
            t = parse_declarator(t, name, 1);
            restore_decl_flags(save);
        } else {
            gen_off++;
            unary_expr();
            gen_off--;
            t = e_type;
        }
        expect(')', "expected )");
        set_result(7);
        e_pending = 1;
        e_isconst = 1;
        e_const = ty_size[t];
        e_simple = 1;
        return e_type;
    }
    if (tok == '(') {
        int save_pos;
        int save_line;
        save_pos = tok_pos;
        save_line = tok_line;
        next_tok();
        if (is_type_start()) {
            int t;
            char name[64];
            int save[3];
            save_decl_flags(save);
            t = parse_type(0);
            t = parse_declarator(t, name, 1);
            restore_decl_flags(save);
            expect(')', "expected ) in cast");
            unary_expr();
            if (e_pending && e_isconst &&
                !is_float(e_type) &&
                (is_intkind(t) || is_ptr(t))) {
                if (is_long(t) && !is_long(e_type)) {
                    e_const_hi = (!is_unsigned(e_type) &&
                        const_truncate(e_const, 3) < 0) ?
                        65535 : 0;
                    e_const = e_const & 65535;
                } else if (!is_long(t)) {
                    e_const = const_truncate(e_const, t);
                    e_const_hi = 0;
                }
                e_type = t;
                e_lval = 0;
                e_addr = 0;
                return e_type;
            }
            if (e_pending && !e_addr &&
                e_sym >= 0 && e_bit < 0 &&
                !is_struct(e_type) && !is_struct(t) &&
                ty_kind[e_type] != TY_ARRAY &&
                ty_kind[e_type] != TY_FUNC &&
                !is_wide(e_type) && !is_wide(t) &&
                ty_size[e_type] == ty_size[t] &&
                (ty_size[t] == 2 ||
                ty_kind[e_type] == ty_kind[t])) {
                /* value-preserving cast of a pending
                   scalar: keep it pending */
                e_type = t;
                e_lval = 0;
                e_addr = 0;
                e_simple = 1;
                return e_type;
            }
            gen_rvalue();
            convert_type(e_type, t);
            set_result(t);
            return e_type;
        }
        pp_pos = save_pos;
        cur_line = save_line;
        next_tok();
    }
    return postfix_expr();
}

