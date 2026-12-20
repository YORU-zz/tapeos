/* tforth5.c - Tiny Forth load + main */
#include "tforth.h"
/* Script reading through the legacy shell FS
 * services (as TPYTHON): root files only,
 * 1..10 char names, optional FD0:/RD0:. */
static int upcase1(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
static char secbuf[256];
int load_file(char *file, char *buf, int cap)
{
#ifdef TF_HOST
    FILE *f;
    int n;
    f = fopen(file, "rb");
    if (!f) return -1;
    n = (int)fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;
    return n;
#else
    char name10[10];
    int drv, old, ent, rec, left, len, i, c;
    drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    if (file[0] && upcase1(file[1] & 255) == 'D' &&
        file[2] >= '0' && file[2] <= '9' &&
        file[3] == ':') {
        if (upcase1(file[0] & 255) == 'F' &&
            file[2] == '0')
            drv = 0;
        else if (upcase1(file[0] & 255) == 'R' &&
                 file[2] == '0')
            drv = 1;
        else
            return -1;
        file += 4;
    }
    if (file[0] == '/') file++;
    i = 0;
    while (file[i]) {
        c = file[i] & 255;
        if (i >= 10 || c <= 32 || c == '/' || c == ':')
            return -1;
        name10[i] = upcase1(c);
        i++;
    }
    if (i == 0) return -1;
    while (i < 10) name10[i++] = ' ';
    old = __cc_peek(K_CURDRV);
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, name10[i] & 255);
    __cc_poke(K_CURDRV, drv);
    ent = 0;
    if (__cc_fs_begin() == 0)
        ent = __cc_fs_find();
    __cc_poke(K_CURDRV, old);
    if (ent == 0) return -1;
    rec = __cc_peek16(ent + 10);
    left = __cc_peek16(ent + 12);
    len = 0;
    while (left > 0 && len < cap - 1) {
        int n;
        if (__cc_blk_read(drv, rec, secbuf) != 0)
            break;
        rec++;
        n = left > 256 ? 256 : left;
        if (n > cap - 1 - len) n = cap - 1 - len;
        for (i = 0; i < n; i++) {
            buf[len] = secbuf[i];
            len++;
        }
        left -= n;
    }
    buf[len] = 0;
    return len;
#endif
}
void tf_init(void)
{
    int i;
    dsp = 0; rsp = 0; ndict = 0; ncode = 0;
    here = 2; /* cell 0 holds BASE */
    base = 10;
    state = 0; curdef = -1; err = 0; errmsg = "";
    byeflag = 0; exitcode = 0; depth = 0;
    nctl = 0; nleave = 0; loopseq = 0; curloop = 0;
    rndseed = 12345;
    for (i = 0; i < DSPACESZ; i++) dspace[i] = 0;
    store(0, 10);
    for (i = 0; i < 64; i++)
        add_word(prim_names[i], 0, i);
    for (i = 64; i < NPRIM; i++)
        add_word(prim_names2[i - 64], 0, i);
}
int main(int argc, char **argv)
{
    int i, n;
#ifdef TF_HOST
    argc--; argv++;
#endif
    tf_init();
    progargc = 0;
    progargv = argv;
    if (argc >= 1 &&
        (s_eq(argv[0], "-V") ||
         s_eq(argv[0], "--version"))) {
        out_s("TFORTH (TINY FORTH)\r\n");
        return 0;
    }
    if (argc < 1) {
        /* interactive */
        out_s("TFORTH (TINY FORTH)  BYE to exit\r\n");
        while (!byeflag) {
            out_s("ok ");
            n = __cc_getlin(linebuf, 200);
            if (n < 0) break;
            err = 0;
            interpret(linebuf, n);
            if (err) {
                out_s("TFORTH: error: ");
                out_s(errmsg);
                out_s("\r\n");
                dsp = 0; rsp = 0; state = 0;
                err = 0;
            } else if (!byeflag) {
                out_s(" ok\r\n");
            }
        }
        return 0;
    }
    if (s_eq(argv[0], "-c")) {
        if (argc < 2) return 1;
        n = s_len(argv[1]);
        if (n > SRCSZ - 1) n = SRCSZ - 1;
        for (i = 0; i < n; i++) srcbuf[i] = argv[1][i];
        srcbuf[n] = 0;
        progargc = argc - 1;
        progargv = argv + 1;
        progargv[0] = "-c";
        interpret(srcbuf, n);
    } else {
        progargc = argc;
        progargv = argv;
        n = load_file(argv[0], srcbuf, SRCSZ);
        if (n < 0) {
            out_s("TFORTH: LOAD ERROR\r\n");
            return 1;
        }
        interpret(srcbuf, n);
    }
    if (state) seterr("unterminated definition");
    if (err) {
        out_s("TFORTH: error: ");
        out_s(errmsg);
        out_s("\r\n");
        return 1;
    }
    return exitcode;
}
