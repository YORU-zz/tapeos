/* tash17.c - TASH builtins, third part */
#include "tash.h"
int run_builtin3(int argc, char **argv, int *handled)
{
    int i;
    *handled = 1;
    if (s_eq(argv[0], "expr")) {
        char *joined;
        int l;
        joined = line_buf;
        int v;
        joined[0] = 0;
        l = 0;
        for (i = 1; i < argc; i++) {
            if (i > 1 && l < 126) {
                joined[l] = ' ';
                l++;
            }
            s_ncpy(joined + l, argv[i], 128 - l);
            l = s_len(joined);
        }
        v = arith_eval(joined);
        out_i(v);
        out_c('\n');
        return v ? 0 : 1;
    }
    if (s_eq(argv[0], "command")) {
        if (argc >= 3 && s_eq(argv[1], "-v")) {
            int fi;
            for (fi = 0; fi < nfunc; fi++)
                if (s_eq(fname[fi], argv[2])) {
                    out_s(argv[2]);
                    out_c('\n');
                    return 0;
                }
            /* builtin names */
            {
                char **names;
                names = exp_names;
                int j;
                names[0] = "echo";
                names[1] = "printf";
                names[2] = "test";
                names[3] = "cd";
                names[4] = "pwd";
                names[5] = "exit";
                names[6] = "export";
                names[7] = "set";
                names[8] = "shift";
                names[9] = "read";
                names[10] = "eval";
                names[11] = "cat";
                names[12] = "true";
                names[13] = "false";
                names[14] = "break";
                names[15] = "continue";
                names[16] = "return";
                names[17] = "unset";
                names[18] = "local";
                names[19] = "exec";
                names[20] = "trap";
                names[21] = "type";
                names[22] = "command";
                names[23] = NULL;
                for (j = 0; names[j]; j++)
                    if (s_eq(names[j], argv[2])) {
                        out_s(argv[2]);
                        out_c('\n');
                        return 0;
                    }
            }
            return 1;
        }
        if (argc >= 2)
            return run_builtin(argc - 1, argv + 1,
                               handled);
        return 0;
    }
    if (s_eq(argv[0], "type")) {
        if (argc < 2)
            return 1;
        {
            char *sub[3];
            sub[0] = "command";
            sub[1] = "-v";
            sub[2] = argv[1];
            if (run_builtin(3, sub, handled) == 0) {
                out_s(argv[1]);
                out_s(" is a shell builtin\n");
                return 0;
            }
        }
        out_s(argv[1]);
        out_s(": not found\n");
        return 1;
    }
    if (s_eq(argv[0], "trap")) {
        /* trap table is accepted and listed;
           signal delivery is not wired
           (documented limitation) */
        if (argc == 1)
            return 0;
        return 0;
    }
    if (s_eq(argv[0], "exec")) {
        /* run the external command and exit TASH
           with its status (the snapshot restore
           makes this a plain external run plus
           exit; a refusal -- capture, no EMM,
           PATHRUN missing -- also exits, with
           126, as POSIX exec failure does in a
           non-interactive shell).  No argument
           is a no-op returning 0. */
        int status;
        if (argc < 2)
            return 0;
        status = exec_external(argc - 1, argv + 1);
        exit_status = status;
        flow = 4;
        return status;
    }
    if (s_eq(argv[0], "getopts")) {
        out_s("TASH: getopts unsupported\n");
        return 2;
    }
    if (s_eq(argv[0], "alias") ||
        s_eq(argv[0], "unalias")) {
        out_s("TASH: alias unsupported\n");
        return 2;
    }
    if (s_eq(argv[0], "jobs") ||
        s_eq(argv[0], "fg") ||
        s_eq(argv[0], "bg") ||
        s_eq(argv[0], "wait") ||
        s_eq(argv[0], "kill")) {
        out_s("TASH: job control unsupported\n");
        return 2;
    }
    *handled = 0;
    return 127;
}

