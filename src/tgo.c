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



/* script reading: legacy FS, root only (as TCASL) */
#define K_CURDRV 0xE904
#define K_NAMEBUF 0xE358
static int upcase1(int c)
{ return (c >= 'a' && c <= 'z') ? c - 32 : c; }
static char secbuf[256];
int load_file(char *file, char *buf, int cap)
{
#ifdef TG_HOST
    FILE *f; int n;
    f = fopen(file, "rb");
    if (!f) return -1;
    n = (int)fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;
    return n;
#else
    char name10[10];
    int drv, old, ent, rec, left, len, i, c;
    drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    if (file[0] && upcase1(file[1] & 255) == 'D' &&
        file[2] >= '0' && file[2] <= '9' && file[3] == ':') {
        if (upcase1(file[0] & 255) == 'F' && file[2] == '0') drv = 0;
        else if (upcase1(file[0] & 255) == 'R' && file[2] == '0') drv = 1;
        else return -1;
        file += 4;
    }
    if (file[0] == '/') file++;
    i = 0;
    while (file[i]) {
        c = file[i] & 255;
        if (i >= 10 || c <= 32 || c == '/' || c == ':') return -1;
        name10[i] = upcase1(c);
        i++;
    }
    if (i == 0) return -1;
    while (i < 10) name10[i++] = ' ';
    old = __cc_peek(K_CURDRV);
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, name10[i] & 255);
    __cc_poke(K_CURDRV, drv);
    ent = 0;
    if (__cc_fs_begin() == 0) ent = __cc_fs_find();
    __cc_poke(K_CURDRV, old);
    if (ent == 0) return -1;
    rec = __cc_peek16(ent + 10);
    left = __cc_peek16(ent + 12);
    len = 0;
    while (left > 0 && len < cap - 1) {
        int n;
        if (__cc_blk_read(drv, rec, secbuf) != 0) break;
        rec++;
        n = left > 256 ? 256 : left;
        if (n > cap - 1 - len) n = cap - 1 - len;
        for (i = 0; i < n; i++) { buf[len] = secbuf[i]; len++; }
        left -= n;
    }
    buf[len] = 0;
    return len;
#endif
}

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
