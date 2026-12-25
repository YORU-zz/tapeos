/* tash6.c - TASH main (resident) */
#include "tash.h"
static void init_state(void)
{
    nvar = 0;
    nfunc = 0;
    curframe = 0;
    nextframe = 1;
    last_status = 0;
    flow = 0;
    flow_n = 0;
    loop_depth = 0;
    func_depth = 0;
    errexit = 0;
    nounset = 0;
    xtrace = 0;
    errflag = 0;
    errmsg[0] = 0;
    capon = 0;
    caplen = 0;
    inon = 0;
    inpos = 0;
    inlen = 0;
    npos = 0;
    nalias = 0;
    alias_depth = 0;
    ntrap = 0;
    trap_running = 0;
    go_pos = 0;
    go_last_ind = 0;
    glob_ok = 1;
    glob_pending = 0;
    nested_depth = 0;
    outer_nfunc = 0;
    ss_depth = 0;
    s_cpy(posname, "TASH");
    set_var_exp("IFS", " \t\n", 1);
    set_var_exp("HOME", "/", 1);
    set_var_exp("PS1", "$ ", 0);
    set_var_exp("PS2", "> ", 0);
}
int tash_main(int argc, char **argv)
{
    int i;
    int interactive;
    init_state();
    if (argc >= 1 &&
        (s_eq(argv[0], "-V") ||
         s_eq(argv[0], "--version"))) {
        out_s("TASH (TINY ASH)\r\n");
        return 0;
    }
    if (argc >= 1 && s_eq(argv[0], "-h")) {
        out_s("TASH (TINY ASH)\r\n");
        out_s("USAGE: TASH [SCRIPT [ARGS...]]\r\n");
        out_s("       TASH -c CODE [NAME [ARGS...]]\r\n");
        return 0;
    }
    interactive = 0;
    if (argc < 1) {
        interactive = 1;
    } else if (s_eq(argv[0], "-c")) {
        if (argc < 2) {
            out_s("TASH: -c needs code\r\n");
            return 2;
        }
        s_ncpy(srcbuf, argv[1], SRCSZ);
        if (argc >= 3)
            s_ncpy(posname, argv[2], 16);
        npos = 0;
        for (i = 3; i < argc && npos < 5; i++) {
            s_ncpy(posargs[npos], argv[i],
                   FIELDSZ);
            npos++;
        }
    } else if (argv[0][0] == '-' &&
               argv[0][1] && argv[0][2] == 0 &&
               (argv[0][1] == 'e' ||
                argv[0][1] == 'x' ||
                argv[0][1] == 'u')) {
        if (argv[0][1] == 'e')
            errexit = 1;
        if (argv[0][1] == 'x')
            xtrace = 1;
        if (argv[0][1] == 'u')
            nounset = 1;
        if (argc < 2) {
            interactive = 1;
        } else {
            if (load_file(argv[1], srcbuf,
                          SRCSZ) < 0) {
                out_s("TASH: LOAD ERROR\r\n");
                return 127;
            }
            s_ncpy(posname, argv[1], 16);
            npos = 0;
            for (i = 2; i < argc && npos < 5;
                 i++) {
                s_ncpy(posargs[npos], argv[i],
                       FIELDSZ);
                npos++;
            }
        }
    } else {
        if (load_file(argv[0], srcbuf, SRCSZ) < 0) {
            out_s("TASH: LOAD ERROR\r\n");
            return 127;
        }
        s_ncpy(posname, argv[0], 16);
        npos = 0;
        for (i = 1; i < argc && npos < 5; i++) {
            s_ncpy(posargs[npos], argv[i],
                   FIELDSZ);
            npos++;
        }
    }
    if (interactive) {
        char *line;
        int len;
        int status;
        line = line_buf;
        status = 0;
        for (;;) {
            char *ps1;
            ps1 = get_var("PS1");
            out_s(ps1 ? ps1 : "$ ");
            len = __cc_getlin(line, 127);
            if (len < 0)
                break;
            line[len] = 0;
            if (s_eq(line, "exit"))
                break;
            exec_list_str(line);
            if (flow == 4) {
                flow = 0;
                status = exit_status;
                break;
            }
            flow = 0;
            errflag = 0;
        }
        if (!status)
            status = last_status;
        last_status = status;
        run_exit_trap();
        if (flow == 4)
            return exit_status;
        return status;
    }
    /* shebang */
    if (srcbuf[0] == '#' && srcbuf[1] == '!') {
        i = 0;
        while (srcbuf[i] && srcbuf[i] != '\n') {
            srcbuf[i] = ' ';
            i++;
        }
    }
    tokenize(srcbuf);
    exec_list(0, ntok);
    {
        int status;
        if (flow == 4)
            status = exit_status;
        else if (errflag) {
            out_s("TASH: ");
            out_s(errmsg);
            out_s("\r\n");
            status = 2;
        } else
            status = last_status;
        flow = 0;
        last_status = status;
        run_exit_trap();
        if (flow == 4)
            return exit_status;
        return status;
    }
}
