#include "tperl.h"
void exec_stmt(void)
{
    char *start;
    char *mod;
    int kind = 0;
    skip();
    if (*p == ';') { p++; return; }
    if (!*p || *p == '}') return;
    start = p;
    /* keyword statements handle themselves
     * (no modifiers except via expr forms) */
    if (peek_word("if") || peek_word("unless") ||
        peek_word("while") || peek_word("until") ||
        peek_word("for") || peek_word("foreach") ||
        peek_word("sub") || peek_word("package") ||
        peek_word("use") || peek_word("BEGIN") ||
        peek_word("END") || *p == '{') {
        exec_one_stmt();
        return;
    }
    /* label? */
    if (isalpha_(*p)) {
        char id[24];
        char *save = p;
        read_ident(id, 24);
        skip();
        if (*p == ':' && p[1] != ':') {
            p++;
            exec_stmt();
            return;
        }
        p = save;
    }
    mod = find_modifier(start, &kind);
    if (!mod) {
        exec_one_stmt();
        skip();
        if (*p == ';') p++;
        return;
    }
    if (kind == 1 || kind == 2) {
        Val *cond;
        char *after;
        p = mod;
        {
            char id[24];
            read_ident(id, 24);
        }
        cond = eval_assign(0);
        if (list_flag) cond = list_to_scalar();
        after = p;
        if (vtrue(cond) == (kind == 1)) {
            int mark = nscope;
            p = start;
            /* execute core: temporarily treat
             * modifier as terminator by
             * exec_one_stmt stopping there?
             * Core is an expr statement; eval
             * stops before modifier keyword
             * because it is not an operator. */
            exec_one_stmt();
            scope_restore(mark);
        }
        vdec(cond);
        p = after;
        skip();
        if (*p == ';') p++;
        return;
    }
    if (kind == 3 || kind == 4) {
        char *cond_start;
        p = mod;
        {
            char id[24];
            read_ident(id, 24);
        }
        cond_start = p;
        for (;;) {
            Val *cond;
            int mark;
            p = cond_start;
            cond = eval_assign(0);
            if (list_flag) cond = list_to_scalar();
            if (vtrue(cond) != (kind == 3)) {
                vdec(cond);
                break;
            }
            vdec(cond);
            mark = nscope;
            p = start;
            exec_one_stmt();
            scope_restore(mark);
            if (flow == 1) { flow = 0; break; }
            if (flow == 2 || flow == 6) {
                flow = 0;
                continue;
            }
            if (flow) break;
        }
        /* skip cond to end */
        p = cond_start;
        skip_bin(0);
        skip();
        if (*p == ';') p++;
        return;
    }
    if (kind == 5) {
        /* expr for LIST */
        Val *vals[MAXARG];
        int nv;
        Sym *us = sym_get("_");
        p = mod;
        {
            char id[24];
            read_ident(id, 24);
        }
        nv = eval_list(vals, MAXARG);
        {
            int j;
            for (j = 0; j < nv; j++) {
                Val *save_us = us->sv;
                int mark = nscope;
                us->sv = vinc(vals[j]);
                p = start;
                exec_one_stmt();
                scope_restore(mark);
                vdec(us->sv);
                us->sv = save_us;
                if (flow == 1) { flow = 0; break; }
                if (flow == 2 || flow == 6) {
                    flow = 0;
                    continue;
                }
                if (flow) break;
            }
        }
        free_args(vals, nv);
        skip();
        if (*p == ';') p++;
        return;
    }
}

