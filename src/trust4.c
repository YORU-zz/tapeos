/* trust4.c - Tiny Rust main + script load.
 * Argument form prints only the program's own
 * output (82 convention); -V prints the banner
 * alone.  Extra arguments are visible via
 * std::env::args(). */
#include "trust.h"

int load_file(char *file, char *buf, int cap);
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
static int run_source(char *src, int repl)
{
    int stmts;
    stmts = parse_program(src);
    if (stmts < 0) {
        out_s("error: parse error line ");
        out_n(errline);
        out_s(": ");
        out_s(errmsg ? errmsg : "?");
        out_s("\r\n");
        return 1;
    }
    err = 0; errmsg = 0;
    if (run_program(stmts, repl) != 0) {
        if (errline > 0) {
            out_s(" --> line ");
            out_n(errline);
            out_s("\r\n");
        }
        out_s(errmsg ? errmsg : "error");
        out_s("\r\n");
        return 1;
    }
    return 0;
}
int trust_main(int argc, char **argv)
{
    int i, n;
    char *file, *code;
    trust_init();
    file = 0; code = 0;
    for (i = 0; i < argc; i++) {
        if (s_eq(argv[i], "-V") ||
            s_eq(argv[i], "--version")) {
            out_s("TRUST (Tiny Rust)\r\n");
            return 0;
        } else if (s_eq(argv[i], "-h") ||
                   s_eq(argv[i], "--help")) {
            out_s("TRUST FILE.RS [INT...] | "
                  "TRUST -c CODE | TRUST\r\n");
            return 0;
        } else if (s_eq(argv[i], "-c")) {
            if (i + 1 >= argc) {
                out_s("TRUST: -c needs code\r\n");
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
        if (nargvals < MAXARGS) {
            argstrs[nargvals] = argv[i];
            argvals[nargvals++] = atoi1(argv[i]);
        }
    }
    if (code) {
        n = s_len(code);
        if (n >= SRCSZ) n = SRCSZ - 1;
        for (i = 0; i < n; i++) srcbuf[i] = code[i];
        srcbuf[n] = 0;
        return run_source(srcbuf, 0);
    }
    if (!file) {
        char line[160];
        out_s("TRUST (Tiny Rust) shell, "
              "quit to quit\r\n");
        for (;;) {
            out_s("rust> ");
            n = __cc_getlin(line, 160);
            if (n < 0) break;
            if (n == 0) continue;
            if (s_eq(line, "quit") ||
                s_eq(line, ":quit")) break;
            err = 0; errmsg = 0;
            run_source(line, 1);
            err = 0; errmsg = 0;
        }
        return 0;
    }
    n = load_file(file, srcbuf, SRCSZ);
    if (n < 0) {
        out_s("TRUST: LOAD ERROR\r\n");
        return 1;
    }
    return run_source(srcbuf, 0);
}
#ifdef TRUST_HOST
int main(int argc, char **argv)
{
    return trust_main(argc - 1, argv + 1);
}
#endif
