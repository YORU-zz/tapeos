/* tash21.c - TASH B27 empty-cell fill:
   alias/unalias, getopts, trap (EXIT fires),
   subshell rollback.  See docs/lang-tash.md
   for the enumerated matrix and the cells
   that stay empty (job control, signal
   delivery) with their reasons. */
#include "tash.h"

/* ---- alias ---- */
int alias_find(char *name)
{
    int i;
    for (i = 0; i < nalias; i++)
        if (s_eq(alias_name[i], name))
            return i;
    return -1;
}
static int alias_set(char *name, char *val)
{
    int i;
    i = alias_find(name);
    if (i < 0) {
        if (nalias >= MAXALIAS)
            return -1;
        i = nalias;
        nalias++;
        s_ncpy(alias_name[i], name, 16);
    }
    s_ncpy(alias_val[i], val, FIELDSZ);
    return 0;
}
static void alias_print(int i)
{
    out_s(alias_name[i]);
    out_s("='");
    out_s(alias_val[i]);
    out_s("'\n");
}
static int alias_builtin(int argc, char **argv)
{
    int i;
    int status;
    status = 0;
    if (s_eq(argv[0], "unalias")) {
        if (argc >= 2 && s_eq(argv[1], "-a")) {
            nalias = 0;
            return 0;
        }
        for (i = 1; i < argc; i++) {
            int j;
            j = alias_find(argv[i]);
            if (j < 0) {
                out_s("TASH: unalias: ");
                out_s(argv[i]);
                out_s(": not found\n");
                status = 1;
            } else {
                nalias--;
                s_cpy(alias_name[j],
                      alias_name[nalias]);
                s_cpy(alias_val[j],
                      alias_val[nalias]);
            }
        }
        return status;
    }
    if (argc == 1) {
        for (i = 0; i < nalias; i++)
            alias_print(i);
        return 0;
    }
    for (i = 1; i < argc; i++) {
        int j;
        int eq;
        eq = -1;
        for (j = 0; argv[i][j]; j++)
            if (argv[i][j] == '=') {
                eq = j;
                break;
            }
        if (eq > 0) {
            char name[16];
            int k;
            for (k = 0; k < eq && k < 15; k++)
                name[k] = argv[i][k];
            name[k] = 0;
            if (alias_set(name, argv[i] + eq + 1)
                    < 0) {
                out_s("TASH: alias: table full\n");
                status = 1;
            }
        } else {
            j = alias_find(argv[i]);
            if (j < 0) {
                out_s("TASH: alias: ");
                out_s(argv[i]);
                out_s(": not found\n");
                status = 1;
            } else
                alias_print(j);
        }
    }
    return status;
}

/* Alias substitution at command position:
   rebuild the command line as text (raw token
   text keeps quotes and expansions intact) and
   run it through exec_list_str.  Leading
   NAME=value assignments are carried over.
   A name already being expanded is not
   expanded again (the POSIX self-reference
   rule, which also stops alias loops).
   Heredoc commands are not alias-expanded. */
static int assign_shaped(char *w)
{
    int i;
    if (!is_name_start(w[0] & 255))
        return 0;
    i = 0;
    while (is_name_char(w[i] & 255))
        i++;
    if (w[i] == '+' && w[i + 1] == '=')
        i++;
    return w[i] == '=';
}
int alias_try(int s, int e, int *status)
{
    int i;
    int j;
    int ai;
    char *buf;
    int len;
    j = s;
    while (j < e && toktype[j] == TK_WORD &&
           assign_shaped(toktext[j]))
        j++;
    if (j >= e || toktype[j] != TK_WORD)
        return 0;
    if (j + 1 < e && toktype[j + 1] == TK_LP)
        return 0;       /* function definition */
    ai = alias_find(toktext[j]);
    if (ai < 0)
        return 0;
    for (i = 0; i < alias_depth; i++)
        if (s_eq(alias_active[i], toktext[j]))
            return 0;
    if (alias_depth >= 3)
        return 0;
    buf = line_buf;
    len = 0;
    buf[0] = 0;
    for (i = s; i < e; i++) {
        char *piece;
        if (i == j)
            piece = alias_val[ai];
        else if (toktype[i] == TK_WORD)
            piece = toktext[i];
        else if (toktype[i] == TK_GT)
            piece = ">";
        else if (toktype[i] == TK_APP)
            piece = ">>";
        else if (toktype[i] == TK_LT)
            piece = "<";
        else
            return 0;
        if (len + s_len(piece) + 2 > 127) {
            out_s("TASH: alias expansion "
                  "too long\n");
            *status = 2;
            return 1;
        }
        if (len)
            buf[len++] = ' ';
        s_cpy(buf + len, piece);
        len = s_len(buf);
    }
    s_ncpy(alias_active[alias_depth],
           alias_name[ai], 16);
    alias_depth++;
    *status = exec_list_str(buf);
    alias_depth--;
    last_status = *status;
    return 1;
}

