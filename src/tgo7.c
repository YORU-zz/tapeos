/* tgo7.c - Tiny Go for/switch/select/stmt. */
#include "tgo.h"
static void parse_for(void)
{
    int savebreak, savecont, i;
    accept_id("for");
    push_scope();
    savebreak = nbreak; savecont = ncont;
    loop_depth++;
    if (is_sym("{")) {
        int top;
        top = cur_pc();
        parse_block();
        emit(OP_JMP, top);
        for (i = savecont; i < ncont; i++) patch(cont_patches[i], top);
    } else if (is_id("range") || scan_stmt_form() == 1) {
        /* maybe range form: check by scanning */
        int isrange;
        isrange = 0;
        lex_mark();
        if (is_id("range")) isrange = 1;
        else {
            while (tok == T_ID) {
                next_tok();
                if (!accept_sym(",")) break;
            }
            if (is_sym(":=") || is_sym("=")) {
                next_tok();
                if (is_id("range")) isrange = 1;
            }
        }
        lex_rewind();
        if (isrange) {
            char names[2][64];
            int nn, declare, iter_slot, idx_slot, top, jz;
            char tname[64];
            nn = 0; declare = 1;
            if (!is_id("range")) {
                for (;;) {
                    expect_id();
                    copy_tok(names[nn]);
                    if (nn < 1) nn++;
                    else nn = 2;
                    next_tok();
                    if (!accept_sym(",")) break;
                }
                if (accept_sym("=")) declare = 0;
                else expect_sym(":=");
            }
            accept_id("range");
            parse_expr();
            tname[0] = '$'; tname[1] = 'r';
            tname[2] = '0' + (temp_counter % 10);
            tname[3] = 0; temp_counter++;
            iter_slot = alloc_local(tname);
            emit(OP_STOREL, iter_slot);
            tname[1] = 'i';
            idx_slot = alloc_local(tname);
            emit(OP_PUSH, 0);
            emit(OP_STOREL, idx_slot);
            top = cur_pc();
            emit(OP_LOADL, iter_slot);
            emit(OP_LOADL, idx_slot);
            emit(OP_RANGENEXT, 0);
            /* stack: val key ok nextidx */
            emit(OP_STOREL, idx_slot);
            jz = emit(OP_JZ, 0);
            if (nn == 2) {
                store_name(names[0], declare, 0);
                store_name(names[1], declare, 0);
            } else if (nn == 1) {
                emit(OP_POP, 0); /* key */
                store_name(names[0], declare, 0);
            } else {
                emit(OP_POP, 0);
                emit(OP_POP, 0);
            }
            parse_block();
            emit(OP_JMP, top);
            patch(jz, cur_pc());
            /* val/key remain on stack at exit;
             * break lands here too (stack clean) */
            for (i = savebreak; i < nbreak; i++)
                patch(break_patches[i], cur_pc());
            nbreak = savebreak;
            emit(OP_POP, 0);
            emit(OP_POP, 0);
            for (i = savecont; i < ncont; i++)
                patch(cont_patches[i], top);
            goto done;
        }
        /* fall through to init;cond;post */
        goto three_part;
    } else {
        /* cond-only or three-part with init stmt */
        if (scan_has_semi()) goto three_part;
        {
            int top, jz;
            top = cur_pc();
            parse_expr();
            jz = emit(OP_JZ, 0);
            parse_block();
            emit(OP_JMP, top);
            patch(jz, cur_pc());
            for (i = savecont; i < ncont; i++)
                patch(cont_patches[i], top);
            goto done;
        }
    }
    goto done;
three_part:
    {
        int lcond, jz, jmpbody, lpost;
        if (!is_sym(";")) parse_stmt();
        expect_sym(";");
        lcond = cur_pc();
        if (is_sym(";")) emit(OP_PUSHB, 1);
        else parse_expr();
        expect_sym(";");
        jz = emit(OP_JZ, 0);
        jmpbody = emit(OP_JMP, 0);
        lpost = cur_pc();
        if (!is_sym("{")) parse_stmt();
        emit(OP_JMP, lcond);
        patch(jmpbody, cur_pc());
        parse_block();
        emit(OP_JMP, lpost);
        patch(jz, cur_pc());
        for (i = savecont; i < ncont; i++)
            patch(cont_patches[i], lpost);
    }
done:
    for (i = savebreak; i < nbreak; i++)
        patch(break_patches[i], cur_pc());
    nbreak = savebreak; ncont = savecont;
    loop_depth--;
    pop_scope();
}

