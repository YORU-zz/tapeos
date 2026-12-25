/* tgo2.c - Tiny Go lexer + expression compiler.
 * Recursive descent emitting stack bytecode.
 * See docs/lang-tinygo.md for the subset. */
#include "tgo.h"


static int isalpha1(int c)
{ return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         c == '_'; }
static int isdigit1(int c) { return c >= '0' && c <= '9'; }

void lex_init(char *src)
{
    lp = src; lline = 1; toknl = 0;
    next_tok();
}
void next_tok(void)
{
    int c, i, nl;
    nl = 0;
    for (;;) {
        c = *lp & 255;
        if (c == '\n') { lline++; nl = 1; lp++; continue; }
        if (c == ' ' || c == '\t' || c == '\r') { lp++; continue; }
        if (c == '/' && lp[1] == '/') {
            while (*lp && *lp != '\n') lp++;
            continue;
        }
        if (c == '/' && lp[1] == '*') {
            lp += 2;
            while (*lp && !(lp[0] == '*' && lp[1] == '/')) {
                if (*lp == '\n') { lline++; nl = 1; }
                lp++;
            }
            if (*lp) lp += 2;
            continue;
        }
        break;
    }
    toknl = nl;
    tokline = lline;
    c = *lp & 255;
    if (!c) { tok = T_EOF; toktext[0] = 0; return; }
    if (isalpha1(c)) {
        i = 0;
        while (isalpha1(*lp & 255) || isdigit1(*lp & 255)) {
            if (i < 63) toktext[i++] = *lp;
            lp++;
        }
        toktext[i] = 0; tok = T_ID; return;
    }
    if (isdigit1(c)) {
        int v, base;
        v = 0; base = 10;
        if (c == '0' && (lp[1] == 'x' || lp[1] == 'X')) {
            base = 16; lp += 2;
            while (isdigit1(*lp & 255) ||
                   (*lp >= 'a' && *lp <= 'f') ||
                   (*lp >= 'A' && *lp <= 'F')) {
                int d;
                d = *lp & 255;
                if (d >= 'a') d = d - 'a' + 10;
                else if (d >= 'A') d = d - 'A' + 10;
                else d = d - '0';
                v = v * 16 + d; lp++;
            }
        } else {
            while (isdigit1(*lp & 255) || *lp == '_') {
                if (*lp != '_') v = v * base + (*lp - '0');
                lp++;
            }
        }
        if (*lp == '.') { /* float literal: truncate */
            lp++;
            while (isdigit1(*lp & 255)) lp++;
        }
        toknum = v; tok = T_NUM; toktext[0] = 0; return;
    }
    if (c == '"' || c == '`') {
        char buf[256]; int n, q;
        q = c; lp++; n = 0;
        while (*lp && *lp != q) {
            int ch;
            ch = *lp & 255; lp++;
            if (ch == '\\' && q == '"') {
                ch = *lp & 255; lp++;
                if (ch == 'n') ch = '\n';
                else if (ch == 't') ch = '\t';
                else if (ch == 'r') ch = '\r';
                else if (ch == '0') ch = 0;
            }
            if (ch == '\n') lline++;
            if (n < 255) buf[n++] = ch;
        }
        if (*lp == q) lp++;
        buf[n] = 0;
        toknum = intern_str(buf, n);
        tok = T_STR; toktext[0] = 0; return;
    }
    if (c == '\'') {
        int ch;
        lp++; ch = *lp & 255; lp++;
        if (ch == '\\') {
            ch = *lp & 255; lp++;
            if (ch == 'n') ch = '\n';
            else if (ch == 't') ch = '\t';
            else if (ch == 'r') ch = '\r';
            else if (ch == '0') ch = 0;
        }
        if (*lp == '\'') lp++;
        toknum = ch; tok = T_NUM; toktext[0] = 0; return;
    }
    /* symbols, longest first */
    tok = T_SYM; i = 0;
    if ((lp[0] == '.' && lp[1] == '.' && lp[2] == '.') ||
        (lp[0] == '<' && lp[1] == '<' && lp[2] == '=') ||
        (lp[0] == '>' && lp[1] == '>' && lp[2] == '=') ||
        (lp[0] == '&' && lp[1] == '^' && lp[2] == '=')) {
        toktext[0] = lp[0]; toktext[1] = lp[1];
        toktext[2] = lp[2]; toktext[3] = 0; lp += 3; return;
    }
    if ((lp[0] == ':' && lp[1] == '=') ||
        (lp[0] == '=' && lp[1] == '=') ||
        (lp[0] == '!' && lp[1] == '=') ||
        (lp[0] == '<' && lp[1] == '=') ||
        (lp[0] == '>' && lp[1] == '=') ||
        (lp[0] == '&' && lp[1] == '&') ||
        (lp[0] == '|' && lp[1] == '|') ||
        (lp[0] == '+' && lp[1] == '+') ||
        (lp[0] == '-' && lp[1] == '-') ||
        (lp[0] == '+' && lp[1] == '=') ||
        (lp[0] == '-' && lp[1] == '=') ||
        (lp[0] == '*' && lp[1] == '=') ||
        (lp[0] == '/' && lp[1] == '=') ||
        (lp[0] == '%' && lp[1] == '=') ||
        (lp[0] == '<' && lp[1] == '-') ||
        (lp[0] == '<' && lp[1] == '<') ||
        (lp[0] == '>' && lp[1] == '>') ||
        (lp[0] == '&' && lp[1] == '^') ||
        (lp[0] == '|' && lp[1] == '=') ||
        (lp[0] == '&' && lp[1] == '=') ||
        (lp[0] == '^' && lp[1] == '=')) {
        toktext[0] = lp[0]; toktext[1] = lp[1];
        toktext[2] = 0; lp += 2; return;
    }
    toktext[0] = c; toktext[1] = 0; lp++;
}
void lex_mark(void)
{
    int i;
    save_lp = lp; save_line = lline;
    save_tok = tok; save_num = toknum;
    save_tokline = tokline;
    for (i = 0; i < 64; i++) save_text[i] = toktext[i];
}
void lex_rewind(void)
{
    int i;
    lp = save_lp; lline = save_line;
    tok = save_tok; toknum = save_num;
    tokline = save_tokline;
    for (i = 0; i < 64; i++) toktext[i] = save_text[i];
}
