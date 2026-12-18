/* tpjs.c - Tiny PocketJS: a small JavaScript
 * interpreter for TapeOS, written in C for CC.
 * Reproduction-side flavour (language shelf),
 * not a novel mechanism.
 *
 * Subset: int / string / array / bool /
 * undefined / null, let/const/var, function
 * and recursion, if/else, while, for, for-of,
 * break/continue, ternary, ++/--, compound
 * assignment, ===/!==/==/!=, &&/||/!,
 * console.log, args / process.argv,
 * Math.floor/abs/max/min, parseInt, String/
 * Number/Boolean, typeof, array push/pop/
 * join/indexOf/includes/slice, string length/
 * charAt/substring/indexOf/includes/
 * toUpperCase/toLowerCase/split/trim.
 * Integers only: / truncates toward zero.
 * No objects, classes, float, exceptions,
 * arrow functions or template literals.
 *
 * Usage (82 argument convention):
 *   TPJS FILE.JS [ARGS...]
 *   TPJS -c 'console.log("hi")'
 *   TPJS -V
 */
#include "tpjs.h"
char srcbuf[SRCSZ];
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
char fparams[MAXFUNC][64];
char *fbody[MAXFUNC];
int nfunc;
Val aitems[MAXARR][MAXITEM];
int alen[MAXARR];
int aused[MAXARR];
char *ep;
int eerr;
char *emsg;
int flow; /* 0 normal 1 break 2 continue
             3 return 4 exit */
Val retval;
int exitcode;
int progargc;
char **progargv;
Val vstack[32];
int vsp;
Val argstack[128];
int argsp;
static char numbuf[24];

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
        __cc_conout(s[i] & 255);
}
void out_i(int v)
{
    char b[16];
    int i;
    int neg;
    neg = 0;
    i = 0;
    if (v == 0) {
        __cc_conout('0');
        return;
    }
    if (v < 0) {
        neg = 1;
        v = -v;
    }
    while (v > 0) {
        b[i] = '0' + v % 10;
        i++;
        v = v / 10;
    }
    if (neg)
        __cc_conout('-');
    while (i > 0) {
        i--;
        __cc_conout(b[i]);
    }
}
int is_name_start(int c)
{
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') || c == '_' ||
        c == '$';
}
int is_name_char(int c)
{
    return is_name_start(c) ||
        (c >= '0' && c <= '9');
}
void seterr(char *m)
{
    if (!eerr) {
        eerr = 1;
        emsg = m;
    }
}
Val *mk(int t, int n, char *s)
{
    Val *v;
    if (vsp >= 32)
        vsp = 0;
    v = &vstack[vsp];
    vsp++;
    v->t = t;
    v->n = n;
    v->s = s;
    return v;
}
Val *mkint(int n)
{
    return mk(T_INT, n, "");
}
Val *mkundef(void)
{
    return mk(T_UNDEF, 0, "");
}
char *pool_str(char *s, int len)
{
    char *d;
    int i;
    if (strp + len + 1 >= STRPOOL)
        strp = 0;
    d = &strpool[strp];
    for (i = 0; i < len; i++)
        d[i] = s[i];
    d[len] = 0;
    strp = strp + len + 1;
    return d;
}
int new_arr(void)
{
    int i;
    for (i = 0; i < MAXARR; i++) {
        if (!aused[i]) {
            aused[i] = 1;
            alen[i] = 0;
            return i;
        }
    }
    seterr("too many arrays");
    return 0;
}
int truthy(Val *v)
{
    if (v->t == T_UNDEF || v->t == T_NULL)
        return 0;
    if (v->t == T_INT || v->t == T_BOOL)
        return v->n != 0;
    if (v->t == T_STR)
        return v->s[0] != 0;
    return 1;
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
        if (v->s[i] == '-') {
            neg = 1;
            i++;
        }
        while (v->s[i] >= '0' && v->s[i] <= '9') {
            n = n * 10 + v->s[i] - '0';
            i++;
        }
        return neg ? -n : n;
    }
    return 0;
}
static void int_str(int v, char *buf)
{
    char b[16];
    int i;
    int j;
    int neg;
    neg = 0;
    i = 0;
    j = 0;
    if (v == 0) {
        buf[0] = '0';
        buf[1] = 0;
        return;
    }
    if (v < 0) {
        neg = 1;
        v = -v;
    }
    while (v > 0) {
        b[i] = '0' + v % 10;
        i++;
        v = v / 10;
    }
    if (neg) {
        buf[j] = '-';
        j++;
    }
    while (i > 0) {
        i--;
        buf[j] = b[i];
        j++;
    }
    buf[j] = 0;
}
void val_str(Val *v, char *buf, int cap)
{
    int i;
    int j;
    char sub[64];
    if (v->t == T_INT) {
        int_str(v->n, numbuf);
        s_ncpy(buf, numbuf, cap);
    } else if (v->t == T_STR) {
        s_ncpy(buf, v->s, cap);
    } else if (v->t == T_BOOL) {
        s_ncpy(buf, v->n ? "true" : "false", cap);
    } else if (v->t == T_NULL) {
        s_ncpy(buf, "null", cap);
    } else if (v->t == T_UNDEF) {
        s_ncpy(buf, "undefined", cap);
    } else if (v->t == T_ARR) {
        j = 0;
        for (i = 0; i < alen[v->n]; i++) {
            if (i > 0 && j < cap - 2) {
                buf[j] = ',';
                j++;
            }
            val_str(&aitems[v->n][i], sub, 64);
            s_ncpy(&buf[j], sub, cap - j);
            j = s_len(buf);
        }
        buf[j] = 0;
    } else {
        buf[0] = 0;
    }
}
void print_val(Val *v)
{
    int i;
    if (v->t == T_ARR) {
        out_s("[ ");
        for (i = 0; i < alen[v->n]; i++) {
            if (i > 0)
                out_s(", ");
            print_val(&aitems[v->n][i]);
        }
        out_s(" ]");
    } else if (v->t == T_STR) {
        out_s(v->s);
    } else {
        char b[64];
        val_str(v, b, 64);
        out_s(b);
    }
}
int find_var(char *name, int frame)
{
    int i;
    for (i = nvar - 1; i >= 0; i--) {
        if (vframe[i] == frame &&
            s_eq(vname[i], name))
            return i;
    }
    return -1;
}
Val *get_var(char *name)
{
    int i;
    i = find_var(name, curframe);
    if (i < 0 && curframe != 0)
        i = find_var(name, 0);
    if (i < 0) {
        seterr("undefined name");
        return mkundef();
    }
    return mk(vval[i].t, vval[i].n, vval[i].s);
}
void set_var(char *name, Val *v)
{
    int i;
    i = find_var(name, curframe);
    if (i < 0 && curframe != 0)
        i = find_var(name, 0);
    if (i < 0) {
        if (nvar >= MAXVAR) {
            seterr("too many variables");
            return;
        }
        i = nvar;
        nvar++;
        s_ncpy(vname[i], name, NAMELEN);
        vframe[i] = curframe;
    }
    vval[i] = *v;
}
int find_func(char *name)
{
    int i;
    for (i = nfunc - 1; i >= 0; i--) {
        if (s_eq(fname[i], name))
            return i;
    }
    return -1;
}
int strcmp_(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return (a[i] & 255) - (b[i] & 255);
}
