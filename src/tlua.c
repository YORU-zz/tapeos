/* tlua.c - Tiny Lua: a small Lua interpreter
 * for TapeOS, written in C for CC.
 * Reproduction-side flavour (language shelf),
 * not a novel mechanism.
 *
 * Lua flavour kept: nil/boolean/number/string/
 * table/function values, local and global
 * variables, function definition and recursion
 * (first-class functions, multiple return
 * values, varargs), if/elseif/else, while,
 * repeat-until, numeric and generic for
 * (pairs/ipairs iterator protocol), do/end,
 * break, return, tables as array+record with
 * # border and constructors, .. concatenation,
 * and/or/not with Lua truthiness (only nil and
 * false are false), ==/~= and ordering, -- and
 * --[[ ]] comments, long strings, method sugar
 * obj:m() and function obj:m(), print/type/
 * tostring/tonumber/pairs/ipairs/next/select/
 * error/assert/pcall/rawget/rawset/rawequal/
 * loadstring, and string/math/table/os/io
 * library tables (integer subset).
 * Integers only (16-bit): / truncates toward
 * zero, // and % are floored, ^ is integer
 * power.  No float, metatables, coroutines,
 * closures/upvalues (a single self-capture
 * makes local recursion work), goto, or
 * package/require: see docs/lang-tinylua.md
 * for the symmetry matrix and empty cells.
 *
 * Direct-eval interpreter: function and loop
 * bodies are re-parsed from their source span
 * on each execution, so there is no AST pool.
 *
 * Usage (82 argument convention; argument
 * form runs to completion, stdout is the
 * program's own output only):
 *   TLUA FILE.LUA [ARGS...]
 *   TLUA -c 'print("hi")'
 *   TLUA -V
 *   TLUA          (interactive, os.exit ends)
 */
