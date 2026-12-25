/* tcasl4.c - CASL II load + main (separate TU) */
#include "tcasl.h"
/* script reading: legacy FS, root only (as TFORTH) */
static int upcase1(int c)
{ return (c >= 'a' && c <= 'z') ? c - 32 : c; }
static char secbuf[256];
int load_file(char *file, char *buf, int cap)
{
#ifdef TC_HOST
    FILE *f; int n;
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
        file[2] >= '0' && file[2] <= '9' && file[3] == ':') {
        if (upcase1(file[0] & 255) == 'F' && file[2] == '0') drv = 0;
        else if (upcase1(file[0] & 255) == 'R' && file[2] == '0') drv = 1;
        else return -1;
        file += 4;
    }
    if (file[0] == '/') file++;
    i = 0;
    while (file[i]) {
        c = file[i] & 255;
        if (i >= 10 || c <= 32 || c == '/' || c == ':') return -1;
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
    if (__cc_fs_begin() == 0) ent = __cc_fs_find();
    __cc_poke(K_CURDRV, old);
    if (ent == 0) return -1;
    rec = __cc_peek16(ent + 10);
    left = __cc_peek16(ent + 12);
    len = 0;
    while (left > 0 && len < cap - 1) {
        int n;
        if (__cc_blk_read(drv, rec, secbuf) != 0) break;
        rec++;
        n = left > 256 ? 256 : left;
        if (n > cap - 1 - len) n = cap - 1 - len;
        for (i = 0; i < n; i++) { buf[len] = secbuf[i]; len++; }
        left -= n;
    }
    buf[len] = 0;
    return len;
#endif
}
int main(int argc, char **argv)
{
    int n, i, regdump;
    char *file;
#ifdef TC_HOST
    argc--; argv++;
#endif
    traceflag = 0; regdump = 0; file = 0;
    for (i = 0; i < argc; i++) {
        if (s_eq(argv[i], "-V") || s_eq(argv[i], "--version")) {
            out_s("TCASL (CASL II / COMET II)\r\n");
            return 0;
        } else if (s_eq(argv[i], "-t")) traceflag = 1;
        else if (s_eq(argv[i], "-r")) regdump = 1;
        else if (!file) file = argv[i];
        else { out_s("TCASL: bad argument\r\n"); return 1; }
    }
    if (!file) {
        out_s("TCASL FILE.CASL [-t] [-r]\r\n");
        return 1;
    }
    n = load_file(file, srcbuf, SRCSZ);
    if (n < 0) { out_s("TCASL: LOAD ERROR\r\n"); return 1; }
    if (assemble(srcbuf) != 0) {
        out_s("TCASL: assemble error line ");
        out_n(errline);
        out_s(": "); out_s(errmsg); out_s("\r\n");
        return 1;
    }
    if (execute() != 0) {
        out_s("TCASL: run error: ");
        out_s(errmsg); out_s("\r\n");
        return 1;
    }
    if (regdump) {
        for (i = 0; i < 8; i++) {
            out_s("GR"); out_n(i); out_s("=");
            out_hex(gr[i]); out_s(" ("); out_n(gr[i]);
            out_s(")\r\n");
        }
        out_s("SP="); out_hex(sp);
        out_s(" PR="); out_hex(pr);
        out_s(" OF="); out_n(of);
        out_s(" SF="); out_n(sf);
        out_s(" ZF="); out_n(zf);
        out_s("\r\n");
    }
    return 0;
}
