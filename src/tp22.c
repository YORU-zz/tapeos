#include "tperl.h"
Val *builtin2_a(char *name, int ctx)
{
    Val *args[MAXARG];
    int n, i;
    if (scmp(name, "print") == 0 ||
        scmp(name, "say") == 0 ||
        scmp(name, "printf") == 0) {
        int fh = 1;
        int paren = 0;
        int is_printf = name[0] == 'p' &&
                        name[5] == 'f';
        skip();
        if (*p == '(') {
            /* lookahead: print(FH ...) vs
             * print(expr) -- if first token is a
             * known fh bareword followed by
             * space/comma-expr, treat as fh.
             * Simpler: parse args; if first arg
             * is fh marker, use it. */
            paren = 1;
            p++;
        }
        /* bareword fh? */
        {
            char *save = p;
            char id[24];
            skip();
            if (isalpha_(*p)) {
                read_ident(id, 24);
                if (fh_by_name(id) >= 0) {
                    char *after = p;
                    skip();
                    if (*p != ',' && *p != ')' &&
                        *p != ';' && *p != '}' &&
                        !peek_word("if") &&
                        !peek_word("unless")) {
                        fh = fh_by_name(id);
                    } else {
                        p = save;
                    }
                    (void)after;
                } else p = save;
            }
        }
        if (paren) {
            skip();
            if (*p == ')') {
                p++;
                n = 0;
            } else {
                n = eval_list(args, MAXARG);
                expect_ch(')');
            }
        } else {
            char *save2 = p;
            skip();
            if (*p == '$') {
                Val *v = eval_assign(0);
                int f2 = fh_of_val(v);
                skip();
                if (f2 >= 0 && *p != ',' &&
                    *p != ';' && *p != '}' &&
                    *p != ')' && *p != 0 &&
                    !peek_word("if") &&
                    !peek_word("unless")) {
                    fh = f2;
                    vdec(v);
                    n = parse_args(args, MAXARG);
                } else {
                    p = save2;
                    vdec(v);
                    n = parse_args(args, MAXARG);
                }
            } else {
                n = parse_args(args, MAXARG);
            }
        }
        if (n > 0 && fh_of_val(args[0]) >= 0 &&
            fh == 1) {
            fh = fh_of_val(args[0]);
            vdec(args[0]);
            for (i = 1; i < n; i++)
                args[i-1] = args[i];
            n--;
        }
        if (is_printf) {
            Val *r = do_sprintf(
                n > 0 ? args[0] : 0,
                args + 1, n > 0 ? n - 1 : 0);
            fh_write(fh, r);
            vdec(r);
        } else {
            if (n == 0) {
                fh_write(fh, sym_get("_")->sv);
            }
            for (i = 0; i < n; i++)
                fh_write(fh, args[i]);
            if (name[0] == 's') /* say */
                fh_putc(fh, '\n');
        }
        free_args(args, n);
        return vnum(1);
    }
    if (scmp(name, "sprintf") == 0) {
        Val *r;
        n = parse_args(args, MAXARG);
        r = do_sprintf(n > 0 ? args[0] : 0,
                       args + 1, n > 0 ? n - 1 : 0);
        free_args(args, n);
        return r;
    }
    return 0;
}

