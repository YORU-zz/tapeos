/* tclas4.c - Tiny Pascal front end.
 * Subset: program, const, var (integer/
 * string/boolean, array[lo..hi] of integer),
 * procedure/function with value parameters
 * and recursion, begin/end, if/then/else,
 * while/do, repeat/until, for/to/downto/do,
 * case/of (integer labels, else), write/
 * writeln, readln/read (from argv), div/mod,
 * and/or/not.  Integers and short strings
 * only; no records, sets, pointers, files,
 * or real numbers. */
#include "tclas.h"
#define MAXPROC 12
static char procname[MAXPROC][NAMELEN];
static char procparams[MAXPROC][64];
static char *procbody[MAXPROC];
static int procisfunc[MAXPROC];
static int nproc;
static int depth;
static int flow; /* 1 break-ish exit proc */
static void skip_sep(void)
{
    for (;;) {
        while (*ep == ' ' || *ep == '\t' ||
               *ep == '\n' || *ep == '\r')
            ep++;
        if (*ep == '{') {
            while (*ep && *ep != '}')
                ep++;
            if (*ep == '}')
                ep++;
            continue;
        }
        if (ep[0] == '(' && ep[1] == '*') {
            ep += 2;
            while (*ep && !(ep[0] == '*' &&
                            ep[1] == ')'))
                ep++;
            if (*ep)
                ep += 2;
            continue;
        }
        break;
    }
}
static int pkw(char *w)
{
    skip_sep();
    return kw(w);
}
static int ppeek(char *w)
{
    skip_sep();
    return peek_kw(w);
}
static void exec_stmt(void);
static void skip_block(void);
static void skip_stmt(void)
{
    int nest;
    skip_sep();
    if (pkw("BEGIN")) {
        skip_block();
        return;
    }
    nest = 0;
    while (*ep) {
        skip_sep();
        if (ppeek("BEGIN")) {
            pkw("BEGIN");
            nest++;
            continue;
        }
        if (ppeek("END")) {
            if (nest == 0)
                break;
            pkw("END");
            nest--;
            continue;
        }
        if (nest == 0 && (*ep == ';' ||
            ppeek("ELSE") || ppeek("UNTIL")))
            break;
        if (*ep == '(' || *ep == '[')
            nest++;
        else if (*ep == ')' || *ep == ']')
            nest--;
        else if (is_str_start()) {
            char buf[STRLEN];
            parse_str(buf, STRLEN);
            continue;
        }
        ep++;
    }
}

