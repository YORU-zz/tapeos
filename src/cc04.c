/* cc04.c - CC: next_tok, accept, expect, tok_is, str_eq, str_len, ,
   str_copy, find_macro, pp_putc, pp_puts */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int pool_eq(int off, char *s);
int pp_getc(void);
int pp_peek(void);
int is_alpha(int c);
int is_digit(int c);
int is_alnum(int c);
int hex_val(int c);
int escape_val(void);
void num_accum(int base, int digit);

void next_tok(void)
{
    int c;
    int i;
    int v;
    int base;
    if (err_count >= 20) {
        tok = TK_EOF;
        return;
    }
    c = pp_peek();
    while (c == 32 || c == 9 || c == 13 || c == 10 || c == 12) {
        pp_getc();
        c = pp_peek();
    }
    tok_line = cur_line;
    tok_pos = pp_pos;
    if (tok_limit > 0 && pp_pos >= tok_limit) {
        tok = TK_EOF;
        return;
    }
    if (c < 0) {
        tok = TK_EOF;
        return;
    }
    if (is_alpha(c)) {
        i = 0;
        while (is_alnum(pp_peek())) {
            if (i < 63)
                tok_id[i++] = pp_getc();
            else
                pp_getc();
        }
        tok_id[i] = 0;
        tok = TK_ID;
        return;
    }
    if (is_digit(c)) {
        num_lo = 0;
        num_hi = 0;
        base = 10;
        if (c == 48) {
            pp_getc();
            c = pp_peek();
            if (c == 'x' || c == 'X') {
                pp_getc();
                base = 16;
                while (hex_val(pp_peek()) >= 0)
                    num_accum(16, hex_val(pp_getc()));
            } else {
                base = 8;
                while (pp_peek() >= 48 && pp_peek() <= 55)
                    num_accum(8, pp_getc() - 48);
            }
        } else {
            while (is_digit(pp_peek()))
                num_accum(10, pp_getc() - 48);
        }
        tok_val = num_lo;
        tok_val_hi = num_hi;
        tok_islong = 0;
        tok_isuns = 0;
        /* suffixes u/l */
        c = pp_peek();
        while (c == 'u' || c == 'U' || c == 'l' ||
            c == 'L') {
            if (c == 'u' || c == 'U')
                tok_isuns = 1;
            else
                tok_islong = 1;
            pp_getc();
            c = pp_peek();
        }
        if (tok_val_hi != 0)
            tok_islong = 1;
        else if (!tok_isuns && base == 10 &&
            num_lo > 32767)
            tok_islong = 1;
        else if (!tok_islong && base != 10 &&
            num_lo > 32767)
            tok_isuns = 1;
        tok = TK_NUM;
        return;
    }
    if (c == 39) {
        pp_getc();
        if (pp_peek() == 92) {
            pp_getc();
            v = escape_val();
        } else {
            v = pp_getc();
        }
        if (pp_peek() == 39)
            pp_getc();
        else
            error("bad char literal");
        tok_val = v;
        tok_val_hi = 0;
        tok_islong = 0;
        tok_isuns = 0;
        tok = TK_NUM;
        return;
    }
    if (c == 34) {
        pp_getc();
        i = 0;
        while (pp_peek() >= 0 && pp_peek() != 34) {
            if (pp_peek() == 92) {
                pp_getc();
                v = escape_val();
            } else {
                v = pp_getc();
            }
            if (i < 255)
                tok_str[i++] = v;
        }
        if (pp_peek() == 34)
            pp_getc();
        tok_str[i] = 0;
        tok_str_len = i;
        tok = TK_STR;
        return;
    }
    pp_getc();
    if (c == '=' && pp_peek() == '=') { pp_getc(); tok = TK_EQ; return; }
    if (c == '!' && pp_peek() == '=') { pp_getc(); tok = TK_NE; return; }
    if (c == '<' && pp_peek() == '=') { pp_getc(); tok = TK_LE; return; }
    if (c == '>' && pp_peek() == '=') { pp_getc(); tok = TK_GE; return; }
    if (c == '&' && pp_peek() == '&') { pp_getc(); tok = TK_AND; return; }
    if (c == '|' && pp_peek() == '|') { pp_getc(); tok = TK_OR; return; }
    if (c == '+' && pp_peek() == '+') { pp_getc(); tok = TK_INC; return; }
    if (c == '-' && pp_peek() == '-') { pp_getc(); tok = TK_DEC; return; }
    if (c == '-' && pp_peek() == '>') { pp_getc(); tok = TK_ARROW; return; }
    if (c == '<' && pp_peek() == '<') {
        pp_getc();
        if (pp_peek() == '=') { pp_getc(); tok = TK_SHLEQ; return; }
        tok = TK_SHL; return;
    }
    if (c == '>' && pp_peek() == '>') {
        pp_getc();
        if (pp_peek() == '=') { pp_getc(); tok = TK_SHREQ; return; }
        tok = TK_SHR; return;
    }
    if (c == '+' && pp_peek() == '=') { pp_getc(); tok = TK_ADDEQ; return; }
    if (c == '-' && pp_peek() == '=') { pp_getc(); tok = TK_SUBEQ; return; }
    if (c == '*' && pp_peek() == '=') { pp_getc(); tok = TK_MULEQ; return; }
    if (c == '/' && pp_peek() == '=') { pp_getc(); tok = TK_DIVEQ; return; }
    if (c == '%' && pp_peek() == '=') { pp_getc(); tok = TK_MODEQ; return; }
    if (c == '&' && pp_peek() == '=') { pp_getc(); tok = TK_ANDEQ; return; }
    if (c == '|' && pp_peek() == '=') { pp_getc(); tok = TK_OREQ; return; }
    if (c == '^' && pp_peek() == '=') { pp_getc(); tok = TK_XOREQ; return; }
    if (c == '.') {
        if (pp_peek() == '.') {
            pp_getc();
            if (pp_peek() == '.') {
                pp_getc();
                tok = TK_ELLIPSIS;
                return;
            }
            error("bad ..");
        }
        tok = '.';
        return;
    }
    tok = c;
}

int accept(int t)
{
    if (tok == t) {
        next_tok();
        return 1;
    }
    return 0;
}

void expect(int t, char *msg)
{
    if (tok != t)
        error(msg);
    else
        next_tok();
}

int tok_is(char *s)
{
    int i;
    if (tok != TK_ID)
        return 0;
    i = 0;
    while (s[i]) {
        if (tok_id[i] != s[i])
            return 0;
        i++;
    }
    return tok_id[i] == 0;
}

int str_eq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i])
            return 0;
        i++;
    }
    return a[i] == b[i];
}

int str_len(char *s)
{
    int i;
    i = 0;
    while (s[i])
        i++;
    return i;
}

void str_copy(char *dst, char *src)
{
    int i;
    i = 0;
    while (src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

int find_macro(char *name)
{
    int i;
    i = 0;
    while (i < nmacro) {
        if (pool_eq(macro_name[i], name))
            return i;
        i++;
    }
    return -1;
}

void pp_putc(int c)
{
    if (pp_len >= PP_MAX) {
        error("preprocessed text too big");
        return;
    }
    big_put(RG_PP, pp_len, c & 255);
    pp_len++;
}

void pp_puts(char *s)
{
    while (*s) {
        pp_putc(*s & 255);
        s++;
    }
}

