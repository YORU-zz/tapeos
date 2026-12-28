/* cc31.c - CC: function_def, declare_global, parse_program, ,
   out_num, out_hex2, sym_value, out_sym_name */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
void bput16(int region, int idx, int v);
void pool_copy(int off, char *dst);
int ptr_type(int base);
int array_type(int base, int count);
int is_wide(int t);
int is_struct(int t);
int data_add(int b);
int find_sym_scope(char *name, int scope);
int add_sym(char *name, int type, int kind, int scope);
void pop_scope_to(int save, int keep_labels);
int new_label(void);
void def_label(int lab);
void emit(int b);
void emit16(int v);
void emit_call_name(char *name);
void emit_ix_byte(int b);
int accept(int t);
void expect(int t, char *msg);
void str_copy(char *dst, char *src);
int is_type_start(void);
int parse_type(int *unused);
int parse_declarator(int basetype, char *name, int abstract_ok);
int global_init(int t);
void statement(void);
void declare_local(int basetype, int is_static);

/* Argument slot size: wide types 4, structs their
   rounded-even size (B35, matching __pushstruct in
   the caller), everything else 2. */
static int param_slot(int t)
{
    int sz;
    if (is_wide(t))
        return 4;
    if (is_struct(t)) {
        sz = (ty_size[t] + 1) & -2;
        return sz ? sz : 2;
    }
    return 2;
}

void function_def(int sym, int ret_type)
{
    int frame_patch;
    int save_nsym;
    int param_sym[16];
    int i;
    int off;
    save_nsym = nsym;
    scope_depth = 1;
    local_off = 0;
    local_off_max = 0;
    loop_depth = 0;
    switch_depth = 0;
    cur_func_type = ret_type;
    /* Struct return (B35): a per-function static
       buffer in the data region; return copies the
       struct there and HL points at it.  Recursive
       or nested struct returns from the same
       function overwrite it, so the caller must
       copy the result out before the next call
       (assignment, initialization and argument
       passing all do). */
    ret_buf_off = -1;
    if (is_struct(ret_type)) {
        int j;
        ret_buf_off = data_len;
        for (j = 0; j < ty_size[ret_type]; j++)
            data_add(0);
    }
    in_func = 1;
    ret_label = new_label();
    sym_off[sym] = code_len;
    sym_flags[sym] = sym_flags[sym] | SF_DEFINED;
    sym_flags[sym] = sym_flags[sym] & ~SF_EXTERN;
    /* params */
    off = 4;
    i = 0;
    while (i < decl_nparam) {
        char name[64];
        int t;
        str_copy(name, decl_param_names + i * 16);
        t = decl_param_types[i];
        param_sym[i] = -1;
        if (name[0]) {
            param_sym[i] = add_sym(name, t, SY_PARAM, 1);
            sym_off[param_sym[i]] = off;
        }
        off += param_slot(t);
        i++;
    }
    /* K&R parameter declarations.  A function-pointer
       parameter declaration (int (*cmp)(void *, void *))
       parses its own parameter list at depth 0 and would
       publish it over decl_param_*; save and restore the
       declared function's list around the loop. */
    {
        int save_nparam;
        int save_types[16];
        save_nparam = decl_nparam;
        i = 0;
        while (i < 16) {
            save_types[i] = decl_param_types[i];
            i++;
        }
        while (is_type_start()) {
        int bt;
        bt = parse_type(0);
        while (1) {
            char name[64];
            int t;
            int s;
            name[0] = 0;
            t = parse_declarator(bt, name, 0);
            if (ty_kind[t] == TY_ARRAY)
                t = ptr_type(ty_base[t]);
            if (ty_kind[t] == TY_FUNC)
                t = ptr_type(t);
            s = find_sym_scope(name, 1);
            if (s >= 0)
                sym_type[s] = t;
            if (!accept(','))
                break;
        }
        expect(';', "expected ; in K&R params");
        }
        decl_nparam = save_nparam;
        i = 0;
        while (i < 16) {
            decl_param_types[i] = save_types[i];
            i++;
        }
    }
    /* recompute param offsets (K&R types) */
    off = 4;
    i = 0;
    while (i < decl_nparam) {
        if (param_sym[i] >= 0) {
            sym_off[param_sym[i]] = off;
            off += param_slot(sym_type[param_sym[i]]);
        } else {
            off += param_slot(decl_param_types[i]);
        }
        i++;
    }
    /* prologue: call __enter; dw frame_size.
       The peephole pass special-cases this call
       (enter_reloc_at) so the DW bytes are not
       decoded as code: frame 0 read as NOP NOP,
       frame 24 as JR +0 whose displacement the
       pass then patched after deletions -- a
       latent corruption the optimizer work
       exposed.  Marking the DW with kind-73
       relocs instead pushed near-limit TUs
       (tclas4) over the relocation cap. */
    emit_call_name("__enter");
    frame_patch = code_len;
    emit(0);
    emit(0);
    if (!accept('{'))
        error("expected function body");
    else {
        int save_local;
        save_local = local_off;
        scope_depth++;
        while (tok != '}' && tok != TK_EOF) {
            if (is_type_start()) {
                int bt;
                bt = parse_type(0);
                if (accept(';'))
                    continue;
                declare_local(bt, decl_is_static);
            } else {
                statement();
            }
        }
        expect('}', "expected }");
        scope_depth--;
        local_off = save_local;
    }
    def_label(ret_label);
    emit_call_name("__leave");
    if (!gen_off)
        bput16(RG_CODE, frame_patch, local_off_max);
    pop_scope_to(save_nsym, 0);
    scope_depth = 0;
    in_func = 0;
}