static void parse_switch(void)
{
    int savebreak, i, temp_slot, has_expr, end_jumps[32], nend;
    char tname[64];
    accept_id("switch");
    push_scope();
    if (scan_has_semi()) {
        parse_stmt();
        expect_sym(";");
    }
    has_expr = !is_sym("{");
    temp_slot = -1;
    if (has_expr) {
        parse_expr();
        tname[0] = '$'; tname[1] = 's';
        tname[2] = '0' + (temp_counter % 10);
        tname[3] = 0; temp_counter++;
        temp_slot = alloc_local(tname);
        emit(OP_STOREL, temp_slot);
    }
    expect_sym("{");
    savebreak = nbreak;
    nend = 0;
    while (!is_sym("}") && tok != T_EOF) {
        int jz;
        if (accept_id("case")) {
            if (has_expr) {
                int first, or_jumps[16], nor, k;
                first = 1; nor = 0;
                for (;;) {
                    emit(OP_LOADL, temp_slot);
                    parse_expr();
                    emit(OP_EQ, 0);
                    if (!first) emit(OP_OR, 0);
                    first = 0;
                    if (!accept_sym(",")) break;
                }
                (void)or_jumps; (void)nor; (void)k;
            } else {
                int first;
                first = 1;
                for (;;) {
                    parse_expr();
                    if (!first) emit(OP_OR, 0);
                    first = 0;
                    if (!accept_sym(",")) break;
                }
            }
            expect_sym(":");
            jz = emit(OP_JZ, 0);
            while (!is_id("case") && !is_id("default") &&
                   !is_sym("}") && tok != T_EOF) {
                if (accept_sym(";")) continue;
                parse_stmt();
            }
            if (nend < 32) end_jumps[nend++] = emit(OP_JMP, 0);
            patch(jz, cur_pc());
        } else if (accept_id("default")) {
            int jmpover, deflabel;
            expect_sym(":");
            jmpover = emit(OP_JMP, 0);
            deflabel = cur_pc();
            while (!is_id("case") && !is_id("default") &&
                   !is_sym("}") && tok != T_EOF) {
                if (accept_sym(";")) continue;
                parse_stmt();
            }
            if (nend < 32) end_jumps[nend++] = emit(OP_JMP, 0);
            patch(jmpover, cur_pc());
            /* remember default label in a patch:
             * emit jump to it at the very end via
             * a placeholder stored in end_jumps
             * with negative marker */
            if (nend < 32) end_jumps[nend++] = -deflabel - 1;
        } else {
            errline = tokline;
            seterr("case/default expected");
            next_tok();
        }
    }
    expect_sym("}");
    /* if a default exists, fallthrough from last
     * test must jump to it: the sequential layout
     * already reaches the code after default body,
     * so emit jump to default label now */
    for (i = 0; i < nend; i++) {
        if (end_jumps[i] < 0) {
            emit(OP_JMP, -end_jumps[i] - 1);
            end_jumps[i] = -1;
        }
    }
    for (i = 0; i < nend; i++)
        if (end_jumps[i] >= 0) patch(end_jumps[i], cur_pc());
    for (i = savebreak; i < nbreak; i++)
        patch(break_patches[i], cur_pc());
    nbreak = savebreak;
    pop_scope();
}

