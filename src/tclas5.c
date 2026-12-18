/* tclas5.c - Tiny classical languages main.
 * 82 argument convention: argument form
 * runs to completion with no interactive
 * input (ACCEPT/READ/READLN consume the
 * remaining arguments); stdout is the
 * program's own output only. */
#include "tclas.h"
static char *lang_name(int m)
{
    return m == MODE_COBOL ? "TCOBOL (TINY COBOL)" :
           m == MODE_FORT ? "TFORT (TINY FORTRAN)" :
           "TPASCAL (TINY PASCAL)";
}
static char *lang_prog(int m)
{
    return m == MODE_COBOL ? "TCOBOL" :
           m == MODE_FORT ? "TFORT" : "TPASCAL";
}
int tclas_main(int m, int argc, char **argv)
{
    int i;
    int rc;
    /* do not rely on BSS zeroing */
    mode = m;
    nlines = 0;
    nvar = 0;
    curframe = 0;
    eerr = 0;
    emsg = "";
    curline = 0;
    exitcode = 0;
    stopped = 0;
    argpos = 0;
    progargc = 0;
    progargv = argv;
    if (argc >= 1 &&
        (s_eq(argv[0], "-V") ||
         s_eq(argv[0], "--version"))) {
        out_s(lang_name(m));
        out_s("\r\n");
        return 0;
    }
    if (argc < 1) {
        out_s("USAGE: ");
        out_s(lang_prog(m));
        out_s(" FILE [ARGS...]\r\n");
        out_s("       ");
        out_s(lang_prog(m));
        out_s(" -c CODE\r\n");
        return 1;
    }
    if (s_eq(argv[0], "-c")) {
        if (argc < 2)
            return 1;
        s_ncpy(srcbuf, argv[1], SRCSZ);
        progargc = argc - 2;
        progargv = argv + 2;
    } else {
        if (load_script(argv[0]) < 0) {
            out_s(lang_prog(m));
            out_s(": LOAD ERROR\r\n");
            return 1;
        }
        progargc = argc - 1;
        progargv = argv + 1;
    }
    argpos = 0;
    normalize();
    if (m == MODE_PASCAL)
        rc = run_pascal();
    else {
        split_lines();
        rc = m == MODE_COBOL ? run_cobol()
                             : run_fort();
    }
    if (eerr) {
        out_s(lang_prog(m));
        out_s(": error line ");
        out_i(curline);
        out_s(": ");
        out_s(emsg);
        out_s("\r\n");
        return 1;
    }
    (void)i;
    return rc;
}