static void exec_block(void)
{
    /* BEGIN already consumed */
    for (;;) {
        skip_sep();
        if (*ep == 0 || ppeek("END"))
            break;
        if (*ep == ';') {
            ep++;
            continue;
        }
        exec_stmt();
        if (eerr || flow)
            break;
        skip_sep();
        if (*ep == ';')
            ep++;
    }
    pkw("END");
}
static void skip_block(void)
{
    int nest;
    nest = 0;
    for (;;) {
        skip_sep();
        if (*ep == 0)
            return;
        if (ppeek("BEGIN")) {
            pkw("BEGIN");
            nest++;
        } else if (ppeek("END")) {
            pkw("END");
            nest--;
            if (nest <= 0)
                return;
        } else if (is_str_start()) {
            char buf[STRLEN];
            parse_str(buf, STRLEN);
        } else
            ep++;
    }
}
static void parse_var_decl(void)
{
    char name[NAMELEN];
    static char names[8][NAMELEN];
    for (;;) {
        int nn;
        int i;
        int type;
        int dim;
        nn = 0;
        for (;;) {
            skip_sep();
            read_name(name);
            if (!name[0])
                break;
            if (nn < 8)
                s_ncpy(names[nn++], name,
                       NAMELEN);
            skip_sep();
            if (*ep == ',') {
                ep++;
                continue;
            }
            break;
        }
        skip_sep();
        if (*ep == ':')
            ep++;
        type = 0;
        dim = 0;
        skip_sep();
        if (pkw("ARRAY")) {
            int lo;
            int hi;
            skip_sep();
            if (*ep == '[')
                ep++;
            lo = parse_expr();
            skip_sep();
            if (ep[0] == '.' && ep[1] == '.')
                ep += 2;
            hi = parse_expr();
            dim = hi + 1;
            if (dim > MAXARR)
                dim = MAXARR;
            skip_sep();
            if (*ep == ']')
                ep++;
            pkw("OF");
            pkw("INTEGER");
            (void)lo;
        } else if (pkw("STRING") || pkw("CHAR"))
            type = 1;
        else {
            /* INTEGER / BOOLEAN / REAL(trunc) */
            skip_sep();
            read_name(name);
        }
        for (i = 0; i < nn; i++)
            make_var(names[i], type, dim);
        skip_sep();
        if (*ep == ';')
            ep++;
        skip_sep();
        if (ppeek("BEGIN") || ppeek("PROCEDURE") ||
            ppeek("FUNCTION") || ppeek("VAR") ||
            ppeek("CONST") || *ep == 0)
            break;
    }
}
static void parse_const_decl(void)
{
    char name[NAMELEN];
    char buf[STRLEN];
    for (;;) {
        skip_sep();
        read_name(name);
        if (!name[0])
            break;
        skip_sep();
        if (*ep == '=')
            ep++;
        skip_sep();
        if (is_str_start()) {
            parse_str(buf, STRLEN);
            make_var(name, 1, 0);
            set_sval(name, buf);
        } else {
            int v;
            v = parse_expr();
            make_var(name, 0, 0);
            set_ival(name, -1, v);
        }
        skip_sep();
        if (*ep == ';')
            ep++;
        skip_sep();
        if (ppeek("BEGIN") || ppeek("PROCEDURE") ||
            ppeek("FUNCTION") || ppeek("VAR") ||
            ppeek("CONST") || *ep == 0)
            break;
    }
}
static int find_proc(char *name)
{
    int i;
    for (i = 0; i < nproc; i++)
        if (s_eq(procname[i], name))
            return i;
    return -1;
}
static int call_proc(int pi, int *args, int nargs)
{
    int saved_frame;
    int saved_flow;
    int saved_nvar;
    char *save;
    int rv;
    saved_nvar = nvar;
    saved_frame = curframe;
    curframe = saved_frame + 1;
    {
        /* static: used only during parameter
           setup, before the body runs, so a
           recursive call may reuse it (B40 stack) */
        static char pname[NAMELEN];
        int i;
        save = ep;
        ep = procparams[pi];
        i = 0;
        for (;;) {
            skip_sep();
            if (ppeek("VAR"))
                pkw("VAR");
            read_name(pname);
            if (!pname[0])
                break;
            skip_sep();
            if (*ep == ':') {
                ep++;
                skip_sep();
                read_name(pname + 0); /* type,
                    overwrites: re-read below */
            }
            i++;
            skip_sep();
            if (*ep == ';' || *ep == ',') {
                ep++;
                continue;
            }
            break;
        }
        ep = save;
        /* second pass with correct names */
        ep = procparams[pi];
        i = 0;
        for (;;) {
            static char tn[NAMELEN];
            skip_sep();
            if (ppeek("VAR"))
                pkw("VAR");
            read_name(pname);
            if (!pname[0])
                break;
            make_var(pname, 0, 0);
            set_ival(pname, -1,
                     i < nargs ? args[i] : 0);
            i++;
            skip_sep();
            if (*ep == ':') {
                ep++;
                skip_sep();
                read_name(tn);
            }
            skip_sep();
            if (*ep == ';' || *ep == ',') {
                ep++;
                continue;
            }
            break;
        }
        ep = save;
    }
    if (procisfunc[pi]) {
        make_var(procname[pi], 0, 0);
        set_ival(procname[pi], -1, 0);
    }
    save = ep;
    ep = procbody[pi];
    saved_flow = flow;
    flow = 0;
    depth++;
    if (depth > 8)
        seterr("call too deep");
    else if (pkw("BEGIN"))
        exec_block();
    else
        exec_stmt();
    depth--;
    rv = procisfunc[pi] ?
         get_ival(procname[pi], -1) : 0;
    flow = saved_flow;
    ep = save;
    curframe = saved_frame;
    nvar = saved_nvar;
    return rv;
}
int pascal_call(char *name, int *handled)
{
    int args[8];
    int nargs;
    int pi;
    pi = find_proc(name);
    if (pi < 0) {
        *handled = 0;
        return 0;
    }
    *handled = 1;
    nargs = 0;
    skip_sep();
    if (*ep == '(') {
        ep++;
        skip_sep();
        if (*ep != ')')
            for (;;) {
                if (nargs < 8)
                    args[nargs++] = parse_expr();
                else
                    parse_expr();
                skip_sep();
                if (*ep == ',') {
                    ep++;
                    continue;
                }
                break;
            }
        skip_sep();
        if (*ep == ')')
            ep++;
    }
    return call_proc(pi, args, nargs);
}
static void exec_stmt(void)
{
    char name[NAMELEN];
    static char buf[STRLEN];
    int v;
    skip_sep();
    if (*ep == 0 || ppeek("END") || ppeek("ELSE") ||
        ppeek("UNTIL"))
        return;
    if (pkw("BEGIN")) {
        exec_block();
        return;
    }
    if (pkw("IF")) {
        int cond;
        cond = parse_expr();
        pkw("THEN");
        if (cond) {
            exec_stmt();
            skip_sep();
            if (*ep == ';') {
                /* lookahead for ELSE */
                char *save;
                save = ep;
                ep++;
                skip_sep();
                if (ppeek("ELSE")) {
                    pkw("ELSE");
                    /* skip else stmt */
                    {
                        char *s2;
                        s2 = ep;
                        /* execute into void by
                           skipping a block/stmt:
                           use depth guard */
                        (void)s2;
                        /* simplest: parse and
                           discard via skip */
                        skip_stmt();
                    }
                } else
                    ep = save;
            } else if (ppeek("ELSE")) {
                pkw("ELSE");
                skip_stmt();
            }
        } else {
            /* skip then-stmt */
            if (pkw("BEGIN"))
                skip_block();
            else {
                int nest;
                nest = 0;
                while (*ep) {
                    if (*ep == '(' || *ep == '[')
                        nest++;
                    else if (*ep == ')' ||
                             *ep == ']')
                        nest--;
                    else if (*ep == ';' &&
                             nest == 0)
                        break;
                    else if (ppeek("END") &&
                             nest == 0)
                        break;
                    else if (ppeek("ELSE") &&
                             nest == 0)
                        break;
                    ep++;
                }
            }
            skip_sep();
            if (*ep == ';') {
                char *save;
                save = ep;
                ep++;
                skip_sep();
                if (!ppeek("ELSE"))
                    ep = save;
            }
            if (pkw("ELSE"))
                exec_stmt();
        }
        return;
    }
    if (pkw("WHILE")) {
        char *condp;
        char *bodyp;
        char *after;
        condp = ep;
        /* find body start: after DO */
        {
            int nest;
            nest = 0;
            while (*ep) {
                if (*ep == '(')
                    nest++;
                else if (*ep == ')')
                    nest--;
                else if (nest == 0 && ppeek("DO"))
                    break;
                ep++;
            }
            pkw("DO");
        }
        bodyp = ep;
        depth++;
        for (;;) {
            ep = condp;
            if (!parse_expr() || eerr)
                break;
            pkw("DO");
            exec_stmt();
            if (eerr || flow)
                break;
        }
        depth--;
        /* skip body once to land after it */
        ep = bodyp;
        skip_stmt();
        after = ep;
        ep = after;
        return;
    }
    if (pkw("REPEAT")) {
        char *bodyp;
        bodyp = ep;
        depth++;
        for (;;) {
            ep = bodyp;
            for (;;) {
                skip_sep();
                if (ppeek("UNTIL") || *ep == 0)
                    break;
                if (*ep == ';') {
                    ep++;
                    continue;
                }
                exec_stmt();
                if (eerr || flow)
                    break;
                skip_sep();
                if (*ep == ';')
                    ep++;
            }
            pkw("UNTIL");
            if (parse_expr() || eerr || flow)
                break;
        }
        depth--;
        return;
    }
    if (pkw("FOR")) {
        int from;
        int to;
        int down;
        char *bodyp;
        char varname[NAMELEN];
        read_name(name);
        s_cpy(varname, name);
        skip_sep();
        if (ep[0] == ':' && ep[1] == '=')
            ep += 2;
        from = parse_expr();
        down = 0;
        if (pkw("DOWNTO"))
            down = 1;
        else
            pkw("TO");
        to = parse_expr();
        pkw("DO");
        bodyp = ep;
        set_ival(varname, -1, from);
        depth++;
        for (;;) {
            v = get_ival(varname, -1);
            if (down ? v < to : v > to)
                break;
            ep = bodyp;
            exec_stmt();
            if (eerr || flow)
                break;
            set_ival(varname, -1,
                     get_ival(varname, -1) +
                     (down ? -1 : 1));
        }
        depth--;
        ep = bodyp;
        skip_stmt();
        return;
    }
    if (pkw("CASE")) {
        int sel;
        int done;
        sel = parse_expr();
        pkw("OF");
        done = 0;
        for (;;) {
            skip_sep();
            if (ppeek("END")) {
                pkw("END");
                break;
            }
            if (pkw("ELSE")) {
                if (!done)
                    exec_stmt();
                else
                    skip_stmt();
                skip_sep();
                if (*ep == ';')
                    ep++;
                continue;
            }
            {
                int lab;
                int match;
                lab = parse_expr();
                match = lab == sel;
                skip_sep();
                while (*ep == ',') {
                    ep++;
                    lab = parse_expr();
                    if (lab == sel)
                        match = 1;
                    skip_sep();
                }
                if (*ep == ':')
                    ep++;
                if (match && !done) {
                    exec_stmt();
                    done = 1;
                } else if (pkw("BEGIN"))
                    skip_block();
                else {
                    int nest;
                    nest = 0;
                    while (*ep) {
                        if (*ep == '(' ||
                            *ep == '[')
                            nest++;
                        else if (*ep == ')' ||
                                 *ep == ']')
                            nest--;
                        else if (*ep == ';' &&
                                 nest == 0)
                            break;
                        else if (ppeek("END") &&
                                 nest == 0)
                            break;
                        ep++;
                    }
                }
                skip_sep();
                if (*ep == ';')
                    ep++;
            }
        }
        return;
    }
    if (ppeek("WRITELN") || ppeek("WRITE")) {
        int nl;
        nl = ppeek("WRITELN");
        if (nl)
            pkw("WRITELN");
        else
            pkw("WRITE");
        skip_sep();
        if (*ep == '(') {
            ep++;
            print_expr_list(0);
            skip_sep();
            if (*ep == ')')
                ep++;
        }
        if (nl)
            out_s("\r\n");
        return;
    }
    if (ppeek("READLN") || ppeek("READ")) {
        if (ppeek("READLN"))
            pkw("READLN");
        else
            pkw("READ");
        int ok;
        skip_sep();
        if (*ep == '(') {
            ep++;
            for (;;) {
                read_name(name);
                if (!name[0])
                    break;
                v = next_arg_int(&ok);
                if (!ok)
                    seterr("READLN needs an "
                           "argument");
                else
                    set_ival(name, -1, v);
                skip_sep();
                if (*ep == ',') {
                    ep++;
                    continue;
                }
                break;
            }
            skip_sep();
            if (*ep == ')')
                ep++;
        }
        return;
    }
    if (pkw("EXIT")) {
        flow = 1;
        return;
    }
    /* assignment or procedure call */
    {
        char *save;
        int idx;
        save = ep;
        read_name(name);
        if (!name[0]) {
            seterr("statement expected");
            if (*ep)
                ep++;
            return;
        }
        idx = -1;
        skip_sep();
        if (*ep == '[') {
            ep++;
            idx = parse_expr();
            skip_sep();
            if (*ep == ']')
                ep++;
            skip_sep();
        }
        if (ep[0] == ':' && ep[1] == '=') {
            ep += 2;
            skip_sep();
            if (is_str_start()) {
                parse_str(buf, STRLEN);
                set_sval(name, buf);
            } else {
                v = parse_expr();
                set_ival(name, idx, v);
            }
            return;
        }
        /* procedure call */
        {
            int handled;
            ep = save;
            read_name(name);
            pascal_call(name, &handled);
            if (!handled)
                seterr("unknown procedure");
        }
    }
}
static void parse_decls(void)
{
    for (;;) {
        skip_sep();
        if (pkw("CONST")) {
            parse_const_decl();
            continue;
        }
        if (pkw("VAR")) {
            parse_var_decl();
            continue;
        }
        if (ppeek("PROCEDURE") ||
            ppeek("FUNCTION")) {
            int isfunc;
            isfunc = ppeek("FUNCTION");
            if (isfunc)
                pkw("FUNCTION");
            else
                pkw("PROCEDURE");
            if (nproc >= MAXPROC) {
                seterr("too many procedures");
                return;
            }
            read_name(procname[nproc]);
            procparams[nproc][0] = 0;
            skip_sep();
            if (*ep == '(') {
                int j;
                ep++;
                j = 0;
                while (*ep && *ep != ')' &&
                       j < 63) {
                    procparams[nproc][j] = *ep;
                    j++;
                    ep++;
                }
                procparams[nproc][j] = 0;
                if (*ep == ')')
                    ep++;
            }
            skip_sep();
            if (*ep == ':') {
                char tn[NAMELEN];
                ep++;
                skip_sep();
                read_name(tn);
            }
            skip_sep();
            if (*ep == ';')
                ep++;
            /* local decls are not supported
               inside procedures except the
               frame variables themselves */
            skip_sep();
            if (pkw("VAR"))
                parse_var_decl();
            skip_sep();
            procbody[nproc] = ep;
            procisfunc[nproc] = isfunc;
            nproc++;
            if (pkw("BEGIN"))
                skip_block();
            skip_sep();
            if (*ep == ';')
                ep++;
            continue;
        }
        break;
    }
}
int run_pascal(void)
{
    tclas_call_hook = pascal_call;
    nproc = 0;
    depth = 0;
    flow = 0;
    ep = srcbuf;
    skip_sep();
    if (pkw("PROGRAM")) {
        char name[NAMELEN];
        read_name(name);
        skip_sep();
        if (*ep == ';')
            ep++;
    }
    parse_decls();
    skip_sep();
    if (pkw("BEGIN"))
        exec_block();
    else
        seterr("BEGIN expected");
    return eerr ? 1 : 0;
}
