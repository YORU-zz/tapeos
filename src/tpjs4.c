/* tpjs4.c - Tiny PocketJS load/main */
#include "tpjs.h"
#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
static int upcase(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
#ifdef __CC__
static char secbuf[256];
#include "fs2spec.h"
int load_script(char *file)
{
    return fs2spec_load(file, srcbuf, SRCSZ, secbuf);
}
#else
#include <stdio.h>
int __cc_conout(int c) { return putchar(c); }
int load_script(char *file)
{
    FILE *f;
    int n;
    f = fopen(file, "rb");
    if (!f)
        return -1;
    n = (int)fread(srcbuf, 1, SRCSZ - 1, f);
    fclose(f);
    srcbuf[n] = 0;
    return n;
}
#endif
int main(int argc, char **argv)
{
    int i;
    int ai;
    Val v;
    vsp = 0;
    argsp = 0;
    strp = 0;
    nvar = 0;
    curframe = 0;
    nextframe = 0;
    depth = 0;
    nfunc = 0;
    eerr = 0;
    emsg = "";
    flow = 0;
    exitcode = 0;
    for (i = 0; i < MAXARR; i++) {
        aused[i] = 0;
        alen[i] = 0;
    }
    for (i = 0; i < MAXOBJ; i++)
        oused[i] = 0;
    nclass = 0;
    nmethod = 0;
    if (argc >= 1 &&
        (s_eq(argv[0], "-V") ||
         s_eq(argv[0], "--version"))) {
        out_s("TPJS (TINY POCKETJS)\r\n");
        return 0;
    }
    if (argc < 1) {
        out_s("USAGE: TPJS FILE.JS [ARGS...]\r\n");
        out_s("       TPJS -c CODE\r\n");
        return 1;
    }
    if (s_eq(argv[0], "-c")) {
        if (argc < 2)
            return 1;
        s_ncpy(srcbuf, argv[1], SRCSZ);
        progargc = argc - 1;
        progargv = argv + 1;
        progargv[0] = "-c";
    } else {
        if (load_script(argv[0]) < 0) {
            out_s("TPJS: LOAD ERROR\r\n");
            return 1;
        }
        progargc = argc;
        progargv = argv;
    }
    /* shebang */
    if (srcbuf[0] == '#' && srcbuf[1] == '!') {
        i = 0;
        while (srcbuf[i] && srcbuf[i] != '\n') {
            srcbuf[i] = ' ';
            i++;
        }
    }
    /* args array (script args after file) */
    ai = new_arr();
    for (i = 1; i < progargc; i++) {
        if (alen[ai] < MAXITEM) {
            v = *mk(T_STR, 0,
                pool_str(progargv[i],
                         s_len(progargv[i])));
            aitems[ai][alen[ai]] = v;
            alen[ai]++;
        }
    }
    v = *mk(T_ARR, ai, "");
    set_var("args", &v);
    ep = srcbuf;
    skip_ws();
    while (*ep && !flow && !eerr) {
        exec_stmt();
        skip_ws();
    }
    if (flow == 4)
        return exitcode;
    if (eerr) {
        out_s("TPJS: error: ");
        out_s(emsg);
        out_s("\r\n");
        return 1;
    }
    return 0;
}