#include "tlua.h"
#ifdef TL_HOST
int __cc_conout(int c) { putchar(c); return c; }
int __cc_getlin(char *buf, int max)
{
    int n;
    if (!fgets(buf, max, stdin)) return -1;
    n = (int)strlen(buf);
    while (n > 0 && (buf[n-1] == '\n' || buf[n-1] == '\r'))
        buf[--n] = 0;
    return n;
}
int __cc_peek(int a) { (void)a; return 0; }
int __cc_poke(int a, int v) { (void)a; return v; }
int __cc_peek16(int a) { (void)a; return 0; }
int __cc_fs_begin(void) { return -1; }
int __cc_fs_find(void) { return 0; }
int __cc_blk_read(int d, int r, char *b)
{ (void)d; (void)r; (void)b; return -1; }
#endif
char srcbuf[SRCSZ];
char strpool[STRPOOL];
int strp;
char vname[MAXVAR][NAMELEN];
Val vval[MAXVAR];
int vframe[MAXVAR];
int vlocal[MAXVAR];
int nvar;
int curframe;
int nextframe;
int depth;
char fparams[MAXFUNC][48];
char *fbody[MAXFUNC];
int fvararg[MAXFUNC];
char fcapname[MAXFUNC][NAMELEN];
Val fcapval[MAXFUNC];
int nfunc;
Val tkeys[MAXTAB][MAXITEM];
Val tvals[MAXTAB][MAXITEM];
int tlen[MAXTAB];
int tused[MAXTAB];
char *ep;
int eerr;
char *emsg;
int flow;
int exitcode;
Val mvals[MAXARGS];
int mn;
Val vastack[32];
int vabase;
int van;
int expr_call;
Lv lv;
int progargc;
char **progargv;
Val vstack[64];
int vsp;
int rndseed;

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
void int_str(int v, char *buf)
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
void out_i(int v)
{
    char b[16];
    int_str(v, b);
    out_s(b);
}
int is_name_start(int c)
{
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') || c == '_';
}
int is_name_char(int c)
{
    return is_name_start(c) ||
        (c >= '0' && c <= '9');
}
static char errbuf[64];
void tl_set_error(char *m)
{
    /* copy: the message may be a string
     * literal in an overlay TU */
    s_ncpy(errbuf, m, 64);
    emsg = errbuf;
    eerr = 1;
}
void seterr(char *m)
{
    if (!eerr)
        tl_set_error(m);
}
Val *mk(int t, int n, char *s)
{
    Val *v;
    if (vsp >= 64)
        vsp = 0;
    v = &vstack[vsp];
    vsp++;
    v->t = t;
    v->n = n;
    v->s = s;
    return v;
}
Val *mknil(void)
{
    return mk(T_NIL, 0, "");
}
Val *mkint(int n)
{
    return mk(T_INT, n, "");
}
Val *mkbool(int n)
{
    return mk(T_BOOL, n ? 1 : 0, "");
}
char *pool_str(char *s, int len)
{
    char *d;
    int i;
    if (strp + len + 1 >= STRPOOL) {
        seterr("string pool full");
        return "";
    }
    d = &strpool[strp];
    for (i = 0; i < len; i++)
        d[i] = s[i];
    d[len] = 0;
    strp = strp + len + 1;
    return d;
}
char *pool_cstr(char *s)
{
    return pool_str(s, s_len(s));
}
int truthy(Val *v)
{
    if (v->t == T_NIL)
        return 0;
    if (v->t == T_BOOL)
        return v->n != 0;
    return 1;
}
int parse_num_str(char *s, int *ok)
{
    int i;
    int n;
    int neg;
    int any;
    i = 0;
    n = 0;
    neg = 0;
    any = 0;
    while (s[i] == ' ' || s[i] == '\t')
        i++;
    if (s[i] == '-' || s[i] == '+') {
        neg = s[i] == '-';
        i++;
    }
    if (s[i] == '0' && (s[i+1] == 'x' || s[i+1] == 'X')) {
        i += 2;
        while (1) {
            int c;
            c = s[i] & 255;
            if (c >= '0' && c <= '9')
                n = n * 16 + c - '0';
            else if (c >= 'a' && c <= 'f')
                n = n * 16 + c - 'a' + 10;
            else if (c >= 'A' && c <= 'F')
                n = n * 16 + c - 'A' + 10;
            else
                break;
            any = 1;
            i++;
        }
    } else {
        while (s[i] >= '0' && s[i] <= '9') {
            n = n * 10 + s[i] - '0';
            any = 1;
            i++;
        }
        if (any && s[i] == '.' &&
            s[i+1] >= '0' && s[i+1] <= '9') {
            i++;
            while (s[i] >= '0' && s[i] <= '9')
                i++;
        }
        if (any && (s[i] == 'e' || s[i] == 'E')) {
            int e;
            int eneg;
            i++;
            eneg = 0;
            e = 0;
            if (s[i] == '-' || s[i] == '+') {
                eneg = s[i] == '-';
                i++;
            }
            if (!(s[i] >= '0' && s[i] <= '9'))
                any = 0;
            while (s[i] >= '0' && s[i] <= '9') {
                e = e * 10 + s[i] - '0';
                i++;
            }
            while (e > 0) {
                n = eneg ? n / 10 : n * 10;
                e--;
            }
        }
    }
    while (s[i] == ' ' || s[i] == '\t')
        i++;
    *ok = any && s[i] == 0;
    return neg ? -n : n;
}
int to_int(Val *v, int *ok)
{
    *ok = 1;
    if (v->t == T_INT)
        return v->n;
    if (v->t == T_STR)
        return parse_num_str(v->s, ok);
    *ok = 0;
    return 0;
}
char *type_name(int t)
{
    if (t == T_NIL) return "nil";
    if (t == T_INT) return "number";
    if (t == T_STR) return "string";
    if (t == T_BOOL) return "boolean";
    if (t == T_TABLE) return "table";
    return "function";
}
void val_str(Val *v, char *buf, int cap)
{
    char b[24];
    int i;
    int j;
    if (v->t == T_INT) {
        int_str(v->n, b);
        s_ncpy(buf, b, cap);
    } else if (v->t == T_STR) {
        s_ncpy(buf, v->s, cap);
    } else if (v->t == T_BOOL) {
        s_ncpy(buf, v->n ? "true" : "false", cap);
    } else if (v->t == T_NIL) {
        s_ncpy(buf, "nil", cap);
    } else {
        /* table: N / function: N */
        s_ncpy(buf, type_name(v->t), cap);
        j = s_len(buf);
        if (j < cap - 2) {
            buf[j] = ':';
            buf[j+1] = ' ';
            buf[j+2] = 0;
            j += 2;
        }
        if (v->t == T_BUILTIN) {
            s_ncpy(&buf[j], "builtin ", cap - j);
            j = s_len(buf);
        }
        int_str(v->n, b);
        for (i = 0; b[i] && j < cap - 1; i++) {
            buf[j] = b[i];
            j++;
        }
        buf[j] = 0;
    }
}
int val_eq(Val *a, Val *b)
{
    if (a->t != b->t)
        return 0;
    if (a->t == T_NIL)
        return 1;
    if (a->t == T_STR)
        return s_eq(a->s, b->s);
    return a->n == b->n;
}
int new_table(void)
{
    int i;
    for (i = 0; i < MAXTAB; i++) {
        if (!tused[i]) {
            tused[i] = 1;
            tlen[i] = 0;
            return i;
        }
    }
    seterr("too many tables");
    return 0;
}
int table_find(int ti, Val *key)
{
    int i;
    for (i = 0; i < tlen[ti]; i++) {
        if (val_eq(&tkeys[ti][i], key))
            return i;
    }
    return -1;
}
Val *table_get(Val *tab, Val *key)
{
    Val r;
    int i;
    r.t = T_NIL;
    r.n = 0;
    r.s = "";
    if (tab->t == T_STR && key->t == T_STR) {
        /* string method lookup, filled by
         * register_builtins into a table whose
         * index is kept in a global var */
        Val lib;
        lib = *get_var("string");
        if (lib.t == T_TABLE) {
            i = table_find(lib.n, key);
            if (i >= 0)
                return mk(tvals[lib.n][i].t,
                          tvals[lib.n][i].n,
                          tvals[lib.n][i].s);
        }
        return mk(r.t, r.n, r.s);
    }
    if (tab->t != T_TABLE) {
        seterr("attempt to index a non-table value");
        return mk(r.t, r.n, r.s);
    }
    if (key->t == T_NIL)
        return mk(r.t, r.n, r.s);
    i = table_find(tab->n, key);
    if (i >= 0)
        return mk(tvals[tab->n][i].t,
                  tvals[tab->n][i].n,
                  tvals[tab->n][i].s);
    return mk(r.t, r.n, r.s);
}
void table_set(Val *tab, Val *key, Val *v)
{
    int ti;
    int i;
    if (tab->t != T_TABLE) {
        seterr("attempt to index a non-table value");
        return;
    }
    if (key->t == T_NIL) {
        seterr("table index is nil");
        return;
    }
    ti = tab->n;
    i = table_find(ti, key);
    if (i >= 0) {
        if (v->t == T_NIL) {
            /* delete: shift down */
            while (i < tlen[ti] - 1) {
                tkeys[ti][i] = tkeys[ti][i+1];
                tvals[ti][i] = tvals[ti][i+1];
                i++;
            }
            tlen[ti]--;
        } else {
            tvals[ti][i] = *v;
        }
        return;
    }
    if (v->t == T_NIL)
        return;
    if (tlen[ti] >= MAXITEM) {
        seterr("table full");
        return;
    }
    tkeys[ti][tlen[ti]] = *key;
    tvals[ti][tlen[ti]] = *v;
    tlen[ti]++;
}
int table_border(int ti)
{
    int n;
    Val k;
    n = 0;
    k.t = T_INT;
    k.s = "";
    for (;;) {
        k.n = n + 1;
        if (table_find(ti, &k) < 0)
            return n;
        n++;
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
    Val r;
    int i;
    i = find_var(name, curframe);
    if (i < 0 && curframe != 0)
        i = find_var(name, 0);
    if (i < 0) {
        r.t = T_NIL;
        r.n = 0;
        r.s = "";
        return mk(r.t, r.n, r.s);
    }
    return mk(vval[i].t, vval[i].n, vval[i].s);
}
void push_local(char *name, Val *v)
{
    int i;
    if (nvar >= MAXVAR) {
        seterr("too many variables");
        return;
    }
    i = nvar;
    nvar++;
    s_ncpy(vname[i], name, NAMELEN);
    vframe[i] = curframe;
    vlocal[i] = 1;
    vval[i] = *v;
}
void set_var(char *name, Val *v)
{
    int i;
    i = find_var(name, curframe);
    if (i < 0 && curframe != 0)
        i = find_var(name, 0);
    if (i < 0) {
        /* new global */
        if (nvar >= MAXVAR) {
            seterr("too many variables");
            return;
        }
        i = nvar;
        nvar++;
        s_ncpy(vname[i], name, NAMELEN);
        vframe[i] = 0;
        vlocal[i] = 0;
    }
    vval[i] = *v;
}
