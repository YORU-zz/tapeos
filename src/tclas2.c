/* tclas2.c - Tiny COBOL front end.
 * Subset: divisions, WORKING-STORAGE with
 * PIC 9/X, OCCURS, VALUE, group items;
 * MOVE, COMPUTE, ADD/SUBTRACT/MULTIPLY/
 * DIVIDE (TO/FROM/BY/INTO and GIVING),
 * DISPLAY, ACCEPT (from argv), IF/ELSE/
 * END-IF, PERFORM paragraph / n TIMES /
 * UNTIL / VARYING, GO TO, STOP RUN.
 * B37: EVALUATE/WHEN/WHEN OTHER, COPY
 * copybook inclusion (DATA and PROCEDURE),
 * and sequential file IO (SELECT ASSIGN,
 * FD, OPEN INPUT/OUTPUT/EXTEND, READ
 * [INTO] [AT END], WRITE/REWRITE [FROM],
 * CLOSE, FILE STATUS) over the shared
 * tclas7 text-file layer (one file, line
 * records).  Integers and short strings
 * only; no decimal PIC scaling (the core
 * expression layer is integer; documented
 * empty cell). */
#include "tclas.h"
int cob_flow; /* 1 goto 2 stop */
static int goto_pc;
static int depth;
/* shared with tclas8.c (B37 split for CC's
   per-file relocation cap) */
#define MAXFILE 4
#define MAXGROUP 8
#define MAXFIELD 8
extern char fname_[MAXFILE][NAMELEN];
extern char fpath[MAXFILE][48];
extern char frec[MAXFILE][NAMELEN];
extern char fstatus[MAXFILE][NAMELEN];
extern int nfile;
extern int fopen_idx;
extern char gname_[MAXGROUP][NAMELEN];
extern char gfield[MAXGROUP][MAXFIELD][NAMELEN];
extern int gnfield[MAXGROUP];
extern int ngroup;
extern int proc_start;
int find_file(char *name);
void set_status(int fi, char *code);
int find_group(char *name);
int copy_load(char *name);
void copy_restore(void);
void read_copy_name(char *buf, int cap);
void parse_data(void);
int cob_eval_cond(void);
int cob_find_block_end(int start, int end,
                       char *endkw, int *else_pc);
int cob_exec_range(int start, int end);
int cob_exec_ext(int *pc, int end);
char *cob_trim(char *p);
char *cob_trim(char *p)
{
    int len;
    while (*p == ' ' || *p == '\t')
        p++;
    len = s_len(p);
    while (len > 0 && (p[len - 1] == ' ' ||
                       p[len - 1] == '\t'))
        len--;
    p[len] = 0;
    return p;
}
static int is_para(char *p, char *name)
{
    int len;
    p = cob_trim(p);
    len = s_len(p);
    if (len < 2 || p[len - 1] != '.')
        return 0;
    ep = p;
    read_name(name);
    skip_ws();
    return name[0] && *ep == '.' && ep[1] == 0;
}
static int find_para(char *name)
{
    char nm[NAMELEN];
    int i;
    for (i = proc_start; i < nlines; i++)
        if (is_para(ltext[i], nm) &&
            s_eq(nm, name))
            return i;
    return -1;
}
int cob_eval_cond(void)
{
    char name[NAMELEN];
    char buf[STRLEN];
    char *save;
    save = ep;
    skip_ws();
    if (is_str_start()) {
        parse_str(buf, STRLEN);
        skip_ws();
        if (*ep == '=') {
            ep++;
            read_name(name);
            return s_eq(buf, get_sval(name));
        }
        ep = save;
        return parse_expr();
    }
    read_name(name);
    skip_ws();
    if (name[0] && *ep == '=' && ep[1] != '=') {
        int i;
        i = find_var(name);
        if (i >= 0 && vtype[i] == 1) {
            ep++;
            skip_ws();
            if (is_str_start()) {
                parse_str(buf, STRLEN);
                return s_eq(vsval[i], buf);
            }
        }
    }
    ep = save;
    return parse_expr();
}
static void assign_target(char *name, int isstr,
                          char *sval, int ival)
{
    int idx;
    idx = -1;
    skip_ws();
    if (*ep == '(') {
        ep++;
        idx = parse_expr();
        skip_ws();
        if (*ep == ')')
            ep++;
    }
    if (isstr)
        set_sval(name, sval);
    else
        set_ival(name, idx, ival);
}
int cob_exec_range(int start, int end);
int cob_find_block_end(int start, int end,
                          char *endkw, int *else_pc)
{
    int i;
    int nest;
    nest = 0;
    *else_pc = -1;
    for (i = start; i < end; i++) {
        char *p;
        p = cob_trim(ltext[i]);
        ep = p;
        if (peek_kw("IF") || peek_kw("PERFORM") ||
            peek_kw("EVALUATE"))
            nest++;
        else if (peek_kw(endkw)) {
            if (nest == 0)
                return i;
            nest--;
        } else if (nest == 0 && peek_kw("ELSE"))
            *else_pc = i;
    }
    return end;
}

