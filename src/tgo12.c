/* tgo12.c - Tiny Go func decl/go/defer/if. */
#include "tgo.h"
static void parse_params(void)
{
    char pending[8][64];
    int np, i;
    np = 0;
    expect_sym("(");
    while (!is_sym(")") && tok != T_EOF) {
        if (accept_sym(",")) continue;
        if (accept_sym("...")) {
            parse_type_zero();
            for (i = 0; i < np; i++) alloc_local(pending[i]);
            np = 0;
            continue;
        }
        if (is_sym("[") || is_sym("*") || is_sym("<-")) {
            parse_type_zero();
            for (i = 0; i < np; i++) alloc_local(pending[i]);
            np = 0;
            continue;
        }
        if (tok == T_ID) {
            char name[64];
            copy_tok(name);
            /* type name with pending names? */
            if (np > 0 && (s_eq(name, "int") ||
                s_eq(name, "string") || s_eq(name, "bool") ||
                s_eq(name, "byte") || s_eq(name, "rune") ||
                s_eq(name, "float64") || s_eq(name, "error") ||
                s_eq(name, "any") || s_eq(name, "chan") ||
                s_eq(name, "map") || s_eq(name, "uint") ||
                s_eq(name, "int64"))) {
                parse_type_zero();
                for (i = 0; i < np; i++) alloc_local(pending[i]);
                np = 0;
                continue;
            }
            next_tok();
            if (np < 8) {
                for (i = 0; name[i]; i++) pending[np][i] = name[i];
                pending[np][i] = 0;
                np++;
            }
            /* if next starts a type, consume it */
            if (is_sym("[") || is_sym("*") || is_sym("<-") ||
                (tok == T_ID && (s_eq(toktext, "int") ||
                 s_eq(toktext, "string") ||
                 s_eq(toktext, "bool") ||
                 s_eq(toktext, "byte") ||
                 s_eq(toktext, "rune") ||
                 s_eq(toktext, "float64") ||
                 s_eq(toktext, "error") ||
                 s_eq(toktext, "any") ||
                 s_eq(toktext, "chan") ||
                 s_eq(toktext, "map") ||
                 s_eq(toktext, "uint") ||
                 s_eq(toktext, "int64")))) {
                parse_type_zero();
                for (i = 0; i < np; i++) alloc_local(pending[i]);
                np = 0;
            }
            continue;
        }
        next_tok();
    }
    expect_sym(")");
    for (i = 0; i < np; i++) alloc_local(pending[i]);
}
static void parse_results(void)
{
    if (is_sym("{")) return;
    if (is_sym("(")) { skip_balanced("(", ")"); return; }
    parse_type_zero();
}

int parse_func_literal(void)
{
    char name[64];
    int fi, jmp, i;
    if (in_init) seterr("func literal in global init");
    accept_id("func");
    name[0] = '$'; name[1] = 'a';
    name[2] = '0' + (anon_counter / 10);
    name[3] = '0' + (anon_counter % 10);
    name[4] = 0;
    anon_counter++;
    fi = find_func(name);
    jmp = emit(OP_JMP, 0);
    funcpc[fi] = cur_pc();
    save_locals();
    nloc = 0; curdepth = 0;
    ncap = 0; in_anon = 1;
    parse_params();
    funcnarg[fi] = nloc;
    parse_results();
    parse_block();
    emit(OP_PUSHNIL, 0);
    emit(OP_RET, 0);
    in_anon = 0;
    restore_locals();
    patch(jmp, cur_pc());
    if (ncap > 0) {
        int k;
        for (k = 0; k < ncap; k++)
            emit(OP_LOADL, capslot[k]);
        emit(OP_CLOSURE, fi * 16 + ncap);
    } else {
        emit(OP_PUSHF, fi);
    }
    (void)i;
    return fi;
}

void parse_func_decl(void)
{
    char name[64];
    int fi;
    accept_id("func");
    if (is_sym("(")) {
        /* receiver: method, callable as plain func
         * (receiver not bound; documented) */
        skip_balanced("(", ")");
    }
    expect_id();
    copy_tok(name);
    next_tok();
    fi = find_func(name);
    funcpc[fi] = cur_pc();
    nloc = 0; curdepth = 0;
    parse_params();
    funcnarg[fi] = nloc;
    parse_results();
    parse_block();
    emit(OP_PUSHNIL, 0);
    emit(OP_RET, 0);
    nloc = 0; curdepth = 0;
}

/* go / defer call statement; keyword consumed */
void parse_go_defer(int isdefer)
{
    char name[64];
    int argc;
    if (is_id("func")) {
        parse_func_literal();
        parse_call_args(&argc);
        if (isdefer) emit(OP_DEFER, argc);
        else emit(OP_GOIND, argc);
        return;
    }
    if (tok == T_ID) {
        copy_tok(name);
        lex_mark();
        next_tok();
        if (isdefer && s_eq(name, "fmt") && is_sym(".")) {
            next_tok();
            if (is_id("Println") || is_id("Print")) {
                int nl;
                nl = is_id("Println");
                next_tok();
                emit(OP_PUSHF, nl ? -1 : -3);
                parse_call_args(&argc);
                emit(OP_DEFER, argc);
                return;
            }
        }
        if (isdefer && s_eq(name, "close") && is_sym("(")) {
            emit(OP_PUSHF, -2);
            parse_call_args(&argc);
            emit(OP_DEFER, argc);
            return;
        }
        lex_rewind();
        copy_tok(name);
        lex_mark();
        next_tok();
        if (is_sym("(") && find_local(name) < 0 &&
            !s_eq(name, "print") && !s_eq(name, "println") &&
            !s_eq(name, "close") && !s_eq(name, "panic")) {
            int fi;
            fi = find_func(name);
            if (isdefer) emit(OP_PUSHF, fi);
            parse_call_args(&argc);
            if (isdefer) emit(OP_DEFER, argc);
            else emit(OP_GO, fi * 16 + argc);
            return;
        }
        lex_rewind();
    }
    if (is_id("func")) {
        parse_func_literal();
        parse_call_args(&argc);
        if (isdefer) emit(OP_DEFER, argc);
        else emit(OP_GOIND, argc);
        return;
    }
    if (tok == T_ID) {
        /* func variable */
        copy_tok(name);
        next_tok();
        load_name(name);
        parse_call_args(&argc);
        if (isdefer) emit(OP_DEFER, argc);
        else emit(OP_GOIND, argc);
        return;
    }
    errline = tokline;
    seterr("go/defer: call expected");
    (void)argc;
}

void parse_if(void)
{
    int jz, jmp;
    accept_id("if");
    push_scope();
    if (scan_has_semi()) {
        parse_stmt();
        expect_sym(";");
    }
    parse_expr();
    jz = emit(OP_JZ, 0);
    parse_block();
    if (accept_id("else")) {
        jmp = emit(OP_JMP, 0);
        patch(jz, cur_pc());
        if (is_id("if")) parse_if();
        else parse_block();
        patch(jmp, cur_pc());
    } else {
        patch(jz, cur_pc());
    }
    pop_scope();
}

