/* tforth.c - Tiny Forth: a small Forth system
 * for TapeOS, written in C for CC.
 * Reproduction-side flavour (language shelf),
 * not a novel mechanism.
 *
 * ANS Forth core subset: data/return stacks,
 * colon definitions with RECURSE, VARIABLE /
 * CONSTANT / CREATE / VALUE, IF ELSE THEN,
 * BEGIN UNTIL/WHILE REPEAT/AGAIN, DO ?DO LOOP
 * +LOOP LEAVE, CASE OF ENDOF ENDCASE, strings
 * (." S" TYPE), BASE/HEX/DECIMAL, INCLUDE and
 * EVALUATE, tick/EXECUTE, WORDS/SEE.
 * Cells are 16-bit.  Data-space addresses are
 * byte offsets into the data space (not machine
 * addresses); PEEK/POKE reach machine memory.
 * No floating point, no DOES>, no IMMEDIATE /
 * POSTPONE, no file wordset beyond INCLUDE.
 *
 * Usage (82 argument convention; argument
 * form runs to completion, no interactive
 * input; stdout is the program's own output):
 *   TFORTH FILE.FTH [ARGS...]
 *   TFORTH -c '1 2 + .'
 *   TFORTH -V
 *   TFORTH          (interactive, BYE to exit)
 */
#include "tforth.h"
#ifdef TF_HOST
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int __cc_conout(int c) { putchar(c); return c; }
int __cc_keyin(void) { int c = getchar(); return c < 0 ? 13 : c; }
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
int __cc_poke16(int a, int v) { (void)a; return v; }
int __cc_fs_begin(void) { return -1; }
int __cc_fs_find(void) { return 0; }
int __cc_blk_read(int d, int r, char *b)
{ (void)d; (void)r; (void)b; return -1; }
#endif
int dstack[MAXSTACK];
int dsp;
int rstack[MAXSTACK];
int rsp;
char dname[MAXDICT][NAMELEN];
int dkind[MAXDICT]; /* 0 prim 1 user 2 var/create
                       3 const 4 value */
int darg[MAXDICT];  /* prim id / code start /
                       data addr / value */
int dlen[MAXDICT];  /* user body length */
int ndict;
int code[MAXCODE];
int ncode;
char dspace[DSPACESZ];
int here;
int base;
int state;          /* 0 interpret 1 compile */
int curdef;         /* dict index being defined */
int err;
char *errmsg;
int byeflag;
int exitcode;
int progargc;
char **progargv;
char srcbuf[SRCSZ];
char incbuf[1024];
char linebuf[256];
char *inp;
int inlen;
int inpos;
int depth;          /* execute recursion guard */

/* compiler control stack */
#define MAXCTL 64
int ctltype[MAXCTL];
int ctladdr[MAXCTL];
int nctl;
int leaveaddr[32];
int leaveid[32];
int nleave;
int loopseq;
int curloop;
/* ctl types: 1 IF 2 ELSE 3 BEGIN 4 WHILE
   5 DO 6 CASE 7 OF 8 ENDOF-marker */

