/* tclas4.c - Tiny Pascal front end.
 * Subset: program, const, var (integer/
 * string/boolean, array[lo..hi] of integer),
 * procedure/function with value parameters
 * and recursion, begin/end, if/then/else,
 * while/do, repeat/until, for/to/downto/do,
 * case/of (integer labels, else), write/
 * writeln, readln/read (from argv), div/mod,
 * and/or/not.  B37: records (flattened to
 * name.field variables, WITH), sets
 * (bitmask, literals, ranges, IN, union /
 * difference / intersection), pointers to
 * integer cells (NEW/DISPOSE/NIL, p^),
 * VAR parameters with write-back, local
 * declarations, and REAL as milli fixed
 * point (write x:w:d).  TEXT files stay an
 * empty cell: the TPASCAL image has no seat
 * room for the shared file layer next to
 * records/sets/pointers (receiver: a later
 * OVLA migration of the Tiny languages).
 * Pointer-to-record fields and set subset
 * comparisons also stay empty cells
 * (documented). */
#include "tclas.h"
/* shared with tclasa.c / tclasb.c (B37
   split for CC's per-file caps) */
#define MAXPROC 12
#define MAXTYPE 8
#define MAXFIELD 8
#define TK_RECORD 0
#define TK_SET 1
#define TK_PTR 2
#define TK_REAL 3
#define TK_TEXT 4
#define TK_INT 5
#define TK_STR 6
#define HEAPN 64
extern char procname[MAXPROC][NAMELEN];
extern char procparams[MAXPROC][64];
extern char *procbody[MAXPROC];
extern char *proclocal[MAXPROC];
extern int procisfunc[MAXPROC];
extern int nproc;
extern char tname[MAXTYPE][NAMELEN];
extern int tkind[MAXTYPE];
extern char tfield[MAXTYPE][MAXFIELD][NAMELEN];
extern int tfieldtype[MAXTYPE][MAXFIELD];
extern int tnfield[MAXTYPE];
extern int ntype;
extern int heap[HEAPN];
extern int heapused[HEAPN];
int pas_find_type(char *name);
int pas_deref(char *name);
void pas_skip_sep(void);
int pas_pkw(char *w);
int pas_ppeek(char *w);
void pas_skip_stmt(void);
void pas_exec_block(void);
void pas_skip_block(void);
void pas_parse_type_decl(void);
void pas_parse_var_decl(void);
void pas_parse_const_decl(void);
int pas_parse_real_expr(void);
void pas_out_real(int milli, int w, int d);
int pas_parse_set_expr(void);
void pas_out_set(int mask);
void pas_exec_stmt(void);
extern int pas_flow;
extern int pas_depth;
int pas_exec_io(void);
void pas_parse_decls(void);
void pas_exec_stmt(void)
{
    char name[NAMELEN];
    static char buf[STRLEN];
    int v;
    pas_skip_sep();
    if (*ep == 0 || pas_ppeek("END") || pas_ppeek("ELSE") ||
        pas_ppeek("UNTIL"))
        return;
    if (pas_pkw("BEGIN")) {
        pas_exec_block();
        return;
    }
    if (pas_pkw("IF")) {
        int cond;
        cond = parse_expr();
        pas_pkw("THEN");
        if (cond) {
            pas_exec_stmt();
            pas_skip_sep();
            if (*ep == ';') {
                /* lookahead for ELSE */
                char *save;
                save = ep;
                ep++;
                pas_skip_sep();
                if (pas_ppeek("ELSE")) {
                    pas_pkw("ELSE");
                    /* skip else stmt */
                    {
                        char *s2;
                        s2 = ep;
                        /* execute into void by
                           skipping a block/stmt:
                           use pas_depth guard */
                        (void)s2;
                        /* simplest: parse and
                           discard via skip */
                        pas_skip_stmt();
                    }
                } else
                    ep = save;
            } else if (pas_ppeek("ELSE")) {
                pas_pkw("ELSE");
                pas_skip_stmt();
            }
        } else {
            /* skip then-stmt */
            if (pas_pkw("BEGIN"))
                pas_skip_block();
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
                    else if (pas_ppeek("END") &&
                             nest == 0)
                        break;
                    else if (pas_ppeek("ELSE") &&
                             nest == 0)
                        break;
                    ep++;
                }
            }
            pas_skip_sep();
            if (*ep == ';') {
                char *save;
                save = ep;
                ep++;
                pas_skip_sep();
                if (!pas_ppeek("ELSE"))
                    ep = save;
            }
            if (pas_pkw("ELSE"))
                pas_exec_stmt();
        }
        return;
    }
    if (pas_pkw("WHILE")) {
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
                else if (nest == 0 && pas_ppeek("DO"))
                    break;
                ep++;
            }
            pas_pkw("DO");
        }
        bodyp = ep;
        pas_depth++;
        for (;;) {
            ep = condp;
            if (!parse_expr() || eerr)
                break;
            pas_pkw("DO");
            pas_exec_stmt();
            if (eerr || pas_flow)
                break;
        }
        pas_depth--;
        /* skip body once to land after it */
        ep = bodyp;
        pas_skip_stmt();
        after = ep;
        ep = after;
        return;
    }
    if (pas_pkw("REPEAT")) {
        char *bodyp;
        bodyp = ep;
        pas_depth++;
        for (;;) {
            ep = bodyp;
            for (;;) {
                pas_skip_sep();
                if (pas_ppeek("UNTIL") || *ep == 0)
                    break;
                if (*ep == ';') {
                    ep++;
                    continue;
                }
                pas_exec_stmt();
                if (eerr || pas_flow)
                    break;
                pas_skip_sep();
                if (*ep == ';')
                    ep++;
            }
            pas_pkw("UNTIL");
            if (parse_expr() || eerr || pas_flow)
                break;
        }
        pas_depth--;
        return;
    }
    if (pas_pkw("FOR")) {
        int from;
        int to;
        int down;
        char *bodyp;
        char varname[NAMELEN];
        read_name(name);
        s_cpy(varname, name);
        pas_skip_sep();
        if (ep[0] == ':' && ep[1] == '=')
            ep += 2;
        from = parse_expr();
        down = 0;
        if (pas_pkw("DOWNTO"))
            down = 1;
        else
            pas_pkw("TO");
        to = parse_expr();
        pas_pkw("DO");
        bodyp = ep;
        set_ival(varname, -1, from);
        pas_depth++;
        for (;;) {
            v = get_ival(varname, -1);
            if (down ? v < to : v > to)
                break;
            ep = bodyp;
            pas_exec_stmt();
            if (eerr || pas_flow)
                break;
            set_ival(varname, -1,
                     get_ival(varname, -1) +
                     (down ? -1 : 1));
        }
        pas_depth--;
        ep = bodyp;
        pas_skip_stmt();
        return;
    }
    if (pas_pkw("CASE")) {
        int sel;
        int done;
        sel = parse_expr();
        pas_pkw("OF");
        done = 0;
        for (;;) {
            pas_skip_sep();
            if (pas_ppeek("END")) {
                pas_pkw("END");
                break;
            }
            if (pas_pkw("ELSE")) {
                if (!done)
                    pas_exec_stmt();
                else
                    pas_skip_stmt();
                pas_skip_sep();
                if (*ep == ';')
                    ep++;
                continue;
            }
            {
                int lab;
                int match;
                lab = parse_expr();
                match = lab == sel;
                pas_skip_sep();
                while (*ep == ',') {
                    ep++;
                    lab = parse_expr();
                    if (lab == sel)
                        match = 1;
                    pas_skip_sep();
                }
                if (*ep == ':')
                    ep++;
                if (match && !done) {
                    pas_exec_stmt();
                    done = 1;
                } else if (pas_pkw("BEGIN"))
                    pas_skip_block();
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
                        else if (pas_ppeek("END") &&
                                 nest == 0)
                            break;
                        ep++;
                    }
                }
                pas_skip_sep();
                if (*ep == ';')
                    ep++;
            }
        }
        return;
    }
    if (pas_exec_io())
        return;
    if (pas_pkw("EXIT")) {
        pas_flow = 1;
        return;
    }
    if (pas_pkw("WITH")) {
        char saved_prefix[NAMELEN];
        read_name(name);
        pas_pkw("DO");
        s_ncpy(saved_prefix,
               tclas_with_prefix, NAMELEN);
        s_ncpy(tclas_with_prefix, name,
               NAMELEN);
        pas_exec_stmt();
        s_ncpy(tclas_with_prefix,
               saved_prefix, NAMELEN);
        return;
    }
    if (pas_ppeek("NEW") || pas_ppeek("DISPOSE")) {
        int isnew;
        isnew = pas_ppeek("NEW");
        if (isnew)
            pas_pkw("NEW");
        else
            pas_pkw("DISPOSE");
        pas_skip_sep();
        if (*ep == '(')
            ep++;
        read_name(name);
        pas_skip_sep();
        if (*ep == ')')
            ep++;
        if (isnew) {
            int i;
            for (i = 0; i < HEAPN; i++)
                if (!heapused[i])
                    break;
            if (i >= HEAPN) {
                seterr("heap full");
                return;
            }
            heapused[i] = 1;
            heap[i] = 0;
            set_ival(name, -1, i + 1);
        } else {
            int ptr;
            ptr = get_ival(name, -1);
            if (ptr >= 1 && ptr <= HEAPN)
                heapused[ptr - 1] = 0;
            set_ival(name, -1, 0);
        }
        return;
    }
    /* assignment or procedure call */
    {
        char *save;
        int idx;
        int deref;
        save = ep;
        read_name(name);
        if (!name[0]) {
            seterr("statement expected");
            if (*ep)
                ep++;
            return;
        }
        idx = -1;
        deref = 0;
        pas_skip_sep();
        if (*ep == '.' && ep[1] != '.') {
            char fld[NAMELEN];
            int j;
            int k;
            ep++;
            read_name(fld);
            j = s_len(name);
            if (j < NAMELEN - 2) {
                name[j] = '.';
                j++;
                k = 0;
                while (fld[k] &&
                       j < NAMELEN - 1) {
                    name[j] = fld[k];
                    j++;
                    k++;
                }
                name[j] = 0;
            }
            pas_skip_sep();
        }
        if (*ep == '^') {
            ep++;
            deref = 1;
            pas_skip_sep();
        }
        if (*ep == '[') {
            ep++;
            idx = parse_expr();
            pas_skip_sep();
            if (*ep == ']')
                ep++;
            pas_skip_sep();
        }
        if (ep[0] == ':' && ep[1] == '=') {
            int ti;
            ep += 2;
            pas_skip_sep();
            ti = find_var(name);
            if (deref) {
                int ptr;
                v = parse_expr();
                ptr = get_ival(name, -1);
                if (ptr < 1 || ptr > HEAPN)
                    seterr("nil pointer "
                           "dereference");
                else
                    heap[ptr - 1] = v;
                return;
            }
            if (ti >= 0 && vtype[ti] == 4) {
                /* record copy: fields by
                   suffix */
                char src[NAMELEN];
                int i;
                read_name(src);
                for (i = 0; i < nvar; i++) {
                    int j;
                    int sl;
                    sl = s_len(src);
                    if (vname[i][sl] != '.')
                        continue;
                    for (j = 0; j < sl; j++)
                        if (vname[i][j] !=
                            src[j])
                            break;
                    if (j < sl)
                        continue;
                    {
                        char dst[NAMELEN];
                        int k;
                        k = 0;
                        while (name[k] &&
                               k < NAMELEN - 2) {
                            dst[k] = name[k];
                            k++;
                        }
                        {
                            int m;
                            m = sl;
                            while (vname[i][m] &&
                                   k < NAMELEN - 1) {
                                dst[k] =
                                    vname[i][m];
                                k++;
                                m++;
                            }
                            dst[k] = 0;
                        }
                        if (vtype[i] == 1)
                            set_sval(dst,
                                     vsval[i]);
                        else
                            set_ival(dst, -1,
                                     vival[i]);
                    }
                }
                return;
            }
            if (ti >= 0 && vtype[ti] == 2) {
                v = pas_parse_set_expr();
                set_ival(name, -1, v);
                return;
            }
            if (ti >= 0 && vtype[ti] == 3) {
                v = pas_parse_real_expr();
                set_ival(name, -1, v);
                return;
            }
            if (is_str_start()) {
                parse_str(buf, STRLEN);
                set_sval(name, buf);
            } else if (pas_ppeek("NIL")) {
                pas_pkw("NIL");
                set_ival(name, -1, 0);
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
void pas_parse_decls(void)
{
    for (;;) {
        pas_skip_sep();
        if (pas_pkw("CONST")) {
            pas_parse_const_decl();
            continue;
        }
        if (pas_pkw("TYPE")) {
            pas_parse_type_decl();
            continue;
        }
        if (pas_pkw("VAR")) {
            pas_parse_var_decl();
            continue;
        }
        if (pas_ppeek("PROCEDURE") ||
            pas_ppeek("FUNCTION")) {
            int isfunc;
            isfunc = pas_ppeek("FUNCTION");
            if (isfunc)
                pas_pkw("FUNCTION");
            else
                pas_pkw("PROCEDURE");
            if (nproc >= MAXPROC) {
                seterr("too many procedures");
                return;
            }
            read_name(procname[nproc]);
            procparams[nproc][0] = 0;
            pas_skip_sep();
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
            pas_skip_sep();
            if (*ep == ':') {
                char tn[NAMELEN];
                ep++;
                pas_skip_sep();
                read_name(tn);
            }
            pas_skip_sep();
            if (*ep == ';')
                ep++;
            /* local declarations: record the
               text, parse it in the call
               frame each call; scan to the
               body BEGIN (record..end in a
               local type does not count) */
            pas_skip_sep();
            proclocal[nproc] = ep;
            {
                int rdepth;
                rdepth = 0;
                for (;;) {
                    pas_skip_sep();
                    if (*ep == 0)
                        break;
                    if (rdepth == 0 &&
                        pas_ppeek("BEGIN"))
                        break;
                    if (pas_ppeek("RECORD")) {
                        pas_pkw("RECORD");
                        rdepth++;
                        continue;
                    }
                    if (rdepth > 0 &&
                        pas_ppeek("END")) {
                        pas_pkw("END");
                        rdepth--;
                        continue;
                    }
                    if (is_str_start()) {
                        char tmp[STRLEN];
                        parse_str(tmp, STRLEN);
                        continue;
                    }
                    ep++;
                }
            }
            procbody[nproc] = ep;
            procisfunc[nproc] = isfunc;
            nproc++;
            if (pas_pkw("BEGIN"))
                pas_skip_block();
            pas_skip_sep();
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
    tclas_deref_hook = pas_deref;
    tclas_with_prefix[0] = 0;
    ntype = 0;
    {
        int i;
        for (i = 0; i < HEAPN; i++)
            heapused[i] = 0;
    }
    nproc = 0;
    pas_depth = 0;
    pas_flow = 0;
    ep = srcbuf;
    pas_skip_sep();
    if (pas_pkw("PROGRAM")) {
        char name[NAMELEN];
        read_name(name);
        pas_skip_sep();
        if (*ep == ';')
            ep++;
    }
    pas_parse_decls();
    pas_skip_sep();
    if (pas_pkw("BEGIN"))
        pas_exec_block();
    else
        seterr("BEGIN expected");
    return eerr ? 1 : 0;
}