static void parse_select(void)
{
    int savebreak, i, poll, end_jumps[32], nend, deflabel;
    accept_id("select");
    expect_sym("{");
    savebreak = nbreak;
    nend = 0; deflabel = -1;
    poll = cur_pc();
    while (!is_sym("}") && tok != T_EOF) {
        if (accept_id("case")) {
            /* classify */
            int isrecv, isassign;
            isrecv = 0; isassign = 0;
            lex_mark();
            if (is_sym("<-")) isrecv = 1;
            else if (tok == T_ID) {
                next_tok();
                if (accept_sym(",")) {
                    if (tok == T_ID) next_tok();
                }
                if (is_sym(":=") || is_sym("=")) {
                    next_tok();
                    if (is_sym("<-")) { isrecv = 1; isassign = 1; }
                }
            }
            lex_rewind();
            if (isrecv) {
                char names[2][64];
                int nn, declare, jz;
                nn = 0; declare = 1;
                if (isassign) {
                    for (;;) {
                        expect_id();
                        copy_tok(names[nn]);
                        if (nn < 1) nn++;
                        else nn = 2;
                        next_tok();
                        if (!accept_sym(",")) break;
                    }
                    if (accept_sym("=")) declare = 0;
                    else expect_sym(":=");
                }
                expect_sym("<-");
                parse_expr();
                expect_sym(":");
                emit(OP_TRYRECV, 0);
                jz = emit(OP_JZ, 0);
                if (nn == 2) {
                    store_name(names[1], declare, 0);
                    store_name(names[0], declare, 0);
                } else if (nn == 1) {
                    emit(OP_POP, 0);
                    store_name(names[0], declare, 0);
                } else {
                    emit(OP_POP, 0);
                    emit(OP_POP, 0);
                }
                while (!is_id("case") && !is_id("default") &&
                       !is_sym("}") && tok != T_EOF) {
                    if (accept_sym(";")) continue;
                    parse_stmt();
                }
                if (nend < 32) end_jumps[nend++] = emit(OP_JMP, 0);
                patch(jz, cur_pc());
                emit(OP_POP, 0);
                emit(OP_POP, 0);
            } else {
                int jz;
                parse_expr(); /* chan */
                expect_sym("<-");
                parse_expr(); /* value */
                expect_sym(":");
                emit(OP_TRYSEND, 0);
                jz = emit(OP_JZ, 0);
                while (!is_id("case") && !is_id("default") &&
                       !is_sym("}") && tok != T_EOF) {
                    if (accept_sym(";")) continue;
                    parse_stmt();
                }
                if (nend < 32) end_jumps[nend++] = emit(OP_JMP, 0);
                patch(jz, cur_pc());
            }
        } else if (accept_id("default")) {
            int jmpover;
            expect_sym(":");
            jmpover = emit(OP_JMP, 0);
            deflabel = cur_pc();
            while (!is_id("case") && !is_id("default") &&
                   !is_sym("}") && tok != T_EOF) {
                if (accept_sym(";")) continue;
                parse_stmt();
            }
            if (nend < 32) end_jumps[nend++] = emit(OP_JMP, 0);
            patch(jmpover, cur_pc());
        } else {
            errline = tokline;
            seterr("case/default expected");
            next_tok();
        }
    }
    expect_sym("}");
    if (deflabel >= 0) emit(OP_JMP, deflabel);
    else {
        emit(OP_GOSCHED, 0);
        emit(OP_JMP, poll);
    }
    for (i = 0; i < nend; i++) patch(end_jumps[i], cur_pc());
    for (i = savebreak; i < nbreak; i++)
        patch(break_patches[i], cur_pc());
    nbreak = savebreak;
}

