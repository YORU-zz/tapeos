/* tclas3.c - Tiny FORTRAN front end.
 * Subset: PROGRAM, INTEGER/REAL/CHARACTER
 * declarations, DIMENSION arrays, assignment,
 * PRINT star / WRITE(*,*), READ list / READ star
 * (from argv), DO label, DO WHILE/END DO,
 * IF/THEN/ELSE/ENDIF, GOTO, CALL/RETURN
 * subroutines, STOP/END, ! and C comments.
 * Integers and short strings only; no
 * FORMAT, no COMMON, no computed GOTO. */
#include "tclas.h"
static int flow; /* 1 goto 2 stop 3 return */
static int goto_label;
static int depth;
#define MAXSUB 12
static char subname[MAXSUB][NAMELEN];
static int substart[MAXSUB];
static int subend[MAXSUB];
static char subparams[MAXSUB][64];
static int nsub;
static char *trim(char *p)
{
    while (*p == ' ' || *p == '\t')
        p++;
    return p;
}
static int line_label(char *p, char **rest)
{
    int v;
    p = trim(p);
    if (*p < '0' || *p > '9') {
        *rest = p;
        return -1;
    }
    v = 0;
    while (*p >= '0' && *p <= '9') {
        v = v * 10 + (*p - '0');
        p++;
    }
    *rest = trim(p);
    return v;
}
static int find_label(int label)
{
    int i;
    char *rest;
    for (i = 0; i < nlines; i++)
        if (line_label(ltext[i], &rest) == label)
            return i;
    return -1;
}
static int exec_range(int start, int end);
static void declare_list(int type)
{
    char name[NAMELEN];
    for (;;) {
        int dim;
        dim = 0;
        read_name(name);
        if (!name[0])
            break;
        skip_ws();
        if (*ep == '(') {
            ep++;
            dim = parse_expr();
            skip_ws();
            if (*ep == ')')
                ep++;
        }
        make_var(name, type, dim);
        skip_ws();
        if (*ep == ',') {
            ep++;
            continue;
        }
        break;
    }
}
static int find_enddo(int start, int end)
{
    int i;
    int nest;
    char *rest;
    nest = 0;
    for (i = start; i < end; i++) {
        rest = trim(ltext[i]);
        line_label(ltext[i], &rest);
        ep = rest;
        if (peek_kw("DO"))
            nest++;
        else if (peek_kw("END")) {
            char *save;
            save = ep;
            kw("END");
            if (kw("DO")) {
                if (nest == 0)
                    return i;
                nest--;
            }
            ep = save;
        }
    }
    return end;
}
static int find_endif(int start, int end,
                      int *else_pc)
{
    int i;
    int nest;
    char *rest;
    nest = 0;
    *else_pc = -1;
    for (i = start; i < end; i++) {
        line_label(ltext[i], &rest);
        ep = rest;
        if (peek_kw("IF"))
            nest++;
        else if (peek_kw("ENDIF") ||
                 peek_kw("END")) {
            char *save;
            int isendif;
            save = ep;
            isendif = kw("ENDIF");
            if (!isendif && kw("END") && kw("IF"))
                isendif = 1;
            ep = save;
            if (isendif) {
                if (nest == 0)
                    return i;
                nest--;
            }
        } else if (nest == 0 && peek_kw("ELSE"))
            *else_pc = i;
    }
    return end;
}
static void do_call(void)
{
    char name[NAMELEN];
    static int args[8];
    int nargs;
    int i;
    int si;
    int saved_frame;
    read_name(name);
    nargs = 0;
    skip_ws();
    if (*ep == '(') {
        ep++;
        skip_ws();
        if (*ep != ')')
            for (;;) {
                if (nargs < 8)
                    args[nargs++] = parse_expr();
                else
                    parse_expr();
                skip_ws();
                if (*ep == ',') {
                    ep++;
                    continue;
                }
                break;
            }
        skip_ws();
        if (*ep == ')')
            ep++;
    }
    si = -1;
    for (i = 0; i < nsub; i++)
        if (s_eq(subname[i], name))
            si = i;
    if (si < 0) {
        seterr("unknown subroutine");
        return;
    }
    saved_frame = curframe;
    curframe = saved_frame + 1;
    /* bind parameters in the new frame */
    {
        char pname[NAMELEN];
        char *save;
        save = ep;
        ep = subparams[si];
        i = 0;
        for (;;) {
            read_name(pname);
            if (!pname[0])
                break;
            make_var(pname, 0, 0);
            set_ival(pname, -1,
                     i < nargs ? args[i] : 0);
            i++;
            skip_ws();
            if (*ep == ',') {
                ep++;
                continue;
            }
            break;
        }
        ep = save;
    }
    depth++;
    if (depth > 24)
        seterr("CALL too deep");
    else {
        int saved_flow;
        saved_flow = flow;
        flow = 0;
        exec_range(substart[si], subend[si]);
        if (flow == 3)
            flow = saved_flow;
    }
    depth--;
    curframe = saved_frame;
}
static void exec_stmt(char *p, int *pc, int end)
{
    char name[NAMELEN];
    char buf[STRLEN];
    int v;
    ep = p;
    skip_ws();
    if (*ep == 0 || *ep == '!')
        return;
    if (kw("PROGRAM") || kw("SUBROUTINE") ||
        kw("FUNCTION"))
        return;
    if (kw("INTEGER") || kw("REAL")) {
        if (kw("DIMENSION"))
            declare_list(0);
        else
            declare_list(0);
        return;
    }
    if (kw("CHARACTER")) {
        skip_ws();
        if (*ep == '*') {
            ep++;
            while (*ep >= '0' && *ep <= '9')
                ep++;
        }
        declare_list(1);
        return;
    }
    if (kw("DIMENSION")) {
        declare_list(0);
        return;
    }
    if (kw("PRINT")) {
        skip_ws();
        if (*ep == '*')
            ep++;
        skip_ws();
        if (*ep == ',')
            ep++;
        print_expr_list(1);
        out_s("\r\n");
        return;
    }
    if (kw("WRITE")) {
        skip_ws();
        if (*ep == '(') {
            while (*ep && *ep != ')')
                ep++;
            if (*ep == ')')
                ep++;
        }
        print_expr_list(1);
        out_s("\r\n");
        return;
    }
    if (kw("READ")) {
        int ok;
        skip_ws();
        if (*ep == '(') {
            while (*ep && *ep != ')')
                ep++;
            if (*ep == ')')
                ep++;
        } else if (*ep == '*') {
            ep++;
            skip_ws();
            if (*ep == ',')
                ep++;
        }
        for (;;) {
            read_name(name);
            if (!name[0])
                break;
            v = next_arg_int(&ok);
            if (!ok)
                seterr("READ needs an argument");
            else
                set_ival(name, -1, v);
            skip_ws();
            if (*ep == ',') {
                ep++;
                continue;
            }
            break;
        }
        return;
    }
    if (kw("DO")) {
        skip_ws();
        if (kw("WHILE")) {
            char *condp;
            int end_pc;
            skip_ws();
            condp = ep;
            end_pc = find_enddo(*pc + 1, end);
            depth++;
            while (!eerr && !flow) {
                ep = condp;
                skip_ws();
                if (*ep == '(')
                    ep++;
                if (!parse_expr())
                    break;
                exec_range(*pc + 1, end_pc);
            }
            depth--;
            *pc = end_pc;
            return;
        }
        {
            int label;
            int from;
            int to;
            int step;
            int end_pc;
            char varname[NAMELEN];
            label = -1;
            if (*ep >= '0' && *ep <= '9') {
                label = 0;
                while (*ep >= '0' && *ep <= '9') {
                    label = label * 10 +
                            (*ep - '0');
                    ep++;
                }
            }
            read_name(name);
            s_cpy(varname, name);
            skip_ws();
            if (*ep == '=')
                ep++;
            from = parse_expr();
            skip_ws();
            if (*ep == ',')
                ep++;
            to = parse_expr();
            step = 1;
            skip_ws();
            if (*ep == ',') {
                ep++;
                step = parse_expr();
            }
            if (label >= 0) {
                end_pc = find_label(label);
                if (end_pc < 0) {
                    seterr("DO label not found");
                    return;
                }
            } else
                end_pc = find_enddo(*pc + 1, end);
            set_ival(varname, -1, from);
            depth++;
            while (!eerr && !flow) {
                v = get_ival(varname, -1);
                if (step > 0 ? v > to : v < to)
                    break;
                exec_range(*pc + 1, end_pc);
                set_ival(varname, -1,
                         get_ival(varname, -1) + step);
            }
            depth--;
            *pc = end_pc;
            return;
        }
    }
    if (kw("IF")) {
        int cond;
        int else_pc;
        int end_pc;
        skip_ws();
        if (*ep == '(')
            ep++;
        cond = parse_expr();
        skip_ws();
        if (*ep == ')')
            ep++;
        skip_ws();
        if (kw("THEN")) {
            end_pc = find_endif(*pc + 1, end,
                                &else_pc);
            if (cond)
                exec_range(*pc + 1,
                           else_pc >= 0 ? else_pc
                                        : end_pc);
            else if (else_pc >= 0)
                exec_range(else_pc + 1, end_pc);
            *pc = end_pc;
            return;
        }
        if (cond && *ep)
            exec_stmt(ep, pc, end);
        return;
    }
    if (kw("GOTO") || kw("GO")) {
        kw("TO");
        skip_ws();
        goto_label = 0;
        while (*ep >= '0' && *ep <= '9') {
            goto_label = goto_label * 10 +
                         (*ep - '0');
            ep++;
        }
        flow = 1;
        return;
    }
    if (kw("CALL")) {
        do_call();
        return;
    }
    if (kw("RETURN")) {
        flow = 3;
        return;
    }
    if (kw("STOP")) {
        flow = 2;
        stopped = 1;
        return;
    }
    if (kw("END"))
        return;
    if (kw("CONTINUE"))
        return;
    /* assignment */
    {
        char *save;
        int idx;
        save = ep;
        read_name(name);
        idx = -1;
        skip_ws();
        if (*ep == '(') {
            ep++;
            idx = parse_expr();
            skip_ws();
            if (*ep == ')')
                ep++;
            skip_ws();
        }
        if (*ep == '=') {
            ep++;
            skip_ws();
            if (is_str_start()) {
                parse_str(buf, STRLEN);
                set_sval(name, buf);
            } else {
                v = parse_expr();
                set_ival(name, idx, v);
            }
            return;
        }
        ep = save;
    }
    seterr("unknown FORTRAN statement");
}
static int exec_range(int start, int end)
{
    int pc;
    pc = start;
    while (pc < end && !eerr && !flow) {
        char *rest;
        curline = pc + 1;
        line_label(ltext[pc], &rest);
        rest = trim(rest);
        if (rest[0] == 0 || rest[0] == '!' ||
            rest[0] == 'C' && rest[1] == ' ' &&
                pc == start) {
            pc++;
            continue;
        }
        /* strip ! comment outside strings */
        {
            int i;
            int q;
            q = 0;
            for (i = 0; rest[i]; i++) {
                if (q) {
                    if (rest[i] == q)
                        q = 0;
                } else if (rest[i] == '\'' ||
                           rest[i] == '"')
                    q = rest[i];
                else if (rest[i] == '!') {
                    rest[i] = 0;
                    break;
                }
            }
        }
        exec_stmt(rest, &pc, end);
        pc++;
    }
    return pc;
}
static void scan_subs(void)
{
    int i;
    char *rest;
    nsub = 0;
    for (i = 0; i < nlines; i++) {
        line_label(ltext[i], &rest);
        ep = trim(rest);
        if (kw("SUBROUTINE") || kw("FUNCTION")) {
            if (nsub >= MAXSUB)
                break;
            read_name(subname[nsub]);
            substart[nsub] = i + 1;
            subparams[nsub][0] = 0;
            skip_ws();
            if (*ep == '(') {
                int j;
                ep++;
                j = 0;
                while (*ep && *ep != ')' &&
                       j < 63) {
                    subparams[nsub][j] = *ep;
                    j++;
                    ep++;
                }
                subparams[nsub][j] = 0;
            }
            subend[nsub] = nlines;
            nsub++;
        }
    }
    /* end of each sub is the next sub or END
       at the same level: approximate with
       the next SUBROUTINE/FUNCTION line */
    for (i = 0; i < nsub; i++) {
        int j;
        for (j = substart[i]; j < nlines; j++) {
            line_label(ltext[j], &rest);
            ep = trim(rest);
            if (peek_kw("SUBROUTINE") ||
                peek_kw("FUNCTION")) {
                subend[i] = j;
                break;
            }
        }
    }
}
int run_fort(void)
{
    int main_end;
    int i;
    char *rest;
    flow = 0;
    depth = 0;
    scan_subs();
    main_end = nlines;
    for (i = 0; i < nlines; i++) {
        line_label(ltext[i], &rest);
        ep = trim(rest);
        if (peek_kw("SUBROUTINE") ||
            peek_kw("FUNCTION")) {
            main_end = i;
            break;
        }
    }
    for (;;) {
        exec_range(0, main_end);
        if (flow == 1 && !eerr) {
            int target;
            target = find_label(goto_label);
            if (target < 0) {
                seterr("GOTO label not found");
                break;
            }
            flow = 0;
            exec_range(target, main_end);
            if (flow == 1)
                continue;
        }
        break;
    }
    return eerr ? 1 : 0;
}

