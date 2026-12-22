/* tjulia.c - Tiny Julia: a small Julia subset
 * for TapeOS, written in C for CC.
 * Reproduction-side flavour (language shelf),
 * not a novel mechanism.
 *
 * Julia flavour kept: function/end blocks,
 * multiple dispatch on ::Type annotations,
 * struct/mutable struct, 1-based arrays,
 * ranges a:b, comprehensions, string
 * interpolation "$x", * string concatenation,
 * broadcasting .+ and f.(xs), anonymous
 * functions x -> x+1, do blocks, macros
 * @show/@assert/@time, try/catch, Dict with
 * => pairs, symbols, pipe |>, ternary,
 * short-circuit && ||, elseif, begin/let.
 * Values: 16-bit Int, Bool, String, Array,
 * Tuple, Dict, Range, Symbol, Nothing,
 * struct instances, functions.  No floating
 * point: / is truncating integer division
 * (documented empty cell, as the shelf).
 *
 * Direct-eval interpreter: function and loop
 * bodies are re-parsed from their source span
 * on each execution, so there is no AST pool.
 *
 * Usage (82 argument convention; argument
 * form runs to completion, no interactive
 * input; stdout is the program's own output):
 *   TJULIA FILE.JL [ARGS...]
 *   TJULIA -c 'println(1+2)'
 *   TJULIA -V
 *   TJULIA          (interactive, exit() ends)
 */
#include "tjulia.h"
#ifdef TJ_HOST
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
void s_copy(char *d, char *s, int cap)
{
    int i;
    i = 0;
    while (s[i] && i < cap - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
}
void out_c(int c)
{
    if (outmode == 1) {
        if (outlen < outcap - 1) {
            outbuf[outlen] = c;
            outlen++;
            outbuf[outlen] = 0;
        }
    } else {
        __cc_conout(c & 255);
    }
}
void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++) out_c(s[i] & 255);
}
void out_n(int v)
{
    char b[16];
    int i;
    unsigned int u;
    i = 15;
    b[i] = 0;
    if (v < 0) u = (unsigned int)(-v);
    else u = (unsigned int)v;
    if (u == 0) { i--; b[i] = '0'; }
    while (u > 0) {
        i--;
        b[i] = '0' + (int)(u % 10);
        u = u / 10;
    }
    if (v < 0) { i--; b[i] = '-'; }
    out_s(&b[i]);
}
void seterr(char *m)
{
    if (!err) {
        err = 1;
        s_copy(errmsg, m, 128);
    }
}
void setpending(char *m)
{
    if (!err && !pending_err) {
        pending_err = 1;
        s_copy(pending_msg, m, 128);
    }
}
void raise_pending(void)
{
    if (pending_err && !err) {
        err = 1;
        s_copy(errmsg, pending_msg, 128);
    }
    pending_err = 0;
}
void seterr2(char *a, char *b)
{
    int i, j;
    if (err) return;
    err = 1;
    i = 0;
    while (a[i] && i < 100) { errmsg[i] = a[i]; i++; }
    j = 0;
    while (b[j] && i < 126) { errmsg[i] = b[j]; i++; j++; }
    errmsg[i] = 0;
}
int find_name(char *s)
{
    int i;
    for (i = 0; i < nname; i++)
        if (s_eq(&namepool[nameoff[i]], s)) return i;
    return -1;
}
int intern(char *s)
{
    int i, len;
    i = find_name(s);
    if (i >= 0) return i;
    len = s_len(s);
    if (nname >= MAXNAME ||
        namepoolused + len + 1 >= NAMEPOOL) {
        seterr("too many names");
        return 0;
    }
    nameoff[nname] = namepoolused;
    s_copy(&namepool[namepoolused], s, len + 1);
    namepoolused += len + 1;
    nname++;
    return nname - 1;
}
char *name_str(int id)
{
    if (id < 0 || id >= nname) return "?";
    return &namepool[nameoff[id]];
}

/* ---- lexer ---- */
static int is_alpha(int c)
{
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') || c == '_';
}
static int is_digit(int c) { return c >= '0' && c <= '9'; }
void lex_init(char *s)
{
    src = s;
    spos = 0;
    brdepth = 0;
    next_tok();
}
static int peek_c(int off)
{
    return src[spos + off] & 255;
}
int is_kw(char *kw)
{
    return tok == T_ID && tokname >= 0 &&
           s_eq(name_str(tokname), kw);
}
int accept_kw(char *kw)
{
    if (is_kw(kw)) { next_tok(); return 1; }
    return 0;
}
void expect_tok(int t, char *what)
{
    if (tok == t) next_tok();
    else seterr2("expected ", what);
}
void skip_sep(void)
{
    while (tok == T_SEP) next_tok();
}