int s_len(char *s)
{
    int n;
    n = 0;
    while (s[n]) n++;
    return n;
}
int s_eq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i]) i++;
    return a[i] == b[i];
}
void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++) __cc_conout(s[i] & 255);
}
void out_n(int v, int unsig)
{
    char b[20];
    int i;
    int neg;
    unsigned int u;
    neg = 0;
    u = (unsigned int)v;
    if (!unsig && v < 0) { neg = 1; u = (unsigned int)(-v); }
    i = 19;
    b[i] = 0;
    if (u == 0) { i--; b[i] = '0'; }
    while (u > 0) {
        int d;
        d = (int)(u % (unsigned int)base);
        i--;
        b[i] = d < 10 ? '0' + d : 'A' + d - 10;
        u = u / (unsigned int)base;
    }
    if (neg) { i--; b[i] = '-'; }
    out_s(&b[i]);
}
void seterr(char *m)
{
    if (!err) { err = 1; errmsg = m; }
}
void push(int v)
{
    if (dsp >= MAXSTACK) { seterr("stack overflow"); return; }
    dstack[dsp] = v;
    dsp++;
}
int pop(void)
{
    if (dsp <= 0) { seterr("stack underflow"); return 0; }
    dsp--;
    return dstack[dsp];
}
int peekn(int n)
{
    if (dsp <= n) { seterr("stack underflow"); return 0; }
    return dstack[dsp - 1 - n];
}
void rpush(int v)
{
    if (rsp >= MAXSTACK) { seterr("return stack overflow"); return; }
    rstack[rsp] = v;
    rsp++;
}
int rpop(void)
{
    if (rsp <= 0) { seterr("return stack underflow"); return 0; }
    rsp--;
    return rstack[rsp];
}
int fetch(int addr)
{
    if (addr < 0 || addr + 1 >= DSPACESZ) {
        seterr("bad address"); return 0;
    }
    return (dspace[addr] & 255) |
           ((dspace[addr + 1] & 255) << 8);
}
void store(int addr, int v)
{
    if (addr < 0 || addr + 1 >= DSPACESZ) {
        seterr("bad address"); return;
    }
    dspace[addr] = v & 255;
    dspace[addr + 1] = (v >> 8) & 255;
}
int cfetch(int addr)
{
    if (addr < 0 || addr >= DSPACESZ) {
        seterr("bad address"); return 0;
    }
    return dspace[addr] & 255;
}
void cstore(int addr, int v)
{
    if (addr < 0 || addr >= DSPACESZ) {
        seterr("bad address"); return;
    }
    dspace[addr] = v & 255;
}
int align2(int n) { return (n + 1) & ~1; }
int allot(int n)
{
    int a;
    a = here;
    here = align2(here + n);
    if (here >= DSPACESZ) {
        seterr("data space full");
        here = DSPACESZ - 2;
    }
    return a;
}
int find_word(char *name)
{
    int i;
    for (i = ndict - 1; i >= 0; i--)
        if (s_eq(dname[i], name)) return i;
    return -1;
}
int add_word(char *name, int kind, int arg)
{
    int i;
    if (ndict >= MAXDICT) { seterr("dictionary full"); return -1; }
    i = ndict;
    ndict++;
    {
        int j;
        for (j = 0; j < NAMELEN - 1 && name[j]; j++)
            dname[i][j] = name[j];
        dname[i][j] = 0;
    }
    dkind[i] = kind;
    darg[i] = arg;
    dlen[i] = 0;
    return i;
}
void emit(int cell)
{
    if (ncode >= MAXCODE) { seterr("code space full"); return; }
    code[ncode] = cell;
    ncode++;
}
int execute_word(int idx);
void interpret(char *text, int len);
int load_file(char *file, char *buf, int cap);

char *prim_names[] = {
    "DUP", "DROP", "SWAP", "OVER", "ROT",
    "-ROT", "NIP", "TUCK", "?DUP", "DEPTH",
    "PICK", "ROLL", "2DUP", "2DROP", "2SWAP",
    "2OVER", "+", "-", "*", "/",
    "MOD", "/MOD", "NEGATE", "ABS", "MIN",
    "MAX", "1+", "1-", "2+", "2-",
    "2*", "2/", "LSHIFT", "RSHIFT", "AND",
    "OR", "XOR", "INVERT", "*/", "*/MOD",
    "=", "<>", "<", ">", "<=",
    ">=", "0=", "0<>", "0<", "0>",
    "U<", "U>", "TRUE", "FALSE", "@",
    "!", "C@", "C!", "+!", "HERE",
    "ALLOT", ",", "C,", "CELLS"
};

#define NPRIM 125
int rndseed;
void sync_base(void)
{
    int b;
    b = fetch(0);
    if (b >= 2 && b <= 36) base = b;
    else store(0, base);
}
