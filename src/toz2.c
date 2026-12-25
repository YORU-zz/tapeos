/* toz2.c - Tiny Oz lexer (overlay).
 * Scan state itself is resident (toz.c). */
#include "toz.h"

static int is_alpha(int c)
{
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') || c == '_';
}
static int is_alnum(int c)
{
    return is_alpha(c) || (c >= '0' && c <= '9');
}
void lex_init(char *src)
{
    lx_sp = src;
    lx_line = 1;
    err = 0;
    errmsg = 0;
    errline = 0;
    lex_next();
}
void lex_next(void)
{
    int c, n;
    for (;;) {
        c = *lx_sp & 255;
        if (c == 0) { lx_tok = T_EOF; return; }
        if (c == '\n') { lx_line++; lx_sp++; continue; }
        if (c <= ' ') { lx_sp++; continue; }
        if (c == '%') {
            while (*lx_sp && *lx_sp != '\n') lx_sp++;
            continue;
        }
        if (c == '/' && lx_sp[1] == '*') {
            lx_sp += 2;
            while (*lx_sp &&
                   !(lx_sp[0] == '*' &&
                     lx_sp[1] == '/')) {
                if (*lx_sp == '\n') lx_line++;
                lx_sp++;
            }
            if (*lx_sp) lx_sp += 2;
            continue;
        }
        break;
    }
    c = *lx_sp & 255;
    if (c >= '0' && c <= '9') {
        n = 0;
        while (*lx_sp >= '0' && *lx_sp <= '9') {
            n = n * 10 + (*lx_sp - '0');
            lx_sp++;
        }
        lx_tok = T_NUM;
        lx_tokval = n;
        return;
    }
    if (c == '&' && lx_sp[1]) {
        /* Oz character literal &a */
        lx_tok = T_NUM;
        lx_tokval = lx_sp[1] & 255;
        lx_sp += 2;
        return;
    }
    if (c == '"') {
        n = 0;
        lx_sp++;
        while (*lx_sp && *lx_sp != '"') {
            int ch;
            ch = *lx_sp & 255;
            if (ch == '\\' && lx_sp[1]) {
                lx_sp++;
                ch = *lx_sp & 255;
                if (ch == 'n') ch = '\n';
                else if (ch == 't') ch = '\t';
                else if (ch == 'r') ch = '\r';
            }
            if (n < 63) lx_tokbuf[n++] = (char)ch;
            lx_sp++;
        }
        if (*lx_sp == '"') lx_sp++;
        lx_tokbuf[n] = 0;
        lx_tok = T_STR;
        lx_tokval = n;
        return;
    }
    if (c == '\'') {
        n = 0;
        lx_sp++;
        while (*lx_sp && *lx_sp != '\'') {
            if (n < 63)
                lx_tokbuf[n++] = *lx_sp;
            lx_sp++;
        }
        if (*lx_sp == '\'') lx_sp++;
        lx_tokbuf[n] = 0;
        lx_tok = T_ATOM;
        lx_tokval = n;
        return;
    }
    if (is_alpha(c)) {
        n = 0;
        while (is_alnum(*lx_sp & 255)) {
            if (n < 63) lx_tokbuf[n++] = *lx_sp;
            lx_sp++;
        }
        lx_tokbuf[n] = 0;
        lx_tokval = n;
        if (lx_tokbuf[0] == '_' && n == 1)
            lx_tok = T_ANON;
        else if (lx_tokbuf[0] >= 'A' &&
                 lx_tokbuf[0] <= 'Z' ||
                 lx_tokbuf[0] == '_')
            lx_tok = T_VAR;
        else
            lx_tok = T_ATOM;
        return;
    }
    lx_tok = T_SYM;
    lx_sp++;
    if (c == '=' && *lx_sp == '=') {
        lx_sp++; lx_toksym = 256; return;
    }
    if (c == '\\' && *lx_sp == '=') {
        lx_sp++; lx_toksym = 257; return;
    }
    if (c == '!' && *lx_sp == '=') {
        lx_sp++; lx_toksym = 257; return;
    }
    if (c == '=' && *lx_sp == '<') {
        lx_sp++; lx_toksym = 258; return;
    }
    if (c == '<' && *lx_sp == '=') {
        lx_sp++; lx_toksym = 258; return;
    }
    if (c == '>' && *lx_sp == '=') {
        lx_sp++; lx_toksym = 259; return;
    }
    if (c == ':' && *lx_sp == '=') {
        lx_sp++; lx_toksym = 260; return;
    }
    if (c == '.' && *lx_sp == '.') {
        lx_sp++; lx_toksym = 261; return;
    }
    lx_toksym = c;
}
