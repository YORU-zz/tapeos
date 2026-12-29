/* tpython.c - Tiny Python: a small Python
 * interpreter for TapeOS, written in C for CC.
 * Reproduction-side flavour (language shelf),
 * not a novel mechanism.
 *
 * Subset: int / str / list / bool / None,
 * indentation blocks, if/elif/else, while,
 * for-in, def/return (recursion), break/
 * continue, global, import sys (sys.argv,
 * sys.exit), print/len/str/int/range/abs/
 * min/max/sum/sorted/chr/ord/type, string
 * and list methods (append/pop/upper/lower/
 * strip/split/join), indexing and slicing,
 * augmented assignment.  B37: open() file
 * objects (read/readline/readlines/write/
 * writelines/close/seek/tell, with-block,
 * for-line iteration).  Integers only: /
 * is floor division, like //.  No classes,
 * dicts, tuples, float, exceptions or
 * comprehensions.
 *
 * Usage (82 argument convention; argument
 * form runs to completion, no interactive
 * input; stdout is the script's own output):
 *   TPYTHON FILE.PY [ARGS...]
 *   TPYTHON -c 'print("hi")'
 *   TPYTHON -V
 */
#include "tpython.h"
char srcbuf[SRCSZ];
Val vstack[16];
int vsp;
Val argstack[96];
int argsp;
char *ltext[MAXLINE];
int lindent[MAXLINE];
int nlines;
char strpool[STRPOOL];
int strp;

char vname[MAXVAR][NAMELEN];
Val vval[MAXVAR];
int vframe[MAXVAR];
int nvar;
int curframe;
int nextframe;
int depth;

char fname[MAXFUNC][NAMELEN];
char fparams[MAXFUNC][48];
int fstart[MAXFUNC];
int fend[MAXFUNC];
int findent[MAXFUNC];
int nfunc;

Val litems[MAXLIST][MAXITEM];
int llen[MAXLIST];
int lused[MAXLIST];

char gname[16][NAMELEN];
int gframe[16];
int ngname;

char *ep;
int eerr;
char *emsg;
int curline;
int flow;        /* 0 normal 1 break
                           2 continue 3 return
                           4 exit */
Val retval;
int exitcode;
int progargc;
char **progargv;

