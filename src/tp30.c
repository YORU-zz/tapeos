#include "tperl.h"
void exec_one_stmt(void)
{
    char id[24];
    skip();
    if (*p == '{') {
        p++;
        exec_block();
        if (flow) {
            if (*p && *p != '}')
                p = block_end(p);
            else if (*p == '}')
                p++;
        } else {
            expect_ch('}');
        }
        return;
    }
    if (peek_word("if") || peek_word("unless")) {
        int negate = peek_word("unless");
        int mark = nscope;
        int done = 0;
        read_ident(id, 24);
        for (;;) {
            Val *cond;
            expect_ch('(');
            cond = eval_assign(0);
            if (list_flag) cond = list_to_scalar();
            expect_ch(')');
            if (!done &&
                vtrue(cond) != negate) {
                exec_stmt_or_block();
                done = 1;
            } else {
                skip();
                if (*p == '{') {
                    p++;
                    p = block_end(p);
                } else {
                    skip_bin(0);
                }
            }
            vdec(cond);
            negate = 0;
            skip();
            if (peek_word("elsif")) {
                read_ident(id, 24);
                continue;
            }
            if (peek_word("else")) {
                read_ident(id, 24);
                if (!done) {
                    exec_stmt_or_block();
                    done = 1;
                } else {
                    skip();
                    if (*p == '{') {
                        p++;
                        p = block_end(p);
                    } else skip_bin(0);
                }
            }
            break;
        }
        scope_restore(mark);
        return;
    }
    if (peek_word("while") || peek_word("until")) {
        int negate = peek_word("until");
        char *cond_start, *body_start;
        int mark = nscope;
        read_ident(id, 24);
        expect_ch('(');
        cond_start = p;
        /* skip cond to find body */
        {
            int depth = 1;
            while (*p && depth > 0) {
                if (*p == '(') depth++;
                else if (*p == ')') depth--;
                if (depth > 0) p++;
            }
        }
        expect_ch(')');
        skip();
        body_start = p;
        for (;;) {
            Val *cond;
            scope_restore(mark);
            p = cond_start;
            /* while(<>) sets $_ */
            skip();
            if (p[0] == '<') {
                cond = eval_assign(0);
                if (cond) {
                    Sym *us = sym_get("_");
                    vdec(us->sv);
                    us->sv = vinc(cond);
                }
            } else {
                cond = eval_assign(0);
            }
            if (list_flag) cond = list_to_scalar();
            if (vtrue(cond) == negate) {
                vdec(cond);
                break;
            }
            vdec(cond);
            p = body_start;
            exec_stmt_or_block();
            if (flow == 1) { flow = 0; break; }
            if (flow == 2 || flow == 6) {
                flow = 0;
                continue;
            }
            if (flow) break;
        }
        scope_restore(mark);
        /* position after body */
        p = body_start;
        skip();
        if (*p == '{') {
            p++;
            p = block_end(p);
        } else {
            exec_stmt(); /* not reached normally */
        }
        if (peek_word("continue")) {
            read_ident(id, 24);
            skip();
            if (*p == '{') {
                p++;
                p = block_end(p);
            }
        }
        return;
    }
    if (peek_word("for") || peek_word("foreach")) {
        int mark = nscope;
        read_ident(id, 24);
        skip();
        /* C-style for (init; cond; incr) ? */
        {
            char *save = p;
            int is_cstyle = 0;
            if (*p == '(') {
                /* scan for ; at depth 1 before ) */
                int depth = 0;
                char *q = p;
                while (*q) {
                    if (*q == '(') depth++;
                    else if (*q == ')') {
                        depth--;
                        if (depth == 0) break;
                    } else if (*q == ';' &&
                               depth == 1) {
                        is_cstyle = 1;
                        break;
                    }
                    q++;
                }
            }
            if (is_cstyle) {
                char *cond_start, *incr_start;
                char *body_start;
                expect_ch('(');
                skip();
                if (*p != ';') {
                    Val *v = eval_assign(0);
                    if (list_flag)
                        v = list_to_scalar();
                    vdec(v);
                }
                expect_ch(';');
                cond_start = p;
                while (*p && *p != ';') p++;
                expect_ch(';');
                incr_start = p;
                {
                    int depth = 1;
                    while (*p && depth > 0) {
                        if (*p == '(') depth++;
                        else if (*p == ')') depth--;
                        if (depth > 0) p++;
                    }
                }
                expect_ch(')');
                skip();
                body_start = p;
                for (;;) {
                    Val *cond;
                    p = cond_start;
                    skip();
                    if (*p == ';') {
                        cond = vnum(1);
                    } else {
                        cond = eval_assign(0);
                        if (list_flag)
                            cond = list_to_scalar();
                    }
                    if (!vtrue(cond)) {
                        vdec(cond);
                        break;
                    }
                    vdec(cond);
                    p = body_start;
                    exec_stmt_or_block();
                    if (flow == 1) {
                        flow = 0;
                        break;
                    }
                    if (flow && flow != 2 &&
                        flow != 6)
                        break;
                    flow = 0;
                    p = incr_start;
                    skip();
                    if (*p != ')') {
                        Val *v = eval_assign(0);
                        if (list_flag)
                            v = list_to_scalar();
                        vdec(v);
                    }
                }
                scope_restore(mark);
                p = body_start;
                skip();
                if (*p == '{') {
                    p++;
                    p = block_end(p);
                }
                return;
            }
            p = save;
        }
        /* foreach [my $x] (list) block */
        {
            Sym *var = 0;
            Val *vals[MAXARG];
            int nv, j;
            skip();
            if (peek_word("my") ||
                peek_word("our") ||
                peek_word("local")) {
                char kw[24];
                read_ident(kw, 24);
                skip();
                if (*p == '$') {
                    char nm[24];
                    p++;
                    read_ident(nm, 24);
                    var = var_sym(nm);
                    if (scmp(kw, "our") != 0)
                        scope_push(var, 0);
                }
            } else if (*p == '$') {
                char nm[24];
                p++;
                read_ident(nm, 24);
                var = var_sym(nm);
            }
            if (!var) var = sym_get("_");
            expect_ch('(');
            nv = eval_list(vals, MAXARG);
            expect_ch(')');
            skip();
            {
                char *body_start = p;
                for (j = 0; j < nv; j++) {
                    vdec(var->sv);
                    var->sv = vinc(vals[j]);
                    p = body_start;
                    exec_stmt_or_block();
                    if (flow == 1) {
                        flow = 0;
                        break;
                    }
                    if (flow == 2 || flow == 6) {
                        flow = 0;
                        continue;
                    }
                    if (flow) break;
                }
                p = body_start;
                skip();
                if (*p == '{') {
                    p++;
                    p = block_end(p);
                }
            }
            free_args(vals, nv);
            scope_restore(mark);
            return;
        }
    }
    if (peek_word("sub")) {
        char name[32];
        read_ident(id, 24);
        skip();
        if (isalpha_(*p)) {
            read_ident(name, 32);
            skip();
            if (*p == '(') {
                /* prototype: skip */
                int depth = 0;
                while (*p) {
                    if (*p == '(') depth++;
                    else if (*p == ')') {
                        depth--;
                        if (depth == 0) {
                            p++;
                            break;
                        }
                    }
                    p++;
                }
            }
            skip();
            if (*p == '{') {
                p++;
                register_sub(name, curpkg, p);
                p = block_end(p);
            }
        } else if (*p == '{') {
            p++;
            p = block_end(p);
        }
        return;
    }
    if (peek_word("package")) {
        char name[24];
        read_ident(id, 24);
        read_ident(name, 24);
        sncpy(curpkg, name, 23);
        skip();
        if (*p == ';') p++;
        return;
    }
    if (peek_word("BEGIN") || peek_word("END")) {
        read_ident(id, 24);
        skip();
        if (*p == '{') {
            p++;
            p = block_end(p);
        }
        return;
    }
    if (peek_word("use")) {
        module_use(1);
        return;
    }
    /* expression statement */
    {
        Val *v = eval_assign(0);
        if (list_flag) v = list_to_scalar();
        vdec(lastv);
        lastv = v;
    }
}

