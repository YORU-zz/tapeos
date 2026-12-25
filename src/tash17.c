/* tash17.c - TASH builtins, third part */
#include "tash.h"
/* Every builtin name, for command -v/type:
   keep in step with run_builtin/2/3 and
   tash21_builtin (symmetry: a builtin that
   runs but does not list is a defect). */
static char *builtin_names[] = {
    "echo", "printf", "true", "false", ":",
    "test", "[", "exit", "return", "break",
    "continue", "shift", "set", "export",
    "readonly", "local", "unset", "pwd", "cd",
    "read", "eval", ".", "cat", "expr",
    "command", "type", "trap", "exec",
    "getopts", "alias", "unalias", "jobs",
    "fg", "bg", "wait", "kill", NULL
};
static int is_builtin(char *name)
{
    int j;
    for (j = 0; builtin_names[j]; j++)
        if (s_eq(builtin_names[j], name))
            return 1;
    return 0;
}
/* Describe one name.  verbose (type / -V):
   "NAME is ..."; plain (command -v): the
   alias definition, the name itself for a
   function/builtin, or the external path
   PATHRUN would find.  Returns 0 if found. */
static int describe(char *name, int verbose)
{
    int fi;
    int ai;
    char *path;
    path = test_buf;
    ai = alias_find(name);
    if (ai >= 0) {
        if (verbose) {
            out_s(name);
            out_s(" is an alias for ");
            out_s(alias_val[ai]);
        } else {
            out_s("alias ");
            out_s(name);
            out_s("='");
            out_s(alias_val[ai]);
            out_c('\'');
        }
        out_c('\n');
        return 0;
    }
    for (fi = 0; fi < nfunc; fi++)
        if (fname[fi][0] &&
            s_eq(fname[fi], name)) {
            out_s(name);
            if (verbose)
                out_s(" is a function");
            out_c('\n');
            return 0;
        }
    if (is_builtin(name)) {
        out_s(name);
        if (verbose)
            out_s(" is a shell builtin");
        out_c('\n');
        return 0;
    }
    if (ta_ext_lookup(name, path, FIELDSZ)) {
        if (verbose) {
            out_s(name);
            out_s(" is ");
        }
        out_s(path);
        out_c('\n');
        return 0;
    }
    if (verbose) {
        out_s(name);
        out_s(": not found\n");
    }
    return 1;
}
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
        if (argc >= 3 &&
            (s_eq(argv[1], "-v") ||
             s_eq(argv[1], "-V"))) {
            int status;
            status = 0;
            for (i = 2; i < argc; i++)
                if (describe(argv[i],
                             s_eq(argv[1], "-V")))
                    status = 1;
            return status;
        }
        if (argc >= 2 && s_eq(argv[1], "--")) {
            if (argc < 3)
                return 0;
            argv++;
            argc--;
        }
        if (argc >= 2) {
            /* bypass functions (and aliases,
               which never expand here): builtin
               first, then external */
            int status;
            status = run_builtin(argc - 1,
                                 argv + 1, handled);
            if (*handled)
                return status;
            *handled = 1;
            return exec_external(argc - 1,
                                 argv + 1);
        }
        return 0;
    }
    if (s_eq(argv[0], "type")) {
        int status;
        if (argc < 2)
            return 1;
        status = 0;
        for (i = 1; i < argc; i++)
            if (describe(argv[i], 1))
                status = 1;
        return status;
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
    if (s_eq(argv[0], "trap"))
        return tash23_builtin(argc, argv, handled);
    if (s_eq(argv[0], "getopts") ||
        s_eq(argv[0], "alias") ||
        s_eq(argv[0], "unalias"))
        return tash21_builtin(argc, argv, handled);
    /* Job control: single process, and & runs
       its command synchronously, so there are
       never jobs or children to report.  jobs
       and bare wait therefore succeed empty
       (the POSIX answer for no jobs); fg/bg
       and kill of a pid have nothing to act
       on and say so.  kill -l lists the signal
       names trap accepts. */
    if (s_eq(argv[0], "jobs"))
        return 0;
    if (s_eq(argv[0], "wait")) {
        if (argc < 2)
            return 0;
        out_s("TASH: wait: no such job\n");
        return 127;
    }
    if (s_eq(argv[0], "fg") ||
        s_eq(argv[0], "bg")) {
        out_s("TASH: ");
        out_s(argv[0]);
        out_s(": no job control\n");
        return 1;
    }
    if (s_eq(argv[0], "kill")) {
        if (argc >= 2 && s_eq(argv[1], "-l")) {
            out_s("HUP INT QUIT ILL TRAP ABRT "
                  "BUS FPE KILL USR1 SEGV USR2 "
                  "PIPE ALRM TERM CHLD CONT "
                  "STOP TSTP TTIN TTOU\n");
            return 0;
        }
        if (argc >= 3 && s_eq(argv[1], "-0") &&
            s_eq(argv[2], "1"))
            return 0;
        out_s("TASH: kill: no such process\n");
        return 1;
    }
    *handled = 0;
    return 127;
}
