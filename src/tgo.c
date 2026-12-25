/* tgo.c - Tiny Go common + main + script load.
 * Reproduction-side flavour (language shelf),
 * not a novel mechanism.
 *
 * Usage (82 argument convention: argument form
 * runs to completion, stdout is the program's
 * own output only; -V banner, -h help):
 *   TGO FILE.GO [args...]
 *   TGO -c "package main; func main() {...}"
 *   TGO -V
 * No REPL: Go is a compiled language, so the
 * interactive form is intentionally absent
 * (documented empty cell). */
#include "tgo.h"
#ifdef TG_HOST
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
int prog[2048];
int ncode;
char funcname[MAXFUNC][NAMELEN];
int funcpc[MAXFUNC], funcnarg[MAXFUNC], nfunc;
char globname[MAXGLOB][NAMELEN];
int nglob;
int err, errline;
char *errmsg;
char strpool[STRPOOL];
int strpool_used;
int strtab[MAXSTR], nstr;

int s_len(char *s) { int n; n = 0; while (s[n]) n++; return n; }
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
        while (u > 0) { i--; b[i] = '0' + (u % 10); u = u / 10; }
        i--; b[i] = '-';
    } else {
        while (v > 0) { i--; b[i] = '0' + (v % 10); v = v / 10; }
    }
    out_s(b + i);
}
void seterr(char *m)
{
    int i;
    if (err) return;
    err = 1;
    /* copy: m may be a literal in an overlay */
    for (i = 0; i < 63 && m[i]; i++) errbuf[i] = m[i];
    errbuf[i] = 0;
    errmsg = errbuf;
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
    if (nstr >= MAXSTR || strpool_used + len + 1 > STRPOOL) {
        seterr("string pool full");
        return 0;
    }
    off = strpool_used;
    for (j = 0; j < len; j++) strpool[off + j] = s[j];
    strpool[off + len] = 0;
    strpool_used += len + 1;
    strtab[nstr] = off;
    return nstr++;
}

void copyname(char *d, char *s)
{
    int i;
    for (i = 0; i < NAMELEN - 1 && s[i]; i++) d[i] = s[i];
    d[i] = 0;
}
int find_func(char *name)
{
    int i;
    for (i = 0; i < nfunc; i++)
        if (s_eq(funcname[i], name)) return i;
    if (nfunc >= MAXFUNC) { seterr("too many funcs"); return 0; }
    copyname(funcname[nfunc], name);
    funcpc[nfunc] = -1;
    funcnarg[nfunc] = 0;
    return nfunc++;
}
int find_glob(char *name)
{
    int i;
    for (i = 0; i < nglob; i++)
        if (s_eq(globname[i], name)) return i;
    if (nglob >= MAXGLOB) { seterr("too many globals"); return 0; }
    copyname(globname[nglob], name);
    return nglob++;
}
/* token predicates live in the resident: callers in
 * overlays pass string literals that sit in the
 * overlay seat, so these must run while the caller
 * overlay is still loaded. */
int is_sym(char *s) { return tok == T_SYM && s_eq(toktext, s); }
int accept_sym(char *s)
{ if (is_sym(s)) { next_tok(); return 1; } return 0; }
void expect_sym(char *s)
{
    if (!accept_sym(s)) {
        errline = tokline;
        seterr("syntax error");
    }
}
int is_id(char *s) { return tok == T_ID && s_eq(toktext, s); }
int accept_id(char *s)
{ if (is_id(s)) { next_tok(); return 1; } return 0; }
void expect_id(void)
{
    if (tok != T_ID) { errline = tokline; seterr("name expected"); }
}



int load_file(char *file, char *buf, int cap);

int tgo_main(int argc, char **argv)
{
    int i, n;
    char *file;
    file = 0;
    for (i = 0; i < argc; i++) {
        if (s_eq(argv[i], "-V") || s_eq(argv[i], "--version")) {
            out_s("TGO (Tiny Go)\r\n");
            return 0;
        } else if (s_eq(argv[i], "-h") ||
                   s_eq(argv[i], "--help")) {
            out_s("TGO FILE.GO | TGO -c SRC | TGO -V\r\n");
            return 0;
        } else if (s_eq(argv[i], "-c")) {
            if (i + 1 >= argc) {
                out_s("TGO: -c needs source\r\n");
                return 1;
            }
            n = s_len(argv[i + 1]);
            if (n >= SRCSZ) n = SRCSZ - 1;
            for (n = 0; argv[i + 1][n] && n < SRCSZ - 1; n++)
                srcbuf[n] = argv[i + 1][n];
            srcbuf[n] = 0;
            file = "-c";
            break;
        } else if (!file) file = argv[i];
        else break; /* extra args: os.Args, ignored */
    }
    if (!file) {
        out_s("TGO FILE.GO | TGO -c SRC | TGO -V\r\n");
        return 1;
    }
    if (!s_eq(file, "-c")) {
        n = load_file(file, srcbuf, SRCSZ);
        if (n < 0) { out_s("TGO: LOAD ERROR\r\n"); return 1; }
    }
    if (compile_src(srcbuf) != 0) {
        out_s("TGO: compile error line ");
        out_n(errline);
        out_s(": "); out_s(errmsg); out_s("\r\n");
        return 1;
    }
    if (run_vm() != 0) {
        out_s("TGO: ");
        out_s(errmsg); out_s("\r\n");
        return 1;
    }
    return 0;
}

#ifdef TG_HOST
int main(int argc, char **argv)
{
    return tgo_main(argc - 1, argv + 1);
}
#endif
