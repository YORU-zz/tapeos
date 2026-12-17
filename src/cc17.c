/* cc17.c - CC: postfix_expr, const_truncate */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
void error_id(char *msg, char *id);
int is_ptr(int t);
int is_struct(int t);
int is_unsigned(int t);
int is_long(int t);
int is_float(int t);
int is_wide(int t);
int find_field(int sid, char *name);
void emit(int b);
void emit16(int v);
void emit_call_sym(int sym);
void emit_call_name(char *name);
void next_tok(void);
int accept(int t);
void set_result(int type);
void emit_ld_hl_imm(int v);
void emit_add_imm(int v);
int is_local_sym(int s);
int ix_ok(int disp, int size);
void emit_ix_helper(char *name, int disp);
void gen_addr_pending(void);
void gen_rvalue(void);
void gen_store_direct(int s, int off, int type);
int call_args(void);
void cleanup_args(int argbytes, int iswide);
int primary_expr(void);
void emit_incdec_long(int delta);
void emit_incdec_float(int delta);
void gen_incdec_discard(int delta, int step, int lt);
void postfix_subscript(void);

int postfix_expr(void)
{
    primary_expr();
    while (1) {
        if (accept('[')) {
            postfix_subscript();
            continue;
        }
        if (tok == '(') {
            int ret_type;
            int argbytes;
            e_impure++;
            if (e_sym >= 0 &&
                sym_kind[e_sym] == SY_FUNC &&
                ty_kind[e_type] == TY_FUNC) {
                int direct_sym;
                direct_sym = e_sym;
                ret_type = ty_base[e_type];
                next_tok();
                argbytes = call_args();
                emit_call_sym(direct_sym);
                cleanup_args(argbytes,
                    is_wide(ret_type));
            } else {
                gen_rvalue();
                if (is_ptr(e_type) &&
                    ty_kind[ty_base[e_type]] == TY_FUNC)
                    ret_type = ty_base[ty_base[e_type]];
                else
                    ret_type = 3;
                emit(0xE5);
                next_tok();
                argbytes = call_args();
                emit_ld_hl_imm(argbytes);
                emit(0x39);
                emit(0x7E);
                emit(0x23);
                emit(0x66);
                emit(0x6F);
                emit_call_name("__callhl");
                cleanup_args(argbytes + 2,
                    is_wide(ret_type));
            }
            set_result(ret_type);
            continue;
        }
        if (tok == '.' || tok == TK_ARROW) {
            int arrow;
            int sid;
            int f;
            int st;
            arrow = tok == TK_ARROW;
            next_tok();
            if (arrow) {
                gen_rvalue();
                st = is_ptr(e_type) ? ty_base[e_type] :
                    e_type;
            } else {
                st = e_type;
            }
            if (!is_struct(st)) {
                error("member of non-struct");
                sid = 0;
            } else
                sid = ty_count[st];
            if (tok != TK_ID) {
                error("expected member name");
                f = -1;
            } else {
                f = find_field(sid, tok_id);
                if (f < 0)
                    error_id("no such member: ", tok_id);
                next_tok();
            }
            if (!arrow && e_pending &&
                is_struct(e_type)) {
                if (f >= 0) {
                    e_off += fld_off[f];
                    e_type = fld_type[f];
                    e_bit = fld_bit[f];
                }
                e_lval = 1;
                e_addr = 0;
                e_simple = 1;
                continue;
            }
            if (!arrow) {
                if (!e_lval)
                    error(". on non-lvalue");
                gen_addr_pending();
            }
            if (f >= 0) {
                emit_add_imm(fld_off[f]);
                set_result(fld_type[f]);
                e_bit = fld_bit[f];
            } else {
                set_result(3);
            }
            e_lval = 1;
            continue;
        }
        if (tok == TK_INC || tok == TK_DEC) {
            int delta;
            int step;
            int lt;
            delta = tok == TK_INC ? 1 : -1;
            inc_start = prim_start;
            next_tok();
            inc_end = tok_pos;
            e_impure++;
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
                continue;
            }
            if (e_pending && e_bit < 0 &&
                !is_struct(lt) &&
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
                        "__ixincv" : "__ixdecv",
                        sym_off[s] + off);
                    set_result(lt);
                    continue;
                }
                gen_rvalue();
                if (is_wide(lt)) {
                    emit(0xD5);
                    emit(0xE5);
                    if (is_float(lt))
                        emit_incdec_float(delta);
                    else
                        emit_incdec_long(delta);
                    gen_store_direct(s, off, lt);
                    emit(0xE1);
                    emit(0xD1);
                } else {
                    emit(0xE5);
                    emit_add_imm(delta * step);
                    gen_store_direct(s, off, lt);
                    emit(0xE1);
                }
                set_result(lt);
                continue;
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
            if (is_wide(lt)) {
                emit(0xD5);
                emit(0xE5);
                if (is_float(lt))
                    emit_incdec_float(delta);
                else
                    emit_incdec_long(delta);
                emit_call_name("__lstore_post");
            } else if (e_bit >= 0) {
                emit(0xE5);
                emit(delta > 0 ? 0x23 : 0x2B);
                emit(0x01);
                emit16(e_bit);
                emit_call_name("__bf_put2");
            } else {
                emit(0xE5);
                emit_add_imm(delta * step);
                emit(0xC1);
                emit(0xD1);
                if (ty_size[lt] == 1) {
                    emit(0x7D);
                    emit(0x12);
                } else {
                    emit(0x7D);
                    emit(0x12);
                    emit(0x13);
                    emit(0x7C);
                    emit(0x12);
                }
                emit(0x60);
                emit(0x69);
            }
            set_result(lt);
            continue;
        }
        break;
    }
    return e_type;
}

int const_truncate(int v, int t)
{
    if (ty_size[t] == 1) {
        v = v & 255;
        if (ty_kind[t] == TY_CHAR && v >= 128)
            v -= 256;
    } else if (ty_size[t] == 2) {
        v = v & 65535;
        if (!is_unsigned(t) && !is_ptr(t) &&
            v >= 32768)
            v -= 65536;
    }
    return v;
}

