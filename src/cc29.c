/* cc29.c - CC: statement, compound, local_zero */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int find_sym_scope(char *name, int scope);
int add_sym(char *name, int type, int kind, int scope);
void pop_scope_to(int save, int keep_labels);
int new_label(void);
void def_label(int lab);
void add_reloc(int off, int sym, int add, int kind);
void emit(int b);
void emit16(int v);
void emit_call_name(char *name);
void next_tok(void);
int accept(int t);
void expect(int t, char *msg);
int tok_is(char *s);
void str_copy(char *dst, char *src);
int is_type_start(void);
int parse_type(int *unused);
int const_expr(void);
void emit_jp_cc(int lab, int jp_op, int jr_op);
void emit_jp_label(int lab);
void emit_ld_hl_imm(int v);
void emit_add_imm(int v);
int convert_type(int from, int to);
int is_float(int t);
int is_struct(int t);
void emit_reloc(int sym, int add);
void gen_sym_addr(int s);
void gen_rvalue(void);
void parse_condition(int lab, int jump_if_zero);
int expr(void);
void parse_discard_expr(void);
void compound(void);
void declare_local(int basetype, int is_static);

void statement(void)
{
    if (accept('{')) {
        compound();
        return;
    }
    if (accept(';'))
        return;
    if (tok_is("if")) {
        int lelse;
        int lend;
        next_tok();
        expect('(', "if needs (");
        lelse = new_label();
        lend = new_label();
        parse_condition(lelse, 1);
        expect(')', "expected )");
        statement();
        if (tok_is("else")) {
            next_tok();
            emit_jp_label(lend);
            def_label(lelse);
            statement();
            def_label(lend);
        } else {
            def_label(lelse);
        }
        return;
    }
    if (tok_is("while")) {
        int ltop;
        int lend;
        next_tok();
        ltop = new_label();
        lend = new_label();
        def_label(ltop);
        expect('(', "while needs (");
        parse_condition(lend, 1);
        expect(')', "expected )");
        if (loop_depth < 16) {
            brk_stack[loop_depth] = lend;
            cont_stack[loop_depth] = ltop;
            loop_depth++;
        }
        statement();
        loop_depth--;
        emit_jp_label(ltop);
        def_label(lend);
        return;
    }
    if (tok_is("do")) {
        int ltop;
        int lcond;
        int lend;
        next_tok();
        ltop = new_label();
        lcond = new_label();
        lend = new_label();
        def_label(ltop);
        if (loop_depth < 16) {
            brk_stack[loop_depth] = lend;
            cont_stack[loop_depth] = lcond;
            loop_depth++;
        }
        statement();
        loop_depth--;
        def_label(lcond);
        if (!tok_is("while"))
            error("do needs while");
        else
            next_tok();
        expect('(', "while needs (");
        parse_condition(ltop, 0);
        expect(')', "expected )");
        expect(';', "expected ;");
        def_label(lend);
        return;
    }
    if (tok_is("for")) {
        int ltop;
        int lbody;
        int lstep;
        int lend;
        int step_pos;
        int step_line;
        int save_nsym;
        int save_local;
        save_nsym = nsym;
        save_local = local_off;
        scope_depth++;
        next_tok();
        expect('(', "for needs (");
        if (tok != ';') {
            if (is_type_start()) {
                int bt;
                bt = parse_type(0);
                declare_local(bt, decl_is_static);
            } else {
                expr();
                expect(';', "expected ; in for");
            }
        } else {
            next_tok();
        }
        ltop = new_label();
        lbody = new_label();
        lstep = new_label();
        lend = new_label();
        def_label(ltop);
        if (tok != ';')
            parse_condition(lend, 1);
        expect(';', "expected ; in for");
        emit_jp_label(lbody);
        step_pos = tok_pos;
        step_line = tok_line;
        if (tok != ')') {
            int depth;
            depth = 0;
            while (tok != TK_EOF) {
                if (tok == '(' || tok == '[')
                    depth++;
                if (tok == ')' || tok == ']') {
                    if (depth == 0)
                        break;
                    depth--;
                }
                next_tok();
            }
        }
        expect(')', "expected ) in for");
        def_label(lbody);
        if (loop_depth < 16) {
            brk_stack[loop_depth] = lend;
            cont_stack[loop_depth] = lstep;
            loop_depth++;
        }
        statement();
        loop_depth--;
        def_label(lstep);
        /* step expression, rescanned; the token after
           the body is restored by its start position */
        {
            int save_pos;
            int save_line;
            save_pos = tok_pos;
            save_line = tok_line;
            pp_pos = step_pos;
            cur_line = step_line;
            next_tok();
            if (tok != ')')
                parse_discard_expr();
            pp_pos = save_pos;
            cur_line = save_line;
            next_tok();
        }
        emit_jp_label(ltop);
        def_label(lend);
        scope_depth--;
        pop_scope_to(save_nsym, 1);
        local_off = save_local;
        return;
    }
    if (tok_is("switch")) {
        int ltest;
        int lend;
        int save_depth;
        int save_default;
        int save_break;
        next_tok();
        expect('(', "switch needs (");
        expr();
        gen_rvalue();
        if (is_float(e_type)) {
            error("switch on float");
            convert_type(e_type, 3);
        }
        expect(')', "expected )");
        emit(0xE5);
        ltest = new_label();
        lend = new_label();
        emit_jp_label(ltest);
        save_depth = switch_depth;
        save_default = switch_default;
        save_break = switch_break;
        switch_default = -1;
        switch_break = lend;
        if (loop_depth < 16) {
            brk_stack[loop_depth] = lend;
            cont_stack[loop_depth] =
                loop_depth > 0 ? cont_stack[loop_depth - 1] : -1;
            loop_depth++;
        }
        statement();
        loop_depth--;
        emit_jp_label(lend);
        def_label(ltest);
        emit(0xE1);
        {
            int i;
            i = save_depth;
            while (i < switch_depth) {
                emit_call_name("__swcmp");
                add_reloc(code_len, -10000, 0, 73);
                emit(switch_vals[i] & 255);
                add_reloc(code_len, -10000, 0, 73);
                emit((switch_vals[i] >> 8) & 255);
                emit_jp_cc(switch_labels[i], 0xCA, 0x28);
                i++;
            }
        }
        if (switch_default >= 0)
            emit_jp_label(switch_default);
        else
            emit_jp_label(lend);
        def_label(lend);
        switch_depth = save_depth;
        switch_default = save_default;
        switch_break = save_break;
        return;
    }
    if (tok_is("case")) {
        int v;
        int lab;
        next_tok();
        v = const_expr();
        expect(':', "case needs :");
        lab = new_label();
        def_label(lab);
        if (switch_depth < 64) {
            switch_vals[switch_depth] = v;
            switch_labels[switch_depth] = lab;
            switch_depth++;
        }
        statement();
        return;
    }
    if (tok_is("default")) {
        int lab;
        next_tok();
        expect(':', "default needs :");
        lab = new_label();
        def_label(lab);
        switch_default = lab;
        statement();
        return;
    }
    if (tok_is("break")) {
        next_tok();
        expect(';', "expected ;");
        if (loop_depth > 0)
            emit_jp_label(brk_stack[loop_depth - 1]);
        else
            error("break outside loop");
        return;
    }
    if (tok_is("continue")) {
        next_tok();
        expect(';', "expected ;");
        if (loop_depth > 0 && cont_stack[loop_depth - 1] >= 0)
            emit_jp_label(cont_stack[loop_depth - 1]);
        else
            error("continue outside loop");
        return;
    }
    if (tok_is("return")) {
        next_tok();
        if (tok != ';') {
            expr();
            gen_rvalue();
            if (is_struct(cur_func_type) &&
                is_struct(e_type)) {
                /* Struct return (B35): copy into the
                   per-function static buffer (see
                   cc31.c); HL ends pointing at it,
                   which is what assignment,
                   initialization and struct argument
                   passing consume. */
                emit(0xEB);     /* ex de,hl */
                emit(0x21);     /* ld hl, ret_buf */
                emit_reloc(-10000, ret_buf_off);
                emit(0xEB);     /* ex de,hl */
                emit(0x01);     /* ld bc, size */
                emit16(ty_size[cur_func_type]);
                emit_call_name("__memcpy");
            } else
                convert_type(e_type, cur_func_type);
        }
        expect(';', "expected ;");
        emit_jp_label(ret_label);
        return;
    }
    if (tok_is("goto")) {
        char name[64];
        int s;
        next_tok();
        if (tok != TK_ID) {
            error("goto needs label");
        } else {
            str_copy(name, tok_id);
            next_tok();
            s = find_sym_scope(name, 99);
            if (s < 0) {
                s = add_sym(name, 3, SY_LABEL, 99);
                sym_val[s] = new_label();
            }
            emit_jp_label(sym_val[s]);
        }
        expect(';', "expected ;");
        return;
    }
    if (tok == TK_ID) {
        int save_pos;
        int save_line;
        char name[64];
        save_pos = tok_pos;
        save_line = cur_line;
        str_copy(name, tok_id);
        next_tok();
        if (accept(':')) {
            int s;
            s = find_sym_scope(name, 99);
            if (s < 0) {
                s = add_sym(name, 3, SY_LABEL, 99);
                sym_val[s] = new_label();
            }
            def_label(sym_val[s]);
            sym_flags[s] = SF_DEFINED;
            statement();
            return;
        }
        pp_pos = save_pos;
        cur_line = save_line;
        next_tok();
    }
    parse_discard_expr();
    expect(';', "expected ;");
}

void compound(void)
{
    int save_nsym;
    int save_local;
    save_nsym = nsym;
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
    pop_scope_to(save_nsym, 1);
    local_off = save_local;
}

void local_zero(int sym, int off, int size)
{
    if (size <= 0)
        return;
    gen_sym_addr(sym);
    emit_add_imm(off);
    emit(0xEB);
    emit_ld_hl_imm(0);
    emit(0x01);
    emit16(size);
    emit_call_name("__memset");
}

