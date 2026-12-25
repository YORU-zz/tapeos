/* tlucid3.c - Tiny Lucid main + script load.
 * Argument form prints only the program's own
 * output (82 convention); -V prints the banner
 * alone.  Extra arguments become the input
 * stream args (integers, 0 past the end). */
#include "tlucid.h"

static int upcase1(int c)
{ return (c >= 'a' && c <= 'z') ? c - 32 : c; }
int load_file(char *file, char *buf, int cap)
{
#ifdef TLUCID_HOST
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
        file[2] >= '0' && file[2] <= '9' &&
        file[3] == ':') {
        if (upcase1(file[0] & 255) == 'F' &&
            file[2] == '0') drv = 0;
        else if (upcase1(file[0] & 255) == 'R' &&
                 file[2] == '0') drv = 1;
        else return -1;
        file += 4;
    }
    if (file[0] == '/') file++;
    i = 0;
    while (file[i]) {
        c = file[i] & 255;
        if (i >= 10 || c <= 32 || c == '/' ||
            c == ':') return -1;
        name10[i] = (char)upcase1(c);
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
        if (__cc_blk_read(drv, rec, secbuf) != 0)
            break;
        rec++;
        n = left > 256 ? 256 : left;
        if (n > cap - 1 - len) n = cap - 1 - len;
        for (i = 0; i < n; i++) {
            buf[len] = secbuf[i]; len++;
        }
        left -= n;
    }
    buf[len] = 0;
    return len;
#endif
}
static int atoi1(char *s)
{
    int i, v, sign;
    i = 0; v = 0; sign = 1;
    if (s[i] == '-') { sign = -1; i++; }
    while (s[i] >= '0' && s[i] <= '9') {
        v = v * 10 + (s[i] - '0');
        i++;
    }
    return sign * v;
}
static int run_source(char *src)
{
    int stmts;
    stmts = parse_program(src);
    if (stmts < 0) {
        out_s("TLUCID: parse error line ");
        out_n(errline);
        out_s(": ");
        out_s(errmsg ? errmsg : "?");
        out_s("\r\n");
        return 1;
    }
    err = 0; errmsg = 0;
    if (run_program(stmts) != 0) {
        out_s("TLUCID: ");
        out_s(errmsg ? errmsg : "error");
        out_s("\r\n");
        return 1;
    }
    return 0;
}
int tlucid_main(int argc, char **argv)
{
    int i, n;
    char *file, *code;
    tlucid_init();
    file = 0; code = 0;
    for (i = 0; i < argc; i++) {
        if (s_eq(argv[i], "-V") ||
            s_eq(argv[i], "--version")) {
            out_s("TLUCID (Tiny Lucid)\r\n");
            return 0;
        } else if (s_eq(argv[i], "-h") ||
                   s_eq(argv[i], "--help")) {
            out_s("TLUCID FILE.LUC [INT...] | "
                  "TLUCID -c CODE | TLUCID\r\n");
            return 0;
        } else if (s_eq(argv[i], "-c")) {
            if (i + 1 >= argc) {
                out_s("TLUCID: -c needs code\r\n");
                return 1;
            }
            code = argv[i + 1];
            i++;
            break;
        } else if (!file) file = argv[i];
        else break;
    }
    /* remaining arguments: the args stream */
    for (; i < argc; i++) {
        if (argv[i] == file || argv[i] == code)
            continue;
        if (nargvals < MAXARGS)
            argvals[nargvals++] = atoi1(argv[i]);
    }
    if (code) {
        n = s_len(code);
        if (n >= SRCSZ) n = SRCSZ - 1;
        for (i = 0; i < n; i++) srcbuf[i] = code[i];
        srcbuf[n] = 0;
        return run_source(srcbuf);
    }
    if (!file) {
        char line[160];
        out_s("TLUCID (Tiny Lucid) shell, "
              "quit; to quit\r\n");
        for (;;) {
            out_s("lucid> ");
            n = __cc_getlin(line, 160);
            if (n < 0) break;
            if (n == 0) continue;
            err = 0; errmsg = 0;
            run_source(line);
            err = 0; errmsg = 0;
            if (quit_flag) break;
        }
        return 0;
    }
    n = load_file(file, srcbuf, SRCSZ);
    if (n < 0) {
        out_s("TLUCID: LOAD ERROR\r\n");
        return 1;
    }
    return run_source(srcbuf);
}
#ifdef TLUCID_HOST
int main(int argc, char **argv)
{
    return tlucid_main(argc - 1, argv + 1);
}
#else
int main(int argc, char **argv)
{
    return tlucid_main(argc, argv);
}
#endif