/* ---- getopts ---- */
static void go_set_ind(int ind, int pos)
{
    char buf[12];
    itoa_(ind, buf);
    set_var("OPTIND", buf);
    go_pos = pos;
    go_last_ind = ind;
}
static int getopts_builtin(int argc, char **argv)
{
    char *opts;
    char *var;
    char *arg;
    char *v;
    int ind;
    int pos;
    int c;
    int i;
    int silent;
    int nargs;
    if (argc < 3) {
        out_s("TASH: getopts: usage: getopts "
              "optstring name [args]\n");
        return 2;
    }
    opts = argv[1];
    var = argv[2];
    silent = opts[0] == ':';
    v = get_var("OPTIND");
    ind = v ? atoi_(v) : 1;
    if (ind < 1)
        ind = 1;
    if (ind != go_last_ind)
        go_pos = 0;
    nargs = argc >= 4 ? argc - 3 : npos;
    if (ind > nargs) {
        go_set_ind(ind, 0);
        return 1;
    }
    arg = argc >= 4 ? argv[3 + ind - 1] :
        posargs[ind - 1];
    if (s_eq(arg, "--")) {
        go_set_ind(ind + 1, 0);
        return 1;
    }
    if (arg[0] != '-' || arg[1] == 0) {
        go_set_ind(ind, 0);
        return 1;
    }
    pos = go_pos ? go_pos : 1;
    c = arg[pos] & 255;
    /* find c in optstring */
    i = silent ? 1 : 0;
    while (opts[i] && (opts[i] & 255) != c)
        i++;
    if (!opts[i]) {
        char one[2];
        one[0] = '?';
        one[1] = 0;
        set_var(var, one);
        if (silent) {
            one[0] = c;
            set_var("OPTARG", one);
        } else {
            out_s("TASH: illegal option -- ");
            out_c(c);
            out_c('\n');
            set_var("OPTARG", "");
        }
        if (arg[pos + 1])
            go_set_ind(ind, pos + 1);
        else
            go_set_ind(ind + 1, 0);
        return 0;
    }
    {
        char one[2];
        one[0] = c;
        one[1] = 0;
        if (opts[i + 1] == ':') {
            /* option takes an argument */
            if (arg[pos + 1]) {
                set_var(var, one);
                set_var("OPTARG", arg + pos + 1);
                go_set_ind(ind + 1, 0);
                return 0;
            }
            if (ind + 1 <= nargs) {
                set_var(var, one);
                set_var("OPTARG",
                        argc >= 4 ?
                        argv[3 + ind] :
                        posargs[ind]);
                go_set_ind(ind + 2, 0);
                return 0;
            }
            if (silent) {
                set_var(var, ":");
                set_var("OPTARG", one);
            } else {
                out_s("TASH: option requires "
                      "an argument -- ");
                out_c(c);
                out_c('\n');
                set_var(var, "?");
                set_var("OPTARG", "");
            }
            go_set_ind(ind + 1, 0);
            return 0;
        }
        set_var(var, one);
        set_var("OPTARG", "");
        if (arg[pos + 1])
            go_set_ind(ind, pos + 1);
        else
            go_set_ind(ind + 1, 0);
        return 0;
    }
}

int tash21_builtin(int argc, char **argv,
                   int *handled)
{
    *handled = 1;
    if (s_eq(argv[0], "alias") ||
        s_eq(argv[0], "unalias"))
        return alias_builtin(argc, argv);
    if (s_eq(argv[0], "getopts"))
        return getopts_builtin(argc, argv);
    *handled = 0;
    return 127;
}