int s_len(char *s)
{
    int n;
    n = 0;
    while (s[n])
        n++;
    return n;
}
int s_eq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return a[i] == b[i];
}
void s_cpy(char *d, char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
void s_ncpy(char *d, char *s, int n)
{
    int i;
    i = 0;
    while (i < n - 1 && s[i]) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++)
        __cc_conout(s[i]);
}
void out_i(int v)
{
    char b[16];
    int i;
    int neg;
    neg = 0;
    if (v < 0) { neg = 1; v = -v; }
    i = 15;
    b[i] = 0;
    if (v == 0) { i--; b[i] = '0'; }
    while (v > 0) {
        i--; b[i] = '0' + v % 10;
        v = v / 10;
    }
    if (neg) { i--; b[i] = '-'; }
    out_s(&b[i]);
}
int is_name_start(int c)
{
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') || c == '_';
}
int is_name_char(int c)
{
    return is_name_start(c) ||
           (c >= '0' && c <= '9');
}
Val *mk(int t, int n, char *s)
{
    Val *v;
    v = &vstack[vsp];
    vsp = (vsp + 1) & 15;
    v->t = t;
    v->n = n;
    v->s = s;
    return v;
}
Val *vcopy(Val *src)
{
    return mk(src->t, src->n, src->s);
}
Val *mkint(int n) { return mk(T_INT, n, NULL); }
Val *mknone(void) { return mk(T_NONE, 0, NULL); }
void seterr(char *m)
{
    if (!eerr) {
        eerr = 1;
        emsg = m;
    }
}
char *pool_str(char *s, int len)
{
    char *d;
    int i;
    if (strp + len + 1 > STRPOOL) {
        seterr("string pool full");
        return "";
    }
    d = strpool + strp;
    for (i = 0; i < len; i++)
        d[i] = s[i];
    d[len] = 0;
    strp += len + 1;
    return d;
}
int new_list(void)
{
    int i;
    for (i = 0; i < MAXLIST; i++)
        if (!lused[i]) {
            lused[i] = 1;
            llen[i] = 0;
            return i;
        }
    seterr("too many lists");
    return 0;
}
int truthy(Val *v)
{
    if (v->t == T_NONE)
        return 0;
    if (v->t == T_STR)
        return v->s[0] != 0;
    if (v->t == T_LIST)
        return llen[v->n] > 0;
    if (v->t == T_FILE)
        return !pyf_closed(v->n);
    return v->n != 0;
}
int to_int(Val *v)
{
    int i;
    int n;
    int neg;
    if (v->t == T_INT || v->t == T_BOOL)
        return v->n;
    if (v->t == T_STR) {
        i = 0;
        n = 0;
        neg = 0;
        while (v->s[i] == ' ')
            i++;
        if (v->s[i] == '-') { neg = 1; i++; }
        if (!(v->s[i] >= '0' && v->s[i] <= '9')) {
            seterr("bad int()");
            return 0;
        }
        while (v->s[i] >= '0' && v->s[i] <= '9')
            n = n * 10 + (v->s[i++] - '0');
        return neg ? -n : n;
    }
    seterr("not a number");
    return 0;
}
void val_str(Val *v, char *buf, int cap,
                    int repr)
{
    int i;
    int j;
    int neg;
    int x;
    static char b[16];
    char sub[64];
    if (v->t == T_NONE)
        s_ncpy(buf, "None", cap);
    else if (v->t == T_BOOL)
        s_ncpy(buf, v->n ? "True" : "False", cap);
    else if (v->t == T_STR) {
        if (repr) {
            buf[0] = '\'';
            s_ncpy(&buf[1], v->s, cap - 2);
            i = s_len(buf);
            if (i < cap - 1) {
                buf[i] = '\'';
                buf[i + 1] = 0;
            }
        } else
            s_ncpy(buf, v->s, cap);
    } else if (v->t == T_LIST) {
        s_ncpy(buf, "[", cap);
        for (i = 0; i < llen[v->n]; i++) {
            if (i > 0)
                s_ncpy(&buf[s_len(buf)], ", ",
                       cap - s_len(buf));
            val_str(&litems[v->n][i], sub,
                    64, 1);
            s_ncpy(&buf[s_len(buf)], sub,
                   cap - s_len(buf));
        }
        s_ncpy(&buf[s_len(buf)], "]",
               cap - s_len(buf));
    } else if (v->t == T_MOD)
        s_ncpy(buf, "<module sys>", cap);
    else if (v->t == T_FILE)
        s_ncpy(buf, "<file>", cap);
    else {
        /* int */
        {
            x = v->n;
            neg = 0;
            if (x < 0) { neg = 1; x = -x; }
            j = 15;
            b[j] = 0;
            if (x == 0) { j--; b[j] = '0'; }
            while (x > 0) {
                j--; b[j] = '0' + x % 10;
                x = x / 10;
            }
            if (neg) { j--; b[j] = '-'; }
            s_ncpy(buf, &b[j], cap);
        }
    }
}
void print_val(Val *v)
{
    static char buf[120];
    val_str(v, buf, 120, 0);
    out_s(buf);
}

