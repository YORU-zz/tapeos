/* tcasl4.c - CASL II load + main (separate TU) */
#include "tcasl.h"
/* script reading: legacy FS, root only (as TFORTH) */
static int upcase1(int c)
{ return (c >= 'a' && c <= 'z') ? c - 32 : c; }
static char secbuf[256];
#ifndef TC_HOST
#include "fs2spec.h"
#endif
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
    return fs2spec_load(file, buf, cap, secbuf);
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
