/* tjulia7.c - Tiny Julia init/main (resident) */
#include "tjulia.h"

int load_file(char *file, char *buf, int cap);
void run_source(char *s);
int block_balance(char *s);
extern int include_depth;
void tj_init(void)
{
    int i;
    nname = 0;
    namepoolused = 0;
    nvar = 0;
    curlevel = 0;
    vsp = 0;
    spoolused = 0;
    narr = 0;
    nstruct = 0;
    nmeth = 0;
    anonseq = 0;
    err = 0;
    pending_err = 0;
    errmsg[0] = 0;
    flow = FLOW_NONE;
    haltflag = 0;
    exitcode = 0;
    rndseed = 12345;
    outmode = 0;
    lvkind = 0;
    assignmode = 0;
    calldepth = 0;
    include_depth = 0;
    for (i = 0; i < SPOOLSZ; i++) spool[i] = 0;
    /* predefined globals */
    {
        int arr;
        arr = new_array(0);
        bind_var(intern("ARGS"), V_ARR, arr, 0);
        bind_var(intern("VERSION"), V_STR,
                 spool_add("1.0.0-tiny", 10), 0);
        bind_var(intern("PROGRAM_FILE"), V_STR,
                 spool_add("", 0), 0);
        bind_var(intern("stdin"), V_STR,
                 spool_add("stdin", 5), 0);
        bind_var(intern("stdout"), V_STR,
                 spool_add("stdout", 6), 0);
        bind_var(intern("stderr"), V_STR,
                 spool_add("stderr", 6), 0);
    }
}
static void set_args(int argc, char **argv,
                     char *progfile)
{
    int i, arr, vi;
    vi = find_var(intern("ARGS"));
    arr = vi >= 0 ? vara[vi] : new_array(0);
    alen[arr] = 0;
    for (i = 0; i < argc; i++)
        arr_push(arr, V_STR,
                 spool_add(argv[i], s_len(argv[i])), 0);
    vi = find_var(intern("PROGRAM_FILE"));
    if (vi >= 0)
        vara[vi] = spool_add(progfile,
                             s_len(progfile));
}
int tjulia_main(int argc, char **argv)
{
    int i, n;
#ifdef TJ_HOST
    argc--;
    argv++;
#endif
    tj_init();
    progargc = 0;
    progargv = argv;
    if (argc >= 1 &&
        (s_eq(argv[0], "-V") ||
         s_eq(argv[0], "--version"))) {
        out_s("TJULIA (TINY JULIA)\r\n");
        return 0;
    }
    if (argc >= 1 &&
        (s_eq(argv[0], "-h") ||
         s_eq(argv[0], "--help"))) {
        out_s("TJULIA FILE.JL [ARGS...]\r\n");
        out_s("TJULIA -c 'println(1+2)'\r\n");
        out_s("TJULIA -V\r\n");
        out_s("TJULIA (interactive)\r\n");
        return 0;
    }
    if (argc < 1) {
        /* interactive REPL */
        out_s("TJULIA (TINY JULIA)  exit() to exit\r\n");
        for (;;) {
            int bal;
            out_s("julia> ");
            n = __cc_getlin(linebuf, 250);
            if (n < 0) break;
            while (block_balance(linebuf) > 0) {
                char more[256];
                int cur;
                out_s("       ");
                n = __cc_getlin(more, 250);
                if (n < 0) break;
                cur = s_len(linebuf);
                if (cur < 240) {
                    linebuf[cur] = '\n';
                    linebuf[cur + 1] = 0;
                    cur++;
                }
                i = 0;
                while (more[i] && cur < 248) {
                    linebuf[cur] = more[i];
                    cur++;
                    i++;
                }
                linebuf[cur] = 0;
                bal = block_balance(linebuf);
                if (bal <= 0) break;
            }
            err = 0;
            flow = FLOW_NONE;
            lex_init(linebuf);
            parse_block(1);
            if (err) {
                out_s("ERROR: ");
                out_s(errmsg);
                out_s("\r\n");
                err = 0;
            } else if (!haltflag &&
                       vst[vsp - 1] != V_NOTHING) {
                print_val(vst[vsp - 1], vsa[vsp - 1],
                          vsb[vsp - 1], 1);
                out_s("\r\n");
            }
            vsp = 0;
            flow = FLOW_NONE;
            if (haltflag) break;
        }
        return exitcode;
    }
    if (s_eq(argv[0], "-c") || s_eq(argv[0], "-e")) {
        if (argc < 2) return 1;
        set_args(argc - 2, argv + 2, "");
        n = s_len(argv[1]);
        if (n > SRCSZ - 1) n = SRCSZ - 1;
        for (i = 0; i < n; i++) srcbuf[i] = argv[1][i];
        srcbuf[n] = 0;
        run_source(srcbuf);
    } else {
        set_args(argc - 1, argv + 1, argv[0]);
        n = load_file(argv[0], srcbuf, SRCSZ);
        if (n < 0) {
            out_s("TJULIA: LOAD ERROR\r\n");
            return 1;
        }
        run_source(srcbuf);
    }
    if (err) {
        out_s("TJULIA: error: ");
        out_s(errmsg);
        out_s("\r\n");
        return 1;
    }
    return exitcode;
}
#ifdef TJ_HOST
int main(int argc, char **argv)
{
    return tjulia_main(argc, argv);
}
#endif
