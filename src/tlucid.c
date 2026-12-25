/* tlucid.c - Tiny Lucid common.
 * Evaluator is tlucid4.c (relocation cap).
 * Demand-driven (eduction): eval(node, env, t)
 * answers the value of a stream expression at
 * time t, demanding subexpressions only as
 * the operators require:
 *   first X   -> X at 0 (constant stream)
 *   next X    -> X at t+1
 *   current X -> X at t
 *   A fby B   -> A at 0 if t=0, else B at t-1
 *   X asa P   -> X at the first s with P(s)
 *                true (constant stream)
 *   X upon P  -> X at (number of true P in
 *                [0,t)): repeats the old value,
 *                advancing only upon P
 *   X wvr P   -> the t-th value of X at times
 *                P is true (whenever: the
 *                filtered subsequence)
 * Variable demands are memoised per binding
 * and time; a demand that reaches itself is
 * a circular-demand error, not a hang.
 * Reproduction-side flavour (language shelf),
 * not a novel mechanism. */
#include "tlucid.h"
#ifdef TLUCID_HOST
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
int err, errline, quit_flag;
char errbuf[64];
char *errmsg;
char namebuf[MAXNAME][NAMELEN];
int nname;
char strpool[STRPOOL];
int strtab[MAXSTR], nstr, strpool_used;
char ntype[MAXNODE];
int na[MAXNODE], nb[MAXNODE], nc[MAXNODE];
int nnext[MAXNODE], nnode;
int argvals[MAXARGS], nargvals;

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
    nnext[i] = -1;
    return i;
}
