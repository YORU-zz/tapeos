/* toz.c - Tiny Oz common: values, dataflow
 * variables, unification, GC, printing.
 * Resident: all mutable state lives here and
 * in toz3.c so overlay reloads cannot lose it.
 * Reproduction-side flavour (language shelf),
 * not a novel mechanism. */
#include "toz.h"
#ifdef TOZ_HOST
int __cc_conout(int c) { putchar(c); return c; }
int __cc_getlin(char *buf, int max)
{
    int n;
    if (!fgets(buf, max, stdin)) return -1;
    n = (int)strlen(buf);
    while (n > 0 && (buf[n-1] == '\n' ||
                     buf[n-1] == '\r'))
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
int err, errline;
char errbuf[64];
char *errmsg;
char atomname[MAXATOM][ATOMLEN];
int natom;
char varname[MAXVAR][VARLEN];
int nvar;
char strpool[STRPOOL];
int strtab[MAXSTR], nstr, strpool_used;
char ntype[MAXNODE];
int na[MAXNODE], nb[MAXNODE], nc[MAXNODE];
int nnext[MAXNODE], nnode;
char vtype[MAXVAL];
int vx[MAXVAL], vy[MAXVAL];
static char vmark[MAXVAL];
static int vfree;
int envvar[MAXENV], envval[MAXENV], envnext[MAXENV];
static char emark[MAXENV];
int efree;
int global_env, repl_env, quit_flag, repl_mode;
int atom_true, atom_false, atom_unit;
int atom_nil, atom_failure, atom_error;
static int rootstk[64], nroot;
static int erootstk[64], neroot;
static int nil_val = -1, unit_val = -1;

int s_len(char *s)
{ int n; n = 0; while (s[n]) n++; return n; }
int s_eq(char *a, char *b)
{
    int i; i = 0;
    while (a[i] && a[i] == b[i]) i++;
    return a[i] == b[i];
}
void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++) __cc_conout(s[i] & 255);
}
void out_n(int v)
{
    char b[12]; int i;
    i = 11; b[i] = 0;
    if (v == 0) { i--; b[i] = '0'; }
    if (v == -32768) { out_s("-32768"); return; }
    if (v < 0) {
        int u; u = -v;
        while (u > 0) {
            i--; b[i] = '0' + (u % 10); u = u / 10;
        }
        i--; b[i] = '-';
    } else {
        while (v > 0) {
            i--; b[i] = '0' + (v % 10); v = v / 10;
        }
    }
    out_s(b + i);
}
void seterr(char *m)
{
    int i;
    if (err) return;
    err = 1;
    for (i = 0; i < 63 && m[i]; i++) errbuf[i] = m[i];
    errbuf[i] = 0;
    errmsg = errbuf;
}
static int intern_tab(char *s, int len,
                      char *tab, int *count,
                      int max, int width)
{
    int i, j;
    if (len >= width) len = width - 1;
    for (i = 0; i < *count; i++) {
        if (s_len(tab + i * width) != len) continue;
        for (j = 0; j < len; j++)
            if (tab[i * width + j] != s[j]) break;
        if (j == len) return i;
    }
    if (*count >= max) {
        seterr("name table full");
        return 0;
    }
    i = (*count)++;
    for (j = 0; j < len; j++) tab[i * width + j] = s[j];
    tab[i * width + len] = 0;
    return i;
}
int intern_atom(char *s, int len)
{
    return intern_tab(s, len, &atomname[0][0],
                      &natom, MAXATOM, ATOMLEN);
}
int intern_var(char *s, int len)
{
    return intern_tab(s, len, &varname[0][0],
                      &nvar, MAXVAR, VARLEN);
}
int intern_str(char *s, int len)
{
    int i, j, off;
    for (i = 0; i < nstr; i++) {
        off = strtab[i];
        if (s_len(strpool + off) != len) continue;
        for (j = 0; j < len; j++)
            if (strpool[off + j] != s[j]) break;
        if (j == len) return i;
    }
    if (nstr >= MAXSTR ||
        strpool_used + len + 1 > STRPOOL) {
        seterr("string pool full");
        return 0;
    }
    off = strpool_used;
    for (j = 0; j < len; j++)
        strpool[off + j] = s[j];
    strpool[off + len] = 0;
    strpool_used += len + 1;
    strtab[nstr] = off;
    return nstr++;
}
int newnode(int type, int a, int b, int c)
{
    int i;
    if (nnode >= MAXNODE) {
        seterr("program too large");
        return 0;
    }
    i = nnode++;
    ntype[i] = (char)type;
    na[i] = a; nb[i] = b; nc[i] = c;
    nnext[i] = -1;
    return i;
}
void rpush(int v)
{ if (nroot < 64) rootstk[nroot++] = v; }
void rpop(void) { if (nroot > 0) nroot--; }
void rootstk_update(int v)
{ if (nroot > 0) rootstk[nroot - 1] = v; }
void erpush(int e)
{ if (neroot < 64) erootstk[neroot++] = e; }
void erpop(void) { if (neroot > 0) neroot--; }

