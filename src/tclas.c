/* tclas.c - shared core: values, variables,
 * integer/string expression parser, script
 * loading through the legacy FS services
 * (same shape as TPYTHON/TPJS). */
#include "tclas.h"
char srcbuf[SRCSZ];
char *ltext[MAXLINE];
int nlines;
int mode;
char *ep;
int eerr;
char *emsg;
int curline;
int exitcode;
int progargc;
char **progargv;
int argpos;
int stopped;
char vname[MAXVAR][NAMELEN];
int vtype[MAXVAR];
int vival[MAXVAR];
char vsval[MAXVAR][STRLEN];
int vdim[MAXVAR];
int vaval[MAXVAR][MAXARR];
int vframe[MAXVAR];
int nvar;
int curframe;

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
    while (s[i] && i < n - 1) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
int upc(int c)
{
    c = c & 255;
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
void out_c(int c)
{
    __cc_conout(c & 255);
}
void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++)
        __cc_conout(s[i] & 255);
}
void out_i(int v)
{
    static char b[16];
    int i;
    int neg;
    i = 0;
    neg = 0;
    if (v < 0) {
        neg = 1;
        v = -v;
    }
    if (v == 0)
        b[i++] = '0';
    while (v > 0) {
        b[i] = '0' + (v % 10);
        i++;
        v = v / 10;
    }
    if (neg)
        out_c('-');
    while (i > 0) {
        i--;
        out_c(b[i]);
    }
}
void seterr(char *m)
{
    if (!eerr) {
        eerr = 1;
        emsg = m;
    }
}
char tclas_with_prefix[NAMELEN];
int (*tclas_deref_hook)(char *name);
int find_var(char *name)
{
    int i;
    if (curframe > 0)
        for (i = 0; i < nvar; i++)
            if (vframe[i] == curframe &&
                s_eq(vname[i], name))
                return i;
    for (i = 0; i < nvar; i++)
        if (vframe[i] == 0 && s_eq(vname[i], name))
            return i;
    /* Pascal WITH: bare field name resolves
       to prefix.field when it exists */
    if (tclas_with_prefix[0]) {
        char full[NAMELEN];
        int j;
        int k;
        j = 0;
        while (tclas_with_prefix[j] &&
               j < NAMELEN - 2) {
            full[j] = tclas_with_prefix[j];
            j++;
        }
        full[j] = '.';
        j++;
        k = 0;
        while (name[k] && j < NAMELEN - 1) {
            full[j] = name[k];
            j++;
            k++;
        }
        full[j] = 0;
        if (curframe > 0)
            for (i = 0; i < nvar; i++)
                if (vframe[i] == curframe &&
                    s_eq(vname[i], full))
                    return i;
        for (i = 0; i < nvar; i++)
            if (vframe[i] == 0 &&
                s_eq(vname[i], full))
                return i;
    }
    return -1;
}
int make_var(char *name, int type, int dim)
{
    int i;
    i = find_var(name);
    if (i >= 0 && vframe[i] == curframe) {
        vtype[i] = type;
        if (dim > 0)
            vdim[i] = dim;
        return i;
    }
    if (nvar >= MAXVAR) {
        seterr("too many variables");
        return 0;
    }
    i = nvar;
    nvar++;
    s_ncpy(vname[i], name, NAMELEN);
    vtype[i] = type;
    vival[i] = 0;
    vsval[i][0] = 0;
    vdim[i] = dim;
    vframe[i] = curframe;
    {
        int j;
        for (j = 0; j < MAXARR; j++)
            vaval[i][j] = 0;
    }
    return i;
}
static int var_index(char *name, int create)
{
    int i;
    i = find_var(name);
    if (i < 0 && create)
        i = make_var(name, 0, 0);
    if (i < 0)
        seterr("undefined variable");
    return i;
}
int get_ival(char *name, int idx)
{
    int i;
    i = var_index(name, 0);
    if (i < 0)
        return 0;
    if (idx >= 0) {
        if (idx >= MAXARR) {
            seterr("array index out of range");
            return 0;
        }
        return vaval[i][idx];
    }
    return vival[i];
}
void set_ival(char *name, int idx, int v)
{
    int i;
    i = var_index(name, 1);
    if (i < 0)
        return;
    if (idx >= 0) {
        if (idx >= MAXARR) {
            seterr("array index out of range");
            return;
        }
        vaval[i][idx] = v;
    } else
        vival[i] = v;
}
char *get_sval(char *name)
{
    int i;
    i = var_index(name, 0);
    if (i < 0)
        return "";
    return vsval[i];
}
void set_sval(char *name, char *s)
{
    int i;
    i = var_index(name, 1);
    if (i < 0)
        return;
    vtype[i] = 1;
    s_ncpy(vsval[i], s, STRLEN);
}
void skip_ws(void)
{
    while (*ep == ' ' || *ep == '\t')
        ep++;
}
int name_start(int c)
{
    c = upc(c);
    return (c >= 'A' && c <= 'Z') || c == '_';
}
int name_char(int c)
{
    c = upc(c);
    return name_start(c) || (c >= '0' && c <= '9');
}
int peek_kw(char *w)
{
    int i;
    skip_ws();
    i = 0;
    while (w[i]) {
        if (upc(ep[i]) != w[i])
            return 0;
        i++;
    }
    return !name_char(ep[i]);
}
int kw(char *w)
{
    if (!peek_kw(w))
        return 0;
    ep += s_len(w);
    return 1;
}
void read_name(char *name)
{
    int i;
    skip_ws();
    i = 0;
    if (name_start(*ep)) {
        while (name_char(*ep) && i < NAMELEN - 1) {
            name[i] = upc(*ep);
            i++;
            ep++;
        }
        while (name_char(*ep))
            ep++;
    }
    name[i] = 0;
}
int is_str_start(void)
{
    skip_ws();
    return *ep == '"' || *ep == '\'';
}
void parse_str(char *buf, int cap)
{
    int q;
    int i;
    skip_ws();
    q = *ep;
    i = 0;
    if (q != '"' && q != '\'') {
        buf[0] = 0;
        seterr("string expected");
        return;
    }
    ep++;
    while (*ep && *ep != q) {
        if (i < cap - 1) {
            buf[i] = *ep;
            i++;
        }
        ep++;
    }
    if (*ep == q)
        ep++;
    buf[i] = 0;
}
/* expression grammar (integers; strings are
 * handled by the statement layer):
 * cmp := add (relop add)?
 * add := mul ((+|-) mul)*
 * mul := unary ((*|/|MOD|DIV) unary)*
 * unary := (-|NOT) unary | atom
 * atom := number | name[(expr)] | (cmp)
 *       | ABS/MOD/MIN/MAX/LEN(args)       */
static int parse_atom(void);
static int parse_unary(void);
