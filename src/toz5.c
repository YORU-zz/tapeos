/* toz5.c - Tiny Oz main + script load
 * (overlay).  Argument form prints only the
 * program's own output (82 convention);
 * -V prints the banner alone. */
#include "toz.h"

static int upcase1(int c)
{ return (c >= 'a' && c <= 'z') ? c - 32 : c; }
#ifndef TOZ_HOST
static char secbuf[256];
#include "fs2spec.h"
#endif
int load_file(char *file, char *buf, int cap)
{
#ifdef TOZ_HOST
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
static int report_error(void)
{
    out_s("TOZ: ");
    out_s(errmsg ? errmsg : "error");
    if (main_error) {
        out_s(": ");
        print_val(exc_out, 0);
    }
    out_s("\r\n");
    return 1;
}
static int run_source(char *src, int env)
{
    int seq;
    seq = parse_program(src);
    if (seq < 0) {
        out_s("TOZ: parse error line ");
        out_n(errline);
        out_s(": ");
        out_s(errmsg ? errmsg : "?");
        out_s("\r\n");
        return 1;
    }
    err = 0; errmsg = 0;
    if (run_seq(seq, env) != 0)
        return report_error();
    return 0;
}
int toz_main(int argc, char **argv)
{
    int i, n;
    char *file, *code;
    toz_init();
    file = 0; code = 0;
    for (i = 0; i < argc; i++) {
        if (s_eq(argv[i], "-V") ||
            s_eq(argv[i], "--version")) {
            out_s("TOZ (Tiny Oz)\r\n");
            return 0;
        } else if (s_eq(argv[i], "-h") ||
                   s_eq(argv[i], "--help")) {
            out_s("TOZ FILE.OZ [ARGS...] | "
                  "TOZ -c CODE | TOZ\r\n");
            return 0;
        } else if (s_eq(argv[i], "-c")) {
            if (i + 1 >= argc) {
                out_s("TOZ: -c needs code\r\n");
                return 1;
            }
            code = argv[i + 1];
            break;
        } else if (!file) file = argv[i];
        else break;
    }
    if (code) {
        n = s_len(code);
        if (n >= SRCSZ) n = SRCSZ - 1;
        for (i = 0; i < n; i++) srcbuf[i] = code[i];
        srcbuf[n] = 0;
        return run_source(srcbuf, global_env);
    }
    if (!file) {
        char line[160];
        out_s("TOZ (Tiny Oz) shell, "
              "{Quit} to quit\r\n");
        repl_mode = 1;
        repl_env = global_env;
        for (;;) {
            int seq, r;
            out_s("oz> ");
            n = __cc_getlin(line, 160);
            if (n < 0) break;
            if (n == 0) continue;
            seq = parse_repl(line);
            if (seq < 0) {
                out_s("TOZ: parse error: ");
                out_s(errmsg ? errmsg : "?");
                out_s("\r\n");
                continue;
            }
            err = 0; errmsg = 0;
            r = run_seq(seq, repl_env);
            global_env = repl_env;
            if (r != 0) {
                report_error();
                err = 0; errmsg = 0;
            } else {
                int v;
                v = deref(tresult[0]);
                if (!(vtype[v] == V_ATOM &&
                      vx[v] == atom_unit)) {
                    print_val(tresult[0], 0);
                    out_s("\r\n");
                }
            }
            if (quit_flag) break;
        }
        return 0;
    }
    n = load_file(file, srcbuf, SRCSZ);
    if (n < 0) {
        out_s("TOZ: LOAD ERROR\r\n");
        return 1;
    }
    {
        int env, args_val, ai, seen, cnt;
        char *extra[8];
        env = global_env;
        args_val = mknil();
        rpush(args_val);
        seen = 0; cnt = 0;
        for (i = 0; i < argc; i++) {
            if (!seen) {
                if (argv[i] == file) seen = 1;
                continue;
            }
            if (cnt < 8) extra[cnt++] = argv[i];
        }
        for (ai = cnt - 1; ai >= 0; ai--) {
            args_val = mkcons(str_to_list(extra[ai]),
                              args_val);
            rootstk_update(args_val);
        }
        rpop();
        env = env_extend(intern_var("Args", 4),
                         args_val, env);
        return run_source(srcbuf, env);
    }
}
#ifdef TOZ_HOST
int main(int argc, char **argv)
{
    return toz_main(argc - 1, argv + 1);
}
#endif
