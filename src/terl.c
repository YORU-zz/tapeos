/* terl.c - Tiny Erlang common: values, GC,
 * printing, script load.  Reproduction-side
 * flavour (language shelf), not a novel
 * mechanism. */
#include "terl.h"
#ifdef TE_HOST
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
static int efree;
int repl_env, quit_flag;
int atom_true, atom_false, atom_ok;
int atom_error, atom_normal, atom_eof;
static int rootstk[96], nroot;
static int erootstk[96], neroot;
static int nil_val = -1;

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
static void mark_val(int v);
static void mark_env(int e);
void gc_mark_val_ext(int v) { mark_val(v); }
void gc_mark_env_ext(int e) { mark_env(e); }
void rootstk_update(int v)
{ if (nroot > 0) rootstk[nroot - 1] = v; }
void rootstk_update2(int v)
{ if (nroot > 1) rootstk[nroot - 2] = v; }
void terl_init(void)
{
    atom_true = intern_atom("true", 4);
    atom_false = intern_atom("false", 5);
    atom_ok = intern_atom("ok", 2);
    atom_error = intern_atom("error", 5);
    atom_normal = intern_atom("normal", 6);
    atom_eof = intern_atom("eof", 3);
    repl_env = -1;
    gc_collect();
    mknil();
}
void rpush(int v)
{ if (nroot < 96) rootstk[nroot++] = v; }
void rpop(void) { if (nroot > 0) nroot--; }
void erpush(int e)
{ if (neroot < 96) erootstk[neroot++] = e; }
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
    if (vtype[v] == V_CONS) {
        mark_val(vx[v]);
        mark_val(vy[v]);
    } else if (vtype[v] == V_TUPLE) {
        mark_val(vx[v]);
    } else if (vtype[v] == V_FUN) {
        mark_env(vy[v]);
    }
}
/* roots in terl3.c frames/mailboxes */
void gc_mark_roots(void);
void gc_collect(void)
{
    int i;
    for (i = 0; i < MAXVAL; i++) vmark[i] = 0;
    for (i = 0; i < MAXENV; i++) emark[i] = 0;
    if (nil_val >= 0) mark_val(nil_val);
    for (i = 0; i < nroot; i++) mark_val(rootstk[i]);
    for (i = 0; i < neroot; i++) mark_env(erootstk[i]);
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
int mkcons(int h, int t)
{
    rpush(h); rpush(t);
    h = val_alloc(V_CONS, h, t);
    rpop(); rpop();
    return h;
}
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
        rootstk[nroot - 1] = v;
    }
    rpop();
    return v;
}
int mklist2(int a, int b)
{
    int t;
    rpush(a); rpush(b);
    t = mkcons(b, mknil());
    t = mkcons(a, t);
    rpop(); rpop();
    return t;
}
int list_len(int v)
{
    int n;
    n = 0;
    while (v >= 0 && vtype[v] == V_CONS) {
        n++; v = vy[v];
    }
    if (v < 0 || vtype[v] != V_NIL) return -1;
    return n;
}
int list_nth(int v, int i)
{
    while (i > 0 && vtype[v] == V_CONS) {
        v = vy[v]; i--;
    }
    if (vtype[v] != V_CONS) return mknil();
    return vx[v];
}
int list_reverse_into(int v, int acc)
{
    rpush(v); rpush(acc);
    while (vtype[v] == V_CONS) {
        acc = mkcons(vx[v], acc);
        rootstk[nroot - 1] = acc;
        v = vy[v];
        rootstk[nroot - 2] = v;
    }
    rpop(); rpop();
    return acc;
}
int env_lookup(int env, int var)
{
    while (env >= 0) {
        if (envvar[env] == var) return envval[env];
        env = envnext[env];
    }
    return -1;
}
int env_extend(int var, int val, int env)
{
    int i;
    rpush(val); erpush(env);
    if (efree < 0) gc_collect();
    rpop(); erpop();
    if (efree < 0) {
        seterr("env heap full");
        return env;
    }
    i = efree;
    efree = envnext[i];
    envvar[i] = var;
    envval[i] = val;
    envnext[i] = env;
    return i;
}
