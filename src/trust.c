/* trust.c - Tiny Rust common: names, strings,
 * AST nodes, output.  Evaluator is trust3.c,
 * builtins/methods trust5.c, parser trust2.c,
 * main trust4.c (CC relocation cap splits).
 * Reproduction-side flavour (language shelf),
 * not a novel mechanism. */
#include "trust.h"
#ifdef TRUST_HOST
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
char secbuf[256];
int err, errline;
char errbuf[192];
char *errmsg;
char namebuf[MAXNAME][NAMELEN];
int nname;
char strpool[STRPOOL];
int strtab[MAXSTR], nstr, strpool_used;
char ntype[MAXNODE];
int na[MAXNODE], nb[MAXNODE], nc[MAXNODE];
int nnext[MAXNODE], nnode, nline[MAXNODE];
int argvals[MAXARGS], nargvals;
char *argstrs[MAXARGS];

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
    for (i = 0; i < 191 && m[i]; i++)
        errbuf[i] = m[i];
    errbuf[i] = 0;
    errmsg = errbuf;
}
/* error with a variable name spliced in:
 * pre + `name` + post */
void err_name(char *pre, int name, char *post)
{
    int i, j;
    if (err) return;
    err = 1; i = 0;
    for (j = 0; pre[j] && i < 188; j++)
        errbuf[i++] = pre[j];
    errbuf[i++] = '`';
    for (j = 0; namebuf[name][j] && i < 188; j++)
        errbuf[i++] = namebuf[name][j];
    errbuf[i++] = '`';
    for (j = 0; post[j] && i < 190; j++)
        errbuf[i++] = post[j];
    errbuf[i] = 0;
    errmsg = errbuf;
}
int intern_name(char *s, int len)
{
    int i, j;
    if (len >= NAMELEN) len = NAMELEN - 1;
    for (i = 0; i < nname; i++) {
        if (s_len(namebuf[i]) != len) continue;
        for (j = 0; j < len; j++)
            if (namebuf[i][j] != s[j]) break;
        if (j == len) return i;
    }
    if (nname >= MAXNAME) {
        seterr("name table full");
        return 0;
    }
    i = nname++;
    for (j = 0; j < len; j++) namebuf[i][j] = s[j];
    namebuf[i][len] = 0;
    return i;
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
    nnext[i] = -1; nline[i] = errline;
    return i;
}

/* resident state for overlay TUs */
char *pp;
int pline, no_struct;
int argchain[16];
char capbuf[256];
int caplen;
int arg_link[MAXVAL];