void parse_stmt(void)
{
    if (accept_sym(";")) return;
    if (is_sym("{")) { parse_block(); return; }
    if (is_id("var")) { next_tok(); parse_var_decl(0, 0); return; }
    if (is_id("const")) { next_tok(); parse_var_decl(0, 1); return; }
    if (is_id("if")) { parse_if(); return; }
    if (is_id("for")) { parse_for(); return; }
    if (is_id("switch")) { parse_switch(); return; }
    if (is_id("select")) { parse_select(); return; }
    if (is_id("go")) { next_tok(); parse_go_defer(0); return; }
    if (is_id("defer")) { next_tok(); parse_go_defer(1); return; }
    if (is_id("return")) {
        next_tok();
        if (toknl || is_sym("}") || is_sym(";") ||
            is_id("case") || is_id("default")) {
            emit(OP_PUSHNIL, 0);
        } else {
            parse_expr();
            if (accept_sym(",")) {
                seterr("multiple return values unsupported");
                parse_expr();
                emit(OP_POP, 0);
            }
        }
        emit(OP_RET, 0);
        return;
    }
    if (is_id("break")) {
        next_tok();
        if (tok == T_ID && !toknl) {
            seterr("labels unsupported");
            next_tok();
        }
        if (nbreak < 64) break_patches[nbreak++] = emit(OP_JMP, 0);
        return;
    }
    if (is_id("continue")) {
        next_tok();
        if (tok == T_ID && !toknl) {
            seterr("labels unsupported");
            next_tok();
        }
        if (ncont < 64) cont_patches[ncont++] = emit(OP_JMP, 0);
        return;
    }
    if (is_id("fallthrough") || is_id("goto")) {
        errline = tokline;
        seterr("fallthrough/goto unsupported");
        next_tok();
        if (tok == T_ID) next_tok();
        return;
    }
    if (scan_stmt_form() != 0) { parse_assign_stmt(); return; }
    parse_expr();
    if (!toknl && accept_sym("<-")) {
        parse_expr();
        emit(OP_SEND, 0);
        return;
    }
    emit(OP_POP, 0);
}

void parse_block(void)
{
    expect_sym("{");
    push_scope();
    while (!is_sym("}") && tok != T_EOF) {
        if (accept_sym(";")) continue;
        parse_stmt();
    }
    expect_sym("}");
    pop_scope();
}

int compile_src(char *src)
{
    reset_compiler();
    anon_counter = 0;
    temp_counter = 0;
    lex_init(src);
    if (accept_id("package")) {
        if (tok == T_ID) next_tok();
    }
    while (is_id("import")) {
        next_tok();
        if (accept_sym("(")) {
            while (!is_sym(")") && tok != T_EOF) {
                if (tok == T_ID) next_tok();
                if (tok == T_STR) next_tok();
                accept_sym(";");
            }
            expect_sym(")");
        } else {
            if (tok == T_ID) next_tok();
            if (tok == T_STR) next_tok();
        }
        accept_sym(";");
    }
    while (tok != T_EOF) {
        if (accept_sym(";")) continue;
        if (is_id("func")) { parse_func_decl(); continue; }
        if (is_id("var")) {
            next_tok();
            in_init = 1;
            parse_var_decl(1, 0);
            in_init = 0;
            continue;
        }
        if (is_id("const")) {
            next_tok();
            in_init = 1;
            parse_var_decl(1, 1);
            in_init = 0;
            continue;
        }
        if (is_id("type")) {
            next_tok();
            if (accept_sym("(")) skip_balanced("(", ")");
            else {
                if (tok == T_ID) next_tok();
                /* skip to next top-level decl */
                while (tok != T_EOF && !is_id("func") &&
                       !is_id("var") && !is_id("const") &&
                       !is_id("type")) {
                    if (is_sym("{")) skip_balanced("{", "}");
                    else if (is_sym("(")) skip_balanced("(", ")");
                    else if (is_sym("[")) skip_balanced("[", "]");
                    else next_tok();
                }
            }
            continue;
        }
        errline = tokline;
        seterr("top-level declaration expected");
        next_tok();
    }
    if (err) return -1;
    return finish_compile();
}