static void mark_val(int v);
static void mark_env(int e)
{
    while (e >= 0 && !emark[e]) {
        emark[e] = 1;
        mark_val(envval[e]);
        e = envnext[e];
    }
}
static void mark_val(int v)
{
    if (v < 0 || v >= MAXVAL || vmark[v]) return;
    vmark[v] = 1;
    if (vtype[v] == V_CONS || vtype[v] == V_REC) {
        mark_val(vx[v]);
        if (vtype[v] == V_CONS) mark_val(vy[v]);
    } else if (vtype[v] == V_VAR ||
               vtype[v] == V_CELL ||
               vtype[v] == V_PORT) {
        if (vx[v] >= 0) mark_val(vx[v]);
        if (vtype[v] == V_VAR && vy[v] >= 0)
            mark_val(vy[v]);
    } else if (vtype[v] == V_FUN) {
        mark_env(vy[v]);
    }
}
void gc_collect(void)
{
    int i;
    for (i = 0; i < MAXVAL; i++) vmark[i] = 0;
    for (i = 0; i < MAXENV; i++) emark[i] = 0;
    if (nil_val >= 0) mark_val(nil_val);
    if (unit_val >= 0) mark_val(unit_val);
    for (i = 0; i < nroot; i++) mark_val(rootstk[i]);
    for (i = 0; i < neroot; i++) mark_env(erootstk[i]);
    mark_env(global_env);
    mark_env(repl_env);
    gc_mark_roots();
    vfree = -1;
    for (i = MAXVAL - 1; i >= 0; i--) {
        if (!vmark[i]) {
            vtype[i] = 0;
            vx[i] = vfree;
            vfree = i;
        }
    }
    efree = -1;
    for (i = MAXENV - 1; i >= 0; i--) {
        if (!emark[i]) {
            envnext[i] = efree;
            efree = i;
        }
    }
}
int val_alloc(int type, int x, int y)
{
    int i;
    if (vfree < 0) gc_collect();
    if (vfree < 0) {
        seterr("value heap full");
        return nil_val;
    }
    i = vfree;
    vfree = vx[i];
    vtype[i] = (char)type;
    vx[i] = x; vy[i] = y;
    return i;
}
int mkint(int v) { return val_alloc(V_INT, v, 0); }
int mkatom(int a) { return val_alloc(V_ATOM, a, 0); }
int mknil(void)
{
    if (nil_val < 0) nil_val = val_alloc(V_NIL, 0, 0);
    return nil_val;
}
int mkunit(void)
{
    if (unit_val < 0)
        unit_val = val_alloc(V_ATOM, atom_unit, 0);
    return unit_val;
}
int mkbool(int b)
{ return mkatom(b ? atom_true : atom_false); }
int mkcons(int h, int t)
{
    int v;
    rpush(h); rpush(t);
    v = val_alloc(V_CONS, h, t);
    rpop(); rpop();
    return v;
}
int mkvar(void) { return val_alloc(V_VAR, -1, -1); }
int mkstrval(int stridx)
{
    char *s;
    int i, v;
    s = strpool + strtab[stridx];
    v = mknil();
    rpush(v);
    for (i = s_len(s) - 1; i >= 0; i--) {
        int c;
        c = mkint(s[i] & 255);
        v = mkcons(c, v);
        rootstk_update(v);
    }
    rpop();
    return v;
}
void gc_mark_val_ext(int v) { mark_val(v); }
void gc_mark_env_ext(int e) { mark_env(e); }
/* Lexer state + load sector buffer
 * (resident: overlay reloads must not lose
 * the scan position). */
char *lx_sp;
int lx_tok, lx_tokval, lx_line, lx_toksym;
char lx_tokbuf[64];
char secbuf[256];
/* Lexer token helpers (resident): keyword
 * string literals live in whichever overlay
 * calls these, so the comparison must happen
 * without loading another overlay first
 * (the TGO trap). */
int accept_sym(int s)
{
    if (lx_tok == T_SYM && lx_toksym == s) {
        lex_next();
        return 1;
    }
    return 0;
}
int is_kw(char *s)
{
    return lx_tok == T_ATOM && s_eq(lx_tokbuf, s);
}
int accept_kw(char *s)
{
    if (is_kw(s)) { lex_next(); return 1; }
    return 0;
}
void expect_sym(int s, char *m)
{
    if (!accept_sym(s)) {
        errline = lx_line;
        seterr(m);
    }
}
void expect_kw(char *s)
{
    if (!accept_kw(s)) {
        errline = lx_line;
        seterr("expected keyword");
    }
}
