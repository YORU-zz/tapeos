/* tclasa.c - Tiny Pascal types, declarations
 * and procedure calls, split from tclas4.c
 * for CC's per-file caps (B37). */
#include "tclas.h"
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
char procname[MAXPROC][NAMELEN];
char procparams[MAXPROC][64];
char *procbody[MAXPROC];
char *proclocal[MAXPROC];
int procisfunc[MAXPROC];
int nproc;
char tname[MAXTYPE][NAMELEN];
int tkind[MAXTYPE];
char tfield[MAXTYPE][MAXFIELD][NAMELEN];
int tfieldtype[MAXTYPE][MAXFIELD];
int tnfield[MAXTYPE];
int ntype;
int heap[HEAPN];
int heapused[HEAPN];
void pas_exec_stmt(void);
void pas_parse_decls(void);
void pas_exec_block(void);
extern int pas_flow;
int pas_parse_type_spec(int ti);
void pas_parse_type_decl(void);
void pas_make_typed_var(char *name, int kind,
                        int ti, int lo, int hi);
void pas_parse_var_decl(void);
void pas_parse_const_decl(void);
int pas_find_type(char *name)
{
    int i;
    for (i = 0; i < ntype; i++)
        if (s_eq(tname[i], name))
            return i;
    return -1;
}
int pas_deref(char *name)
{
    int ptr;
    ptr = get_ival(name, -1);
    if (ptr < 1 || ptr > HEAPN) {
        seterr("nil pointer dereference");
        return 0;
    }
    return heap[ptr - 1];
}
int pas_depth;
int pas_flow; /* 1 break-ish exit proc */
void pas_skip_sep(void)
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
int pas_pkw(char *w)
{
    pas_skip_sep();
    return kw(w);
}
int pas_ppeek(char *w)
{
    pas_skip_sep();
    return peek_kw(w);
}
void pas_exec_stmt(void);
void pas_skip_block(void);
void pas_skip_stmt(void)
{
    int nest;
    pas_skip_sep();
    if (pas_pkw("BEGIN")) {
        pas_skip_block();
        return;
    }
    nest = 0;
    while (*ep) {
        pas_skip_sep();
        if (pas_ppeek("BEGIN")) {
            pas_pkw("BEGIN");
            nest++;
            continue;
        }
        if (pas_ppeek("END")) {
            if (nest == 0)
                break;
            pas_pkw("END");
            nest--;
            continue;
        }
        if (nest == 0 && (*ep == ';' ||
            pas_ppeek("ELSE") || pas_ppeek("UNTIL")))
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

void pas_exec_block(void)
{
    /* BEGIN already consumed */
    for (;;) {
        pas_skip_sep();
        if (*ep == 0 || pas_ppeek("END"))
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
    pas_pkw("END");
}
void pas_skip_block(void)
{
    int nest;
    nest = 0;
    for (;;) {
        pas_skip_sep();
        if (*ep == 0)
            return;
        if (pas_ppeek("BEGIN")) {
            pas_pkw("BEGIN");
            nest++;
        } else if (pas_ppeek("END")) {
            pas_pkw("END");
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
/* parse a type after ':' or '='; returns
   a TK_ kind, and for records fills the
   field arrays of type slot ti (or -1).
   Field types are TK_INT/TK_STR/TK_REAL. */
int pas_find_proc(char *name)
{
    int i;
    for (i = 0; i < nproc; i++)
        if (s_eq(procname[i], name))
            return i;
    return -1;
}
/* parameter groups: [VAR] a, b: type; ...
   Returns through arrays the parameter
   names and VAR flags in order. */
int pas_parse_params(char *text,
                        char names[][NAMELEN],
                        int *isvar, int maxn)
{
    char *save;
    int n;
    save = ep;
    ep = text;
    n = 0;
    for (;;) {
        int v;
        char tn[NAMELEN];
        pas_skip_sep();
        if (*ep == 0)
            break;
        v = 0;
        if (pas_ppeek("VAR")) {
            pas_pkw("VAR");
            v = 1;
        }
        for (;;) {
            pas_skip_sep();
            if (n < maxn) {
                read_name(names[n]);
                if (!names[n][0])
                    break;
                isvar[n] = v;
                n++;
            } else {
                read_name(tn);
                if (!tn[0])
                    break;
            }
            pas_skip_sep();
            if (*ep == ',') {
                ep++;
                continue;
            }
            break;
        }
        pas_skip_sep();
        if (*ep == ':') {
            ep++;
            pas_skip_sep();
            /* type may be ARRAY[..] OF x or a
               plain name */
            if (pas_ppeek("ARRAY")) {
                while (*ep && *ep != ';' &&
                       *ep != ')')
                    ep++;
            } else
                read_name(tn);
        }
        pas_skip_sep();
        if (*ep == ';') {
            ep++;
            continue;
        }
        break;
    }
    ep = save;
    return n;
}
int pas_call_proc(int pi, int *args,
                     int nargs,
                     char argnames[][NAMELEN])
{
    int saved_frame;
    int saved_flow;
    int saved_nvar;
    char *save;
    int rv;
    static char pnames[8][NAMELEN];
    static int pisvar[8];
    static int pvals[8];
    int np;
    int i;
    np = pas_parse_params(procparams[pi], pnames,
                      pisvar, 8);
    saved_nvar = nvar;
    saved_frame = curframe;
    curframe = saved_frame + 1;
    for (i = 0; i < np; i++) {
        make_var(pnames[i], 0, 0);
        set_ival(pnames[i], -1,
                 i < nargs ? args[i] : 0);
    }
    if (procisfunc[pi]) {
        make_var(procname[pi], 0, 0);
        set_ival(procname[pi], -1, 0);
    }
    save = ep;
    /* local declarations, parsed in the new
       frame each call */
    if (proclocal[pi]) {
        ep = proclocal[pi];
        pas_parse_decls();
    }
    ep = procbody[pi];
    saved_flow = pas_flow;
    pas_flow = 0;
    pas_depth++;
    if (pas_depth > 8)
        seterr("call too deep");
    else if (pas_pkw("BEGIN"))
        pas_exec_block();
    else
        pas_exec_stmt();
    pas_depth--;
    rv = procisfunc[pi] ?
         get_ival(procname[pi], -1) : 0;
    for (i = 0; i < np; i++)
        pvals[i] = get_ival(pnames[i], -1);
    pas_flow = saved_flow;
    ep = save;
    curframe = saved_frame;
    nvar = saved_nvar;
    /* VAR write-back */
    if (argnames) {
        for (i = 0; i < np && i < nargs; i++)
            if (pisvar[i] && argnames[i][0])
                set_ival(argnames[i], -1,
                         pvals[i]);
    }
    return rv;
}
int pascal_call(char *name, int *handled)
{
    int args[8];
    static char argnames[8][NAMELEN];
    int nargs;
    int pi;
    if (s_eq(name, "EOF")) {
        *handled = 1;
        pas_skip_sep();
        if (*ep == '(') {
            char fn[NAMELEN];
            ep++;
            read_name(fn);
            pas_skip_sep();
            if (*ep == ')')
                ep++;
        }
        seterr("text files not supported");
        return 0;
    }
    if (s_eq(name, "NIL")) {
        *handled = 1;
        return 0;
    }
    pi = pas_find_proc(name);
    if (pi < 0) {
        *handled = 0;
        return 0;
    }
    *handled = 1;
    nargs = 0;
    pas_skip_sep();
    if (*ep == '(') {
        ep++;
        pas_skip_sep();
        if (*ep != ')')
            for (;;) {
                char *save;
                char an[NAMELEN];
                save = ep;
                read_name(an);
                pas_skip_sep();
                if (*ep == '.' &&
                    ep[1] != '.') {
                    char fld[NAMELEN];
                    int j;
                    int k;
                    ep++;
                    read_name(fld);
                    j = s_len(an);
                    if (j < NAMELEN - 2) {
                        an[j] = '.';
                        j++;
                        k = 0;
                        while (fld[k] &&
                               j < NAMELEN - 1) {
                            an[j] = fld[k];
                            j++;
                            k++;
                        }
                        an[j] = 0;
                    }
                    pas_skip_sep();
                }
                if (!(an[0] &&
                      (*ep == ',' || *ep == ')')))
                    an[0] = 0;
                ep = save;
                if (nargs < 8) {
                    s_ncpy(argnames[nargs], an,
                           NAMELEN);
                    args[nargs++] =
                        parse_expr();
                } else
                    parse_expr();
                pas_skip_sep();
                if (*ep == ',') {
                    ep++;
                    continue;
                }
                break;
            }
        pas_skip_sep();
        if (*ep == ')')
            ep++;
    }
    return pas_call_proc(pi, args, nargs, argnames);
}

