/* terl12.c - Tiny Erlang main. */
#include "terl.h"
int terl_main(int argc, char **argv)
{
    int i, n;
    char *file, *evalsrc;
    terl_init();
    file = 0; evalsrc = 0;
    for (i = 0; i < argc; i++) {
        if (s_eq(argv[i], "-V") ||
            s_eq(argv[i], "--version")) {
            out_s("TERL (Tiny Erlang)\r\n");
            return 0;
        } else if (s_eq(argv[i], "-h") ||
                   s_eq(argv[i], "--help")) {
            out_s("TERL FILE.ERL [ARGS...] | "
                  "TERL -eval EXPR | TERL\r\n");
            return 0;
        } else if (s_eq(argv[i], "-eval")) {
            if (i + 1 >= argc) {
                out_s("TERL: -eval needs expr\r\n");
                return 1;
            }
            evalsrc = argv[i + 1];
            break;
        } else if (!file) file = argv[i];
        else break;
    }
    if (evalsrc) {
        int node;
        n = s_len(evalsrc);
        if (n >= SRCSZ) n = SRCSZ - 1;
        for (i = 0; i < n; i++) srcbuf[i] = evalsrc[i];
        srcbuf[n] = 0;
        if (parse_repl_expr(srcbuf, &node) != 0) {
            out_s("TERL: parse error line ");
            out_n(errline);
            out_s(": "); out_s(errmsg);
            out_s("\r\n");
            return 1;
        }
        if (node < 0) return 0;
        if (eval_repl(node) != 0) {
            out_s("TERL: "); out_s(errmsg);
            out_s("\r\n");
            return 1;
        }
        return 0;
    }
    if (!file) {
        /* shell */
        char line[128];
        int prompt;
        out_s("TERL (Tiny Erlang) shell, "
              "q(). to quit\r\n");
        prompt = 1;
        for (;;) {
            int node;
            out_n(prompt);
            out_s("> ");
            n = __cc_getlin(line, 128);
            if (n < 0) break;
            err = 0; errmsg = 0;
            if (parse_repl_expr(line, &node) != 0) {
                out_s("TERL: parse error: ");
                out_s(errmsg);
                out_s("\r\n");
                prompt++;
                continue;
            }
            if (node >= 0) {
                if (eval_repl(node) != 0) {
                    out_s("TERL: ");
                    out_s(errmsg);
                    out_s("\r\n");
                    err = 0; errmsg = 0;
                }
            }
            if (quit_flag) break;
            prompt++;
        }
        return 0;
    }
    n = load_file(file, srcbuf, SRCSZ);
    if (n < 0) {
        out_s("TERL: LOAD ERROR\r\n");
        return 1;
    }
    if (parse_module(srcbuf) != 0) {
        out_s("TERL: parse error line ");
        out_n(errline);
        out_s(": "); out_s(errmsg);
        out_s("\r\n");
        return 1;
    }
    {
        int main_atom, start_atom, entry, arity;
        int args_val, ai;
        main_atom = intern_atom("main", 4);
        start_atom = intern_atom("start", 5);
        args_val = mknil();
        rpush(args_val);
        /* collect extra argv after file */
        {
            int seen, cnt;
            char *extra[8];
            seen = 0; cnt = 0;
            for (i = 0; i < argc; i++) {
                if (!seen) {
                    if (argv[i] == file) seen = 1;
                    continue;
                }
                if (cnt < 8) extra[cnt++] = argv[i];
            }
            for (ai = cnt - 1; ai >= 0; ai--) {
                int s;
                s = str_to_list(extra[ai]);
                args_val = mkcons(s, args_val);
                rootstk_update(args_val);
            }
        }
        rpop();
        entry = -1; arity = 0;
        if (find_func(main_atom, 1) >= 0) {
            entry = main_atom; arity = 1;
        } else if (find_func(main_atom, 0) >= 0) {
            entry = main_atom; arity = 0;
        } else if (find_func(start_atom, 0) >= 0) {
            entry = start_atom; arity = 0;
        }
        if (entry < 0) {
            out_s("TERL: no main/0, main/1 or "
                  "start/0\r\n");
            return 1;
        }
        if (run_program(entry, arity, args_val) != 0) {
            out_s("TERL: "); out_s(errmsg);
            out_s("\r\n");
            return 1;
        }
    }
    return 0;
}
#ifdef TE_HOST
int main(int argc, char **argv)
{
    return terl_main(argc - 1, argv + 1);
}
#endif
