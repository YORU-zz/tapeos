#include "tperl.h"
Val *builtin3_b(char *name, int ctx)
{
    Val *args[MAXARG];
    int n, i;
    if (scmp(name, "die") == 0 ||
        scmp(name, "warn") == 0) {
        SBuf b;
        n = parse_args(args, MAXARG);
        sb_init(&b);
        for (i = 0; i < n; i++)
            if (args[i])
                sb_addn(&b, args[i]->s,
                        args[i]->len);
        if (b.n == 0)
            sb_add(&b, name[0] == 'd' ?
                   "Died" : "Warning: something's wrong");
        free_args(args, n);
        if (name[0] == 'w') {
            out_str(b.s);
            if (b.n == 0 || b.s[b.n-1] != '\n')
                out_ch('\n');
            hfree(b.s);
            return vnum(1);
        }
        sncpy(errmsg, b.s, 63);
        hfree(b.s);
        flow = 4;
        exitcode = 255;
        return 0;
    }
    if (scmp(name, "exit") == 0) {
        n = parse_args(args, MAXARG);
        exitcode = n > 0 && args[0] ?
            (int)args[0]->num : 0;
        free_args(args, n);
        flow = 5;
        return 0;
    }
    if (scmp(name, "return") == 0) {
        skip();
        if (*p == ';' || *p == '}' || *p == 0 ||
            peek_word("if") ||
            peek_word("unless")) {
            retv = 0;
            retlist_n = 0;
        } else if (want_list) {
            retlist_n = eval_list(retlist,
                                  MAXARG);
            retv = retlist_n ?
                vinc(retlist[retlist_n-1]) : 0;
        } else {
            retv = eval_assign(0);
            if (list_flag)
                retv = list_to_scalar();
            retlist_n = 0;
        }
        flow = 3;
        return vinc(retv);
    }
    if (scmp(name, "last") == 0 ||
        scmp(name, "next") == 0 ||
        scmp(name, "redo") == 0) {
        /* optional label ignored */
        skip();
        if (isalpha_(*p)) {
            char id[24];
            char *save = p;
            read_ident(id, 24);
            if (is_keyword(id)) p = save;
        }
        flow = name[0] == 'l' ? 1 :
               name[0] == 'n' ? 2 : 6;
        return 0;
    }
    if (scmp(name, "eval") == 0) {
        char *body = parse_block_body();
        if (body) {
            int save_flow = flow;
            int save_exit = exitcode;
            Val *r;
            flow = 0;
            r = exec_block_value(body);
            if (flow == 4) {
                exitcode = save_exit;
                /* $@ */
                Sym *at = sym_get("@");
                vdec(at->sv);
                at->sv = vstr(errmsg);
                flow = save_flow;
                vdec(r);
                return 0;
            }
            {
                Sym *at = sym_get("@");
                vdec(at->sv);
                at->sv = vstr("");
            }
            return r;
        }
        n = parse_args(args, MAXARG);
        if (n > 0 && args[0]) {
            char *code = halloc(args[0]->len + 1);
            char *save_p = p;
            int save_flow = flow;
            int save_exit = exitcode;
            Val *r;
            scpy(code, args[0]->s);
            p = code;
            flow = 0;
            lastv = 0;
            exec_block();
            r = vinc(lastv);
            if (flow == 4) {
                Sym *at = sym_get("@");
                vdec(at->sv);
                at->sv = vstr(errmsg);
                flow = save_flow;
                exitcode = save_exit;
                vdec(r);
                r = 0;
            } else {
                Sym *at = sym_get("@");
                vdec(at->sv);
                at->sv = vstr("");
                if (flow == 3) flow = save_flow;
            }
            p = save_p;
            hfree(code);
            free_args(args, n);
            return r;
        }
        free_args(args, n);
        return 0;
    }
    if (scmp(name, "do") == 0) {
        n = parse_args(args, MAXARG);
        if (n > 0 && args[0]) {
            Val *r = do_require(args[0]->s, 2,
                                0, 0);
            free_args(args, n);
            return r;
        }
        free_args(args, n);
        return 0;
    }
    if (scmp(name, "require") == 0) {
        skip();
        if (isalpha_(*p)) {
            char mod[32];
            read_ident(mod, 32);
            return do_require(mod, 0, 0, 0);
        }
        n = parse_args(args, MAXARG);
        if (n > 0 && args[0]) {
            Val *r = do_require(args[0]->s, 0,
                                0, 0);
            free_args(args, n);
            return r;
        }
        free_args(args, n);
        return 0;
    }
    return 0;
}