void declare_global(int basetype, int is_static, int is_extern)
{
    while (1) {
        char name[64];
        int t;
        int s;
        name[0] = 0;
        decl_nparam = 0;
        t = parse_declarator(basetype, name, 0);
        if (decl_is_typedef) {
            s = add_sym(name, t, SY_TYPEDEF, 0);
            if (!accept(','))
                break;
            continue;
        }
        if (ty_kind[t] == TY_FUNC) {
            s = find_sym_scope(name, 0);
            if (s < 0)
                s = add_sym(name, t, SY_FUNC, 0);
            sym_type[s] = t;
            if (is_static)
                sym_flags[s] =
                    sym_flags[s] | SF_STATIC;
            if (tok == '{' || is_type_start()) {
                function_def(s, ty_base[t]);
                return;
            }
            if (!(sym_flags[s] & SF_DEFINED))
                sym_flags[s] = sym_flags[s] | SF_EXTERN;
            if (!accept(','))
                break;
            continue;
        }
        s = find_sym_scope(name, 0);
        if (s < 0)
            s = add_sym(name, t, SY_GLOBAL, 0);
        if (ty_kind[t] != TY_ARRAY ||
            ty_count[t] >= 0)
            sym_type[s] = t;
        if (is_static)
            sym_flags[s] = sym_flags[s] | SF_STATIC;
        if (accept('=')) {
            int emitted;
            sym_off[s] = data_len;
            emitted = global_init(t);
            if (ty_kind[t] == TY_ARRAY && ty_count[t] < 0) {
                int n;
                n = emitted / ty_size[ty_base[t]];
                sym_type[s] = array_type(ty_base[t], n);
            }
            sym_flags[s] = sym_flags[s] | SF_DEFINED;
            sym_flags[s] = sym_flags[s] & ~SF_BSS;
        } else if (is_extern) {
            if (!(sym_flags[s] & SF_DEFINED))
                sym_flags[s] = sym_flags[s] | SF_EXTERN;
        } else if (!(sym_flags[s] & SF_DEFINED)) {
            if (ty_kind[t] == TY_ARRAY && ty_count[t] < 0)
                error("array size unknown");
            sym_off[s] = -1 - bss_len;
            bss_len += (ty_size[t] + 1) & -2;
            sym_flags[s] = sym_flags[s] | SF_BSS | SF_DEFINED;
        }
        if (!accept(','))
            break;
    }
    expect(';', "expected ; after declaration");
}

void parse_program(void)
{
    while (tok != TK_EOF) {
        int bt;
        if (accept(';'))
            continue;
        bt = parse_type(0);
        if (bt < 0) {
            /* implicit int function/variable */
            bt = 3;
            decl_is_static = 0;
            decl_is_extern = 0;
            decl_is_typedef = 0;
        }
        if (accept(';'))
            continue;
        declare_global(bt, decl_is_static, decl_is_extern);
    }
}

/* ---- TOSOBJ writer ---- */
void out_num(int n)
{
    char buf[8];
    int i;
    if (n < 0) {
        pf_write_putc('-');
        n = -n;
    }
    i = 0;
    if (n == 0)
        buf[i++] = '0';
    while (n > 0) {
        buf[i++] = '0' + n % 10;
        n = n / 10;
    }
    while (i > 0) {
        i--;
        pf_write_putc(buf[i]);
    }
}

void out_hex2(int v)
{
    char *digits;
    digits = "0123456789ABCDEF";
    pf_write_putc(digits[(v >> 4) & 15]);
    pf_write_putc(digits[v & 15]);
}

int sym_value(int s)
{
    if (sym_kind[s] == SY_FUNC)
        return sym_off[s];
    if (sym_flags[s] & SF_BSS)
        return code_len + data_len + (-sym_off[s] - 1);
    return code_len + sym_off[s];
}

void out_sym_name(int s)
{
    char name[64];
    int i;
    pool_copy(sym_name[s], name);
    if (sym_flags[s] & SF_STATIC) {
        pf_write_putc('S');
        out_num(sym_name[s]);
        pf_write_putc('_');
        i = 0;
        while (name[i] && i < 12) {
            pf_write_putc(name[i]);
            i++;
        }
    } else {
        i = 0;
        while (name[i] && i < 18) {
            pf_write_putc(name[i]);
            i++;
        }
    }
}

