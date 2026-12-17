#include "tperl.h"
int tp_main(int argc, char **argv)
{
    char *script_name = 0;
    char *code_opt = 0;
    int argi = 0;
    int i;
    char *script;
    int script_len = 0;
    char *ws;
    int script_cap;
#ifndef __CC__
    argc--;
    argv++;
#endif
    sncpy(curpkg, "main", 23);
    rng_state = 12345UL;
    diamond_idx = 0;
    diamond_fh = -1;
    /* options */
    while (argi < argc) {
        char *a = argv[argi];
        if (scmp(a, "-V") == 0 ||
            scmp(a, "--version") == 0) {
            out_str("TPERL (Tiny Perl) 1.0\n");
            return 0;
        }
        if (scmp(a, "-e") == 0 && argi + 1 < argc) {
            code_opt = argv[argi + 1];
            argi += 2;
            continue;
        }
        if (a[0] == '-' && a[1] == 'I' && a[2]) {
            /* handled after init_inc */
            argi++;
            continue;
        }
        if (scmp(a, "-w") == 0 ||
            scmp(a, "-s") == 0) {
            argi++;
            continue;
        }
        if (scmp(a, "--") == 0) {
            argi++;
            break;
        }
        break;
    }
    if (!code_opt) {
        if (argi >= argc) {
            out_str("USAGE: TPERL [-V] [-e CODE] "
                    "SCRIPT [ARGS...]\n");
            return 1;
        }
        script_name = argv[argi++];
    }
    /* arena layout: workspace top, script below,
     * heap in the rest */
    ws = ARENA + ARENA_SZ;
#ifdef __CC__
    script_cap = 1024;
#else
    script_cap = 65536;
#endif
    script = ws - script_cap;
    if (code_opt) {
        script_len = slen(code_opt);
        if (script_len > script_cap - 1)
            script_len = script_cap - 1;
        for (i = 0; i < script_len; i++)
            script[i] = code_opt[i];
        script[script_len] = 0;
        /* move script to just below workspace
         * to maximize heap */
        {
            char *dst = ws - script_len - 1;
            for (i = 0; i <= script_len; i++)
                dst[i] = script[i];
            script = dst;
        }
    } else if (scmp(script_name, "-") == 0) {
        /* read stdin script */
        int n = 0;
        for (;;) {
            char line[256];
            int ln;
#ifdef __CC__
            ln = __cc_getlin(line, 250);
            if (ln < 0) ln = 0;
            if (ln == 0) break;
            line[ln++] = '\n';
#else
            if (!fgets(line, 250, stdin)) break;
            ln = slen(line);
#endif
            if (n + ln >= script_cap) break;
            for (i = 0; i < ln; i++)
                script[n++] = line[i];
        }
        script[n] = 0;
        script_len = n;
        {
            char *dst = ws - script_len - 1;
            for (i = 0; i <= script_len; i++)
                dst[i] = script[i];
            script = dst;
        }
    } else {
        int fh, c, n = 0;
        cfio_init();
        fh = fh_open(script_name, 'r');
        if (fh < 0) {
            out_str("Can't open perl script \"");
            out_str(script_name);
            out_str("\": No such file\n");
            return 1;
        }
        while ((c = fh_getc(fh)) >= 0) {
            if (n >= script_cap - 1) {
                fh_close(fh);
                out_str("Script too large\n");
                return 1;
            }
            script[n++] = c;
        }
        fh_close(fh);
        script[n] = 0;
        script_len = n;
        {
            char *dst = ws - script_len - 1;
            for (i = 0; i <= script_len; i++)
                dst[i] = script[i];
            script = dst;
        }
    }
    heap_init(ARENA, script);
    script_base = script;
    init_inc_env();
    /* -I options (rescan) */
    for (i = 0; i < argc; i++) {
        if (argv[i][0] == '-' &&
            argv[i][1] == 'I' && argv[i][2]) {
            Sym *inc = sym_get("INC");
            Arr *a = sym_arr(inc);
            Val *v = vstr(argv[i] + 2);
            arr_grow(a, a->n + 1);
            smove(&a->v[1], &a->v[0],
                    a->n * sizeof(Val *));
            a->v[0] = v;
            a->n++;
        }
    }
    /* @ARGV and $0 */
    {
        Sym *av = sym_get("ARGV");
        Arr *a = sym_arr(av);
        for (i = argi; i < argc; i++) {
            Val *v = vstr(argv[i]);
            arr_push(a, v);
            vdec(v);
        }
        {
            Sym *z = sym_get("0");
            z->sv = vstr(script_name ?
                         script_name : "-e");
        }
    }
    cur_src_start = script;
    prescan(script);
    /* BEGIN blocks */
    for (i = 0; i < nbegin; i++) {
        Val *r = exec_block_value(begin_bodies[i]);
        vdec(r);
        if (flow) break;
    }
    nbegin = 0;
    if (!flow) {
        p = script;
        exec_block();
    }
    /* END blocks */
    {
        int save_flow = flow;
        flow = 0;
        for (i = nend - 1; i >= 0; i--) {
            Val *r = exec_block_value(end_bodies[i]);
            vdec(r);
            if (flow == 4) break;
            flow = 0;
        }
        if (save_flow == 4) flow = 4;
        else if (save_flow == 5) flow = 5;
    }
    /* close open files (flush writes) */
    for (i = 3; i < MAXFH; i++)
        if (fhs[i].used) fh_close(i);
    if (flow == 4) {
        out_str(errmsg);
        if (errmsg[0] &&
            errmsg[slen(errmsg)-1] != '\n') {
            char buf[32];
            scpy(buf, " at ");
            scpy(buf + slen(buf),
                 script_name ? script_name : "-e");
            scpy(buf + slen(buf), " line ");
            fmt_long(err_line(p), buf + slen(buf));
            scpy(buf + slen(buf), ".\n");
            out_str(buf);
        }
        return exitcode ? exitcode : 255;
    }
    return exitcode;
}

