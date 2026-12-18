/* tash11.c - TASH builtins (first half) */
#include "tash.h"
int read_line_stdin(char *buf, int cap)
{
    int n;
    n = 0;
    if (inon) {
        while (inpos < inlen && n < cap - 1) {
            char c;
            c = inbuf[inpos];
            inpos++;
            if (c == '\n')
                break;
            if (c != '\r') {
                buf[n] = c;
                n++;
            }
        }
        buf[n] = 0;
        if (n == 0 && inpos >= inlen)
            return -1;
        return n;
    }
    n = __cc_getlin(buf, cap - 1);
    if (n < 0)
        return -1;
    buf[n] = 0;
    return n;
}
void print_escaped(char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        if (s[i] == '\\' && s[i + 1]) {
            i++;
            if (s[i] == 'n')
                out_c('\n');
            else if (s[i] == 't')
                out_c('\t');
            else if (s[i] == 'r')
                out_c('\r');
            else if (s[i] == 'c')
                return;
            else
                out_c(s[i] & 255);
            i++;
        } else {
            out_c(s[i] & 255);
            i++;
        }
    }
}
int run_builtin(int argc, char **argv, int *handled)
{
    int i;
    *handled = 1;
    if (argc == 0)
        return last_status;
    if (s_eq(argv[0], "echo")) {
        int newline;
        int escape;
        newline = 1;
        escape = 0;
        i = 1;
        while (i < argc && argv[i][0] == '-' &&
               argv[i][1] &&
               (argv[i][1] == 'n' ||
                argv[i][1] == 'e' ||
                argv[i][1] == 'E')) {
            int j;
            for (j = 1; argv[i][j]; j++) {
                if (argv[i][j] == 'n')
                    newline = 0;
                if (argv[i][j] == 'e')
                    escape = 1;
                if (argv[i][j] == 'E')
                    escape = 0;
            }
            i++;
        }
        {
            int first;
            first = 1;
            for (; i < argc; i++) {
            if (!first)
                out_c(' ');
            first = 0;
            if (escape)
                print_escaped(argv[i]);
            else
                out_s(argv[i]);
            }
        }
        if (newline)
            out_c('\n');
        return 0;
    }
    if (s_eq(argv[0], "printf")) {
        char *fmt;
        int argi;
        if (argc < 2)
            return 1;
        fmt = argv[1];
        argi = 2;
        do {
            i = 0;
            while (fmt[i]) {
                if (fmt[i] == '%' && fmt[i + 1]) {
                    i++;
                    if (fmt[i] == '%')
                        out_c('%');
                    else if (fmt[i] == 's' ||
                             fmt[i] == 'd' ||
                             fmt[i] == 'i' ||
                             fmt[i] == 'c') {
                        char *a;
                        a = argi < argc ?
                            argv[argi] : "";
                        if (fmt[i] == 'd' ||
                            fmt[i] == 'i')
                            out_i(atoi_(a));
                        else if (fmt[i] == 'c')
                            out_c(a[0] ? a[0] : ' ');
                        else
                            out_s(a);
                        argi++;
                    } else {
                        out_c('%');
                        out_c(fmt[i] & 255);
                    }
                    i++;
                } else if (fmt[i] == '\\' &&
                           fmt[i + 1]) {
                    char one[4];
                    one[0] = '\\';
                    one[1] = fmt[i + 1];
                    one[2] = 0;
                    print_escaped(one);
                    i += 2;
                } else {
                    out_c(fmt[i] & 255);
                    i++;
                }
            }
        } while (argi < argc);
        return 0;
    }
    if (s_eq(argv[0], "true") || s_eq(argv[0], ":"))
        return 0;
    if (s_eq(argv[0], "false"))
        return 1;
    if (s_eq(argv[0], "test"))
        return test_eval(argc - 1, argv + 1);
    if (s_eq(argv[0], "[")) {
        if (argc < 2 ||
            !s_eq(argv[argc - 1], "]")) {
            out_s("TASH: [: missing ]\n");
            return 2;
        }
        return test_eval(argc - 2, argv + 1);
    }
    if (s_eq(argv[0], "exit")) {
        exit_status = argc >= 2 ? atoi_(argv[1]) :
            last_status;
        flow = 4;
        return exit_status;
    }
    if (s_eq(argv[0], "return")) {
        if (func_depth == 0 && loop_depth == 0) {
            /* return outside function: act as
               exit in script, error documented */
            exit_status = argc >= 2 ?
                atoi_(argv[1]) : last_status;
            flow = 4;
            return exit_status;
        }
        ret_status = argc >= 2 ? atoi_(argv[1]) :
            last_status;
        flow = 3;
        return ret_status;
    }
    if (s_eq(argv[0], "break")) {
        flow = 1;
        flow_n = argc >= 2 ? atoi_(argv[1]) : 1;
        if (flow_n < 1)
            flow_n = 1;
        return 0;
    }
    if (s_eq(argv[0], "continue")) {
        flow = 2;
        flow_n = argc >= 2 ? atoi_(argv[1]) : 1;
        if (flow_n < 1)
            flow_n = 1;
        return 0;
    }
    if (s_eq(argv[0], "shift")) {
        int n;
        n = argc >= 2 ? atoi_(argv[1]) : 1;
        if (n < 0 || n > npos)
            return 1;
        for (i = n; i < npos; i++)
            s_ncpy(posargs[i - n], posargs[i],
                   FIELDSZ);
        npos -= n;
        return 0;
    }
    if (s_eq(argv[0], "set")) {
        if (argc == 1) {
            for (i = 0; i < nvar; i++)
                if (vframe[i] >= 0 &&
                    vname[i][0]) {
                    out_s(vname[i]);
                    out_c('=');
                    out_s(vval[i]);
                    out_c('\n');
                }
            return 0;
        }
        if (s_eq(argv[1], "--")) {
            npos = 0;
            for (i = 2; i < argc && npos < 5;
                 i++) {
                s_ncpy(posargs[npos], argv[i],
                       FIELDSZ);
                npos++;
            }
            return 0;
        }
        for (i = 1; i < argc; i++) {
            char *a;
            int on;
            a = argv[i];
            on = 1;
            if (a[0] == '+')
                on = 0;
            else if (a[0] != '-')
                continue;
            {
                int j;
                for (j = 1; a[j]; j++) {
                    if (a[j] == 'e')
                        errexit = on;
                    if (a[j] == 'u')
                        nounset = on;
                    if (a[j] == 'x')
                        xtrace = on;
                }
            }
        }
        return 0;
    }
    if (s_eq(argv[0], "export") ||
        s_eq(argv[0], "readonly") ||
        s_eq(argv[0], "local")) {
        int is_local;
        is_local = s_eq(argv[0], "local");
        if (argc == 1) {
            for (i = 0; i < nvar; i++)
                if (vframe[i] >= 0 &&
                    vname[i][0] &&
                    (is_local ||
                     vexp[i])) {
                    out_s(argv[0]);
                    out_c(' ');
                    out_s(vname[i]);
                    out_c('=');
                    out_s(vval[i]);
                    out_c('\n');
                }
            return 0;
        }
        for (i = 1; i < argc; i++) {
            char *eq;
            int j;
            eq = NULL;
            for (j = 0; argv[i][j]; j++)
                if (argv[i][j] == '=') {
                    eq = argv[i] + j;
                    break;
                }
            if (eq) {
                char name[16];
                int n;
                n = eq - argv[i];
                if (n > 15)
                    n = 15;
                for (j = 0; j < n; j++)
                    name[j] = argv[i][j];
                name[n] = 0;
                if (is_local && curframe > 0) {
                    /* create local directly */
                    int k;
                    int found;
                    found = -1;
                    for (k = 0; k < nvar; k++)
                        if (vframe[k] == curframe &&
                            s_eq(vname[k], name))
                            found = k;
                    if (found < 0 && nvar < MAXVAR) {
                        found = nvar;
                        nvar++;
                        s_ncpy(vname[found], name,
                               16);
                        vframe[found] = curframe;
                        vexp[found] = 0;
                    }
                    if (found >= 0)
                        s_ncpy(vval[found], eq + 1,
                               FIELDSZ);
                } else
                    set_var_exp(name, eq + 1,
                                is_local ? -1 : 1);
            } else if (!is_local) {
                char *v;
                v = get_var(argv[i]);
                set_var_exp(argv[i], v ? v : "", 1);
            } else if (curframe > 0) {
                int k;
                int found;
                found = -1;
                for (k = 0; k < nvar; k++)
                    if (vframe[k] == curframe &&
                        s_eq(vname[k], argv[i]))
                        found = k;
                if (found < 0 && nvar < MAXVAR) {
                    found = nvar;
                    nvar++;
                    s_ncpy(vname[found], argv[i],
                           16);
                    vframe[found] = curframe;
                    vexp[found] = 0;
                    vval[found][0] = 0;
                }
            }
        }
        return 0;
    }
    if (s_eq(argv[0], "unset")) {
        int status;
        status = 0;
        for (i = 1; i < argc; i++) {
            int fi;
            int found;
            found = 0;
            for (fi = 0; fi < nfunc; fi++)
                if (s_eq(fname[fi], argv[i])) {
                    fname[fi][0] = 0;
                    found = 1;
                }
            if (unset_var(argv[i]))
                found = 1;
            if (!found)
                status = 0;
        }
        return status;
    }
    if (s_eq(argv[0], "pwd")) {
        char *v;
        v = get_var("PWD");
        out_s(v ? v : "/");
        out_c('\n');
        return 0;
    }
    if (s_eq(argv[0], "cd")) {
        char *dir;
        char *old;
        dir = argc >= 2 ? argv[1] : get_var("HOME");
        if (!dir)
            dir = "/";
        if (s_eq(dir, "-")) {
            dir = get_var("OLDPWD");
            if (!dir)
                return 1;
            out_s(dir);
            out_c('\n');
        }
        old = get_var("PWD");
        set_var_exp("OLDPWD", old ? old : "/", 1);
        set_var_exp("PWD", dir, 1);
        return 0;
    }
    return run_builtin2(argc, argv, handled);
}
