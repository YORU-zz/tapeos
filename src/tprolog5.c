/* tprolog5.c - Tiny Prolog main. */
#include "tprolog.h"
#ifndef __CC__
#include <stdio.h>
#endif

static void usage(void)
{
    out_s("USAGE: TPROLOG FILE.PRO [ARGS...]\r\n");
    out_s("       TPROLOG -c CODE [ARGS...]\r\n");
    out_s("       TPROLOG -V\r\n");
    out_s("       TPROLOG (interactive)\r\n");
}
static int has_query(char *s)
{
    int i;
    for (i = 0; s[i] && s[i + 1]; i++)
        if (s[i] == '?' && s[i + 1] == '-')
            return 1;
    return 0;
}
#ifdef __CC__
int tprolog_main(int argc, char **argv)
#else
int main(int argc, char **argv)
#endif
{
    int r;
#ifndef __CC__
    argc--;
    argv++;
#endif
    init_state();
    progargc = 0;
    progargv = argv;
    load_prelude();
    if (argc >= 1 &&
        (s_eq(argv[0], "-V") ||
         s_eq(argv[0], "--version"))) {
        out_s("TPROLOG (TINY PROLOG)\r\n");
        return 0;
    }
    if (argc >= 1 &&
        (s_eq(argv[0], "-h") ||
         s_eq(argv[0], "--help"))) {
        usage();
        return 0;
    }
    if (argc < 1) {
        /* interactive ?- prompt */
        out_s("TPROLOG (TINY PROLOG)\r\n");
        for (;;) {
            int n;
            out_s("?- ");
            n = __cc_getlin(srcbuf, SRCSZ - 1);
            if (n < 0)
                break;
            if (n == 0)
                continue;
            errflag = 0;
            r = run_text(srcbuf, 1);
            if (haltflag)
                return haltcode;
            if (r < 0) {
                out_s("TPROLOG: error: ");
                out_s(errmsg);
                out_s("\r\n");
                errflag = 0;
                continue;
            }
            if (!has_query(srcbuf))
                out_s("true.\r\n");
        }
        return 0;
    }
    if (s_eq(argv[0], "-c")) {
        int i;
        if (argc < 2) {
            usage();
            return 1;
        }
        for (i = 0; argv[1][i] && i < SRCSZ - 1; i++)
            srcbuf[i] = argv[1][i];
        srcbuf[i] = 0;
        progargc = argc - 2;
        progargv = argv + 2;
    } else if (argv[0][0] == '-') {
        usage();
        return 1;
    } else {
        if (load_script(argv[0], srcbuf,
                        SRCSZ) < 0) {
            out_s("TPROLOG: LOAD ERROR\r\n");
            return 1;
        }
        progargc = argc - 1;
        progargv = argv + 1;
    }
    r = run_text(srcbuf, 0);
    if (haltflag)
        return haltcode;
    if (r < 0) {
        out_s("TPROLOG: error: ");
        out_s(errmsg);
        out_s("\r\n");
        return 1;
    }
    return r;
}
