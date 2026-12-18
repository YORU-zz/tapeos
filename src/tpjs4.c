/* tpjs4.c - Tiny PocketJS load/main */
#include "tpjs.h"
#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
static int upcase(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
static char secbuf[256];
int load_script(char *file)
{
    char name10[10];
    int drv;
    int old;
    int ent;
    int rec;
    int left;
    int len;
    int i;
    int c;
    drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    if (file[0] && upcase(file[1] & 255) == 'D' &&
        file[2] >= '0' && file[2] <= '9' &&
        file[3] == ':') {
        if (upcase(file[0] & 255) == 'F' &&
            file[2] == '0')
            drv = 0;
        else if (upcase(file[0] & 255) == 'R' &&
                 file[2] == '0')
            drv = 1;
        else
            return -1;
        file += 4;
    }
    if (file[0] == '/')
        file++;
    i = 0;
    while (file[i]) {
        c = file[i] & 255;
        if (i >= 10 || c <= 32 || c == '/' ||
            c == ':')
            return -1;
        name10[i] = upcase(c);
        i++;
    }
    if (i == 0)
        return -1;
    while (i < 10) {
        name10[i] = ' ';
        i++;
    }
    old = __cc_peek(K_CURDRV);
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, name10[i] & 255);
    __cc_poke(K_CURDRV, drv);
    ent = 0;
    if (__cc_fs_begin() == 0)
        ent = __cc_fs_find();
    __cc_poke(K_CURDRV, old);
    if (ent == 0)
        return -1;
    rec = __cc_peek16(ent + 10);
    left = __cc_peek16(ent + 12);
    len = 0;
    while (left > 0 && len < SRCSZ - 1) {
        int n;
        if (__cc_blk_read(drv, rec, secbuf) != 0)
            break;
        rec++;
        n = left > 256 ? 256 : left;
        if (n > SRCSZ - 1 - len)
            n = SRCSZ - 1 - len;
        for (i = 0; i < n; i++) {
            srcbuf[len] = secbuf[i];
            len++;
        }
        left -= n;
    }
    srcbuf[len] = 0;
    return len;
}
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