/* ---- variables ---- */
int find_var(char *name, int frame)
{
    int i;
    for (i = 0; i < nvar; i++)
        if (vframe[i] == frame &&
            s_eq(vname[i], name))
            return i;
    return -1;
}
int is_global_decl(char *name)
{
    int i;
    for (i = 0; i < ngname; i++)
        if (gframe[i] == curframe &&
            s_eq(gname[i], name))
            return 1;
    return 0;
}
Val *get_var(char *name)
{
    int i;
    i = -1;
    if (curframe > 0)
        i = find_var(name, curframe);
    if (i < 0)
        i = find_var(name, 0);
    if (i < 0) {
        seterr("undefined name");
        return mknone();
    }
    return vcopy(&vval[i]);
}
void set_var(char *name, Val *v)
{
    int i;
    int frame;
    frame = curframe;
    if (curframe > 0 && is_global_decl(name))
        frame = 0;
    i = find_var(name, frame);
    if (i < 0) {
        int j;
        i = -1;
        for (j = 0; j < nvar; j++)
            if (vframe[j] == -1) {
                i = j;
                break;
            }
        if (i < 0) {
            if (nvar >= MAXVAR) {
                seterr("too many variables");
                return;
            }
            i = nvar++;
        }
        s_ncpy(vname[i], name, NAMELEN);
        vframe[i] = frame;
    }
    vval[i] = *v;
}
int find_func(char *name)
{
    int i;
    for (i = 0; i < nfunc; i++)
        if (s_eq(fname[i], name))
            return i;
    return -1;
}

/* ---- expression parser ---- */
void skip_ws(void)
{
    while (*ep == ' ' || *ep == '\t')
        ep++;
}
int match(char *kw)
{
    int i;
    skip_ws();
    i = 0;
    while (kw[i] && ep[i] == kw[i])
        i++;
    if (kw[i] == 0 && !is_name_char(ep[i])) {
        ep += i;
        return 1;
    }
    return 0;
}
int peek_kw(char *kw)
{
    char *save;
    int r;
    save = ep;
    r = match(kw);
    ep = save;
    return r;
}
void read_name(char *name)
{
    int i;
    skip_ws();
    i = 0;
    while (is_name_char(*ep) && i < NAMELEN - 1)
        name[i++] = *ep++;
    while (is_name_char(*ep))
        ep++;
    name[i] = 0;
}

Val *call_user(int fi, Val *args, int nargs)
{
    int i;
    int savedframe;
    int savedflow;
    char *savedep;
    static char params[48];
    char *p;
    static char name[NAMELEN];
    Val result;
    if (depth >= 12) {
        seterr("recursion too deep");
        return mknone();
    }
    savedframe = curframe;
    savedflow = flow;
    savedep = ep;
    curframe = ++nextframe;
    depth++;
    flow = 0;
    retval = *mknone();
    s_cpy(params, fparams[fi]);
    p = params;
    i = 0;
    while (*p) {
        while (*p == ' ' || *p == ',')
            p++;
        if (!*p)
            break;
        {
            int j;
            j = 0;
            while (is_name_char(*p) &&
                   j < NAMELEN - 1)
                name[j++] = *p++;
            name[j] = 0;
        }
        if (i < nargs)
            set_var(name, &args[i]);
        else {
            seterr("missing argument");
            { Val tmp; tmp = *mknone(); set_var(name, &tmp); }
        }
        i++;
    }
    if (i < nargs)
        seterr("too many arguments");
    exec_range(fstart[fi], fend[fi], findent[fi]);
    result = retval;
    if (flow == 4) {
        /* sys.exit propagates */
        depth--;
        curframe = savedframe;
        ep = savedep;
        return vcopy(&result);
    }
    flow = savedflow;
    depth--;
    /* drop locals of this frame */
    for (i = 0; i < nvar; i++)
        if (vframe[i] == curframe)
            vframe[i] = -1;
    for (i = 0; i < ngname; i++)
        if (gframe[i] == curframe)
            gframe[i] = -1;
    curframe = savedframe;
    ep = savedep;
    return vcopy(&result);
}

int parse_args(Val *args, int maxa)
{
    int n;
    n = 0;
    skip_ws();
    if (*ep == ')') {
        ep++;
        return 0;
    }
    for (;;) {
        if (n < maxa)
            args[n] = *parse_expr();
        else
            parse_expr();
        n++;
        skip_ws();
        if (*ep == ',') {
            ep++;
            skip_ws();
            if (*ep == ')') {
                ep++;
                break;
            }
            continue;
        }
        if (*ep == ')')
            ep++;
        else
            seterr("expected )");
        break;
    }
    return n;
}