void cob_exec_stmt(char *p, int *pc, int end);
int cob_exec_range(int start, int end);
void cob_exec_stmt(char *p, int *pc, int end)
{
    char name[NAMELEN];
    char name2[NAMELEN];
    char buf[STRLEN];
    int v;
    int a;
    int b;
    ep = p;
    skip_ws();
    if (*ep == 0 || *ep == '*')
        return;
    if (kw("DISPLAY")) {
        print_expr_list(1);
        out_s("\r\n");
        return;
    }
    if (kw("ACCEPT")) {
        int ok;
        read_name(name);
        v = next_arg_int(&ok);
        if (!ok)
            seterr("ACCEPT needs an argument");
        else
            set_ival(name, -1, v);
        return;
    }
    if (kw("MOVE")) {
        int isstr;
        {
            char *save;
            char gsrc[NAMELEN];
            save = ep;
            read_name(gsrc);
            skip_ws();
            if (gsrc[0] && peek_kw("TO") &&
                find_group(gsrc) >= 0) {
                int gi;
                int gj;
                int k;
                gi = find_group(gsrc);
                kw("TO");
                read_name(name);
                gj = find_group(name);
                if (gj < 0) {
                    seterr("MOVE group target");
                    return;
                }
                for (k = 0; k < gnfield[gi] &&
                            k < gnfield[gj]; k++) {
                    int si;
                    si = find_var(
                        gfield[gi][k]);
                    if (si >= 0 &&
                        vtype[si] == 1)
                        set_sval(gfield[gj][k],
                                 vsval[si]);
                    else
                        set_ival(gfield[gj][k],
                                 -1,
                                 get_ival(
                                   gfield[gi][k],
                                   -1));
                }
                return;
            }
            ep = save;
        }
        skip_ws();
        isstr = is_str_start();
        if (isstr)
            parse_str(buf, STRLEN);
        else {
            char *save;
            save = ep;
            read_name(name2);
            skip_ws();
            if (name2[0] && peek_kw("TO")) {
                int i;
                i = find_var(name2);
                if (i >= 0 && vtype[i] == 1) {
                    isstr = 1;
                    s_ncpy(buf, vsval[i], STRLEN);
                } else
                    v = get_ival(name2, -1);
            } else {
                ep = save;
                v = parse_expr();
            }
        }
        if (!kw("TO")) {
            seterr("MOVE needs TO");
            return;
        }
        for (;;) {
            read_name(name);
            if (!name[0])
                break;
            assign_target(name, isstr, buf, v);
            skip_ws();
            if (*ep == ',')
                ep++;
            else if (peek_kw("TO"))
                break;
            else if (*ep == 0)
                break;
        }
        return;
    }
    if (kw("COMPUTE")) {
        read_name(name);
        skip_ws();
        if (*ep == '=')
            ep++;
        v = parse_expr();
        set_ival(name, -1, v);
        return;
    }
    if (peek_kw("ADD") || peek_kw("SUBTRACT") ||
        peek_kw("MULTIPLY") || peek_kw("DIVIDE")) {
        int op;
        char target[NAMELEN];
        char *save;
        op = peek_kw("ADD") ? '+' :
             peek_kw("SUBTRACT") ? '-' :
             peek_kw("MULTIPLY") ? '*' : '/';
        read_name(name2); /* verb */
        a = parse_expr();
        skip_ws();
        if (!(kw("TO") || kw("FROM") || kw("BY") ||
              kw("INTO"))) {
            seterr("arithmetic form");
            return;
        }
        save = ep;
        read_name(target);
        skip_ws();
        if (target[0] && (peek_kw("GIVING") ||
                          *ep == 0 || *ep == '.'))
            b = get_ival(target, -1);
        else {
            ep = save;
            b = parse_expr();
            target[0] = 0;
        }
        v = op == '+' ? a + b :
            op == '-' ? b - a :
            op == '*' ? a * b :
            (a == 0 ? 0 : b / a);
        skip_ws();
        if (kw("GIVING")) {
            read_name(name);
            set_ival(name, -1, v);
        } else if (target[0])
            set_ival(target, -1, v);
        else
            seterr("arithmetic needs target");
        return;
    }
    if (kw("IF")) {
        int cond;
        int else_pc;
        int end_pc;
        cond = cob_eval_cond();
        skip_ws();
        if (*ep) {
            /* single-line IF: rest is a stmt,
               optional ELSE part is not split */
            if (cond)
                cob_exec_stmt(ep, pc, end);
            return;
        }
        end_pc = cob_find_block_end(*pc + 1, end,
                                "END-IF", &else_pc);
        if (cond)
            cob_exec_range(*pc + 1,
                       else_pc >= 0 ? else_pc
                                    : end_pc);
        else if (else_pc >= 0)
            cob_exec_range(else_pc + 1, end_pc);
        *pc = end_pc;
        return;
    }
    if (kw("PERFORM")) {
        int else_pc;
        int end_pc;
        skip_ws();
        if (kw("UNTIL")) {
            end_pc = cob_find_block_end(*pc + 1, end,
                                    "END-PERFORM",
                                    &else_pc);
            depth++;
            while (!eerr && !cob_flow) {
                char *save;
                save = ep;
                if (cob_eval_cond())
                    break;
                ep = save;
                cob_exec_range(*pc + 1, end_pc);
            }
            depth--;
            *pc = end_pc;
            return;
        }
        if (kw("VARYING")) {
            int from;
            int by;
            char *condp;
            char varname[NAMELEN];
            read_name(name);
            s_cpy(varname, name);
            kw("FROM");
            from = parse_expr();
            by = 1;
            if (kw("BY"))
                by = parse_expr();
            kw("UNTIL");
            condp = ep;
            end_pc = cob_find_block_end(*pc + 1, end,
                                    "END-PERFORM",
                                    &else_pc);
            set_ival(varname, -1, from);
            depth++;
            while (!eerr && !cob_flow) {
                ep = condp;
                if (cob_eval_cond())
                    break;
                cob_exec_range(*pc + 1, end_pc);
                set_ival(varname, -1,
                         get_ival(varname, -1) + by);
            }
            depth--;
            *pc = end_pc;
            return;
        }
        {
            char *save;
            save = ep;
            read_name(name);
            skip_ws();
            if (kw("TIMES")) {
                int n;
                int i;
                n = get_ival(name, -1);
                end_pc = cob_find_block_end(
                    *pc + 1, end, "END-PERFORM",
                    &else_pc);
                depth++;
                for (i = 0; i < n && !eerr &&
                            !cob_flow; i++)
                    cob_exec_range(*pc + 1, end_pc);
                depth--;
                *pc = end_pc;
                return;
            }
            ep = save;
            if (*ep >= '0' && *ep <= '9') {
                int n;
                int i;
                n = parse_expr();
                kw("TIMES");
                end_pc = cob_find_block_end(
                    *pc + 1, end, "END-PERFORM",
                    &else_pc);
                depth++;
                for (i = 0; i < n && !eerr &&
                            !cob_flow; i++)
                    cob_exec_range(*pc + 1, end_pc);
                depth--;
                *pc = end_pc;
                return;
            }
            read_name(name);
            {
                int target;
                int tend;
                target = find_para(name);
                if (target < 0) {
                    seterr("unknown paragraph");
                    return;
                }
                tend = nlines;
                {
                    int i;
                    char nm[NAMELEN];
                    for (i = target + 1;
                         i < nlines; i++)
                        if (is_para(ltext[i], nm)) {
                            tend = i;
                            break;
                        }
                }
                depth++;
                if (depth > 24)
                    seterr("PERFORM too deep");
                else
                    cob_exec_range(target + 1, tend);
                depth--;
            }
        }
        return;
    }

    if (cob_exec_ext(pc, end))
        return;
    if (kw("GO")) {
        kw("TO");
        read_name(name);
        goto_pc = find_para(name);
        if (goto_pc < 0)
            seterr("unknown paragraph");
        else
            cob_flow = 1;
        return;
    }
    if (kw("STOP")) {
        cob_flow = 2;
        stopped = 1;
        return;
    }
    if (kw("EXIT")) {
        cob_flow = 2;
        stopped = 1;
        return;
    }
    if (kw("CONTINUE"))
        return;
    if (kw("ELSE") || kw("END-IF") ||
        kw("END-PERFORM") ||
        kw("END-EVALUATE") || kw("WHEN"))
        return;
    seterr("unknown COBOL statement");
}
int cob_exec_range(int start, int end)
{
    int pc;
    char nm[NAMELEN];
    pc = start;
    while (pc < end && !eerr && !cob_flow) {
        char *p;
        curline = pc + 1;
        p = cob_trim(ltext[pc]);
        if (p[0] == 0 || p[0] == '*') {
            pc++;
            continue;
        }
        if (is_para(p, nm)) {
            pc++;
            continue;
        }
        /* strip a trailing sentence period */
        {
            int len;
            len = s_len(p);
            if (len > 0 && p[len - 1] == '.' &&
                !(len > 1 && p[len - 2] >= '0' &&
                  p[len - 2] <= '9'))
                p[len - 1] = 0;
        }
        cob_exec_stmt(p, &pc, end);
        pc++;
    }
    return pc;
}
int run_cobol(void)
{
    cob_flow = 0;
    depth = 0;
    nfile = 0;
    ngroup = 0;
    fopen_idx = -1;
    parse_data();
    for (;;) {
        cob_exec_range(proc_start, nlines);
        if (cob_flow == 1 && !eerr) {
            int target;
            target = goto_pc;
            cob_flow = 0;
            cob_exec_range(target + 1, nlines);
            if (cob_flow == 1)
                continue;
        }
        break;
    }
    if (tf_isopen())
        tf_close();
    return eerr ? 1 : 0;
}
