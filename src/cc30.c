/* cc30.c - CC: local_init_at, local_init, count_init_elems, ,
   declare_local */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int array_type(int base, int count);
int is_struct(int t);
int find_sym_scope(char *name, int scope);
int add_sym(char *name, int type, int kind, int scope);
void emit(int b);
void emit16(int v);
void emit_reloc(int sym, int add);
void emit_call_name(char *name);
int data_add(int b);
void next_tok(void);
int accept(int t);
void expect(int t, char *msg);
int parse_declarator(int basetype, char *name, int abstract_ok);
int global_init(int t);
void emit_add_imm(int v);
int convert_type(int from, int to);
void gen_sym_addr(int s);
void gen_rvalue(void);
void gen_store_direct(int s, int off, int type);
void gen_store_from_stack(int type);
int assign_expr(void);
void local_zero(int sym, int off, int size);

void local_init_at(int sym, int off, int t, int bit)
{
    if (accept('{')) {
        if (ty_kind[t] == TY_ARRAY) {
            int i;
            i = 0;
            while (tok != '}' && tok != TK_EOF) {
                local_init_at(sym,
                    off + i * ty_size[ty_base[t]],
                    ty_base[t], -1);
                i++;
                if (!accept(','))
                    break;
                if (tok == '}')
                    break;
            }
            expect('}', "expected }");
            if (ty_count[t] > i)
                local_zero(sym,
                    off + i * ty_size[ty_base[t]],
                    (ty_count[t] - i) *
                    ty_size[ty_base[t]]);
            return;
        }
        if (is_struct(t)) {
            int sid;
            int f;
            local_zero(sym, off, ty_size[t]);
            sid = ty_count[t];
            f = st_fstart[sid];
            while (tok != '}' && tok != TK_EOF &&
                f < st_fstart[sid] + st_fcount[sid]) {
                local_init_at(sym, off + fld_off[f],
                    fld_type[f], fld_bit[f]);
                f++;
                if (!accept(','))
                    break;
                if (tok == '}')
                    break;
            }
            expect('}', "expected }");
            return;
        }
        local_init_at(sym, off, t, bit);
        expect('}', "expected }");
        return;
    }
    if (ty_kind[t] == TY_ARRAY &&
        ty_kind[ty_base[t]] == TY_CHAR &&
        tok == TK_STR) {
        int soff;
        int i;
        int n;
        soff = data_len;
        i = 0;
        while (i < tok_str_len) {
            data_add(tok_str[i] & 255);
            i++;
        }
        data_add(0);
        n = tok_str_len + 1;
        if (ty_count[t] > 0 && n > ty_count[t])
            n = ty_count[t];
        gen_sym_addr(sym);
        emit_add_imm(off);
        emit(0xEB);
        emit(0x21);
        emit_reloc(-10000, soff);
        emit(0x01);
        emit16(n);
        emit_call_name("__memcpy");
        if (ty_count[t] > n)
            local_zero(sym, off + n, ty_count[t] - n);
        next_tok();
        return;
    }
    if (bit >= 0) {
        gen_sym_addr(sym);
        emit_add_imm(off);
        emit(0xE5);
        assign_expr();
        gen_rvalue();
        convert_type(e_type, t);
        e_bit = bit;
        gen_store_from_stack(t);
        return;
    }
    assign_expr();
    gen_rvalue();
    if (is_struct(t)) {
        emit(0xE5);
        gen_sym_addr(sym);
        emit_add_imm(off);
        emit(0xEB);
        emit(0xE1);
        emit(0x01);
        emit16(ty_size[t]);
        emit_call_name("__memcpy");
    } else {
        convert_type(e_type, t);
        gen_store_direct(sym, off, t);
    }
}

void local_init(int sym, int t)
{
    local_init_at(sym, 0, t, -1);
}

/* tok is '=': count initializer elements for an
   unsized local array, without consuming anything */
int count_init_elems(int t)
{
    int save_pos;
    int save_line;
    int count;
    save_pos = tok_pos;
    save_line = tok_line;
    count = -1;
    next_tok();
    if (tok == TK_STR &&
        ty_kind[ty_base[t]] == TY_CHAR) {
        count = tok_str_len + 1;
    } else if (tok == '{') {
        int depth;
        int commas;
        int any;
        int trailing;
        depth = 0;
        commas = 0;
        any = 0;
        trailing = 0;
        while (tok != TK_EOF) {
            if (tok == '{') {
                depth++;
                if (depth > 1)
                    any = 1;
                trailing = 0;
            } else if (tok == '}') {
                depth--;
                if (depth == 0)
                    break;
                trailing = 0;
            } else if (tok == ',' && depth == 1) {
                commas++;
                trailing = 1;
            } else {
                any = 1;
                trailing = 0;
            }
            next_tok();
        }
        count = commas + (any && !trailing ? 1 : 0);
        if (count == 0)
            count = 1;
    }
    pp_pos = save_pos;
    cur_line = save_line;
    next_tok();
    return count;
}

void declare_local(int basetype, int is_static)
{
    while (1) {
        char name[64];
        int t;
        int s;
        name[0] = 0;
        t = parse_declarator(basetype, name, 0);
        if (decl_is_typedef) {
            s = add_sym(name, t, SY_TYPEDEF,
                scope_depth);
        } else if (ty_kind[t] == TY_FUNC) {
            s = find_sym_scope(name, 0);
            if (s < 0)
                s = add_sym(name, t, SY_FUNC, 0);
            if (!(sym_flags[s] & SF_DEFINED))
                sym_flags[s] =
                    sym_flags[s] | SF_EXTERN;
        } else if (decl_is_extern) {
            s = find_sym_scope(name, 0);
            if (s < 0) {
                s = add_sym(name, t, SY_GLOBAL, 0);
                sym_flags[s] = SF_EXTERN;
            }
        } else if (is_static) {
            s = add_sym(name, t, SY_GLOBAL, scope_depth);
            sym_flags[s] = SF_STATIC;
            if (accept('=')) {
                int emitted;
                sym_off[s] = data_len;
                emitted = global_init(t);
                if (ty_kind[t] == TY_ARRAY &&
                    ty_count[t] < 0)
                    sym_type[s] = array_type(
                        ty_base[t],
                        emitted / ty_size[ty_base[t]]);
                sym_flags[s] =
                    sym_flags[s] | SF_DEFINED;
            } else {
                if (ty_kind[t] == TY_ARRAY &&
                    ty_count[t] < 0)
                    error("array size unknown");
                sym_off[s] = -1 - bss_len;
                bss_len += (ty_size[t] + 1) & -2;
                sym_flags[s] = sym_flags[s] |
                    SF_BSS | SF_DEFINED;
            }
        } else {
            int size;
            if (ty_kind[t] == TY_ARRAY &&
                ty_count[t] < 0 && tok == '=') {
                int n;
                n = count_init_elems(t);
                if (n > 0)
                    t = array_type(ty_base[t], n);
            }
            size = ty_size[t];
            if (ty_kind[t] == TY_ARRAY &&
                ty_count[t] < 0)
                error("array size unknown");
            if (size < 2)
                size = 2;
            local_off += (size + 1) & -2;
            if (local_off > local_off_max)
                local_off_max = local_off;
            s = add_sym(name, t, SY_LOCAL, scope_depth);
            sym_off[s] = -local_off;
            if (accept('='))
                local_init(s, t);
        }
        if (!accept(','))
            break;
    }
    expect(';', "expected ; after declaration");
}

