/* tjulia14.c - Tiny Julia lexer */
#include "tjulia.h"

static int is_alpha2(int c)
{
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') || c == '_';
}
static int is_digit2(int c) { return c >= '0' && c <= '9'; }
static int peek_c2(int off) { return src[spos + off] & 255; }
void next_tok(void)
{
    int c, c2, i;
    for (;;) {
        c = peek_c2(0);
        if (c == ' ' || c == '\t' || c == '\r') {
            spos++;
            continue;
        }
        if (c == '#') {
            if (peek_c2(1) == '=') {
                int nest;
                nest = 1;
                spos += 2;
                while (nest > 0 && peek_c2(0)) {
                    if (peek_c2(0) == '#' &&
                        peek_c2(1) == '=') {
                        nest++;
                        spos += 2;
                    } else if (peek_c2(0) == '=' &&
                               peek_c2(1) == '#') {
                        nest--;
                        spos += 2;
                    } else spos++;
                }
            } else {
                while (peek_c2(0) && peek_c2(0) != '\n')
                    spos++;
            }
            continue;
        }
        break;
    }
    c = peek_c2(0);
    tokstart = spos;
    tokval = 0;
    tokname = -1;
    tokstr[0] = 0;
    if (c == 0) { tok = T_EOF; return; }
    if (c == '\n' || c == ';') {
        spos++;
        if (c == '\n' && brdepth > 0 && !nl_sep) {
            next_tok();
            return;
        }
        tok = T_SEP;
        return;
    }
    if (is_digit2(c) ||
        (c == '.' && is_digit2(peek_c2(1)))) {
        int v, base, frac;
        v = 0;
        base = 10;
        frac = 0;
        if (c == '0' && (peek_c2(1) == 'x' ||
                         peek_c2(1) == 'X')) {
            base = 16;
            spos += 2;
        } else if (c == '0' && (peek_c2(1) == 'b' ||
                                peek_c2(1) == 'B')) {
            base = 2;
            spos += 2;
        } else if (c == '0' && (peek_c2(1) == 'o' ||
                                peek_c2(1) == 'O')) {
            base = 8;
            spos += 2;
        }
        while (peek_c2(0)) {
            int d;
            c = peek_c2(0);
            if (c == '_') { spos++; continue; }
            if (is_digit2(c)) d = c - '0';
            else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
            else break;
            if (d >= base) break;
            v = v * base + d;
            spos++;
        }
        /* float literal: truncated (no float cell) */
        if (base == 10 && peek_c2(0) == '.' &&
            is_digit2(peek_c2(1))) {
            spos++;
            while (is_digit2(peek_c2(0))) spos++;
            frac = 1;
        }
        if (base == 10 &&
            (peek_c2(0) == 'e' || peek_c2(0) == 'E') &&
            (is_digit2(peek_c2(1)) ||
             ((peek_c2(1) == '-' || peek_c2(1) == '+') &&
              is_digit2(peek_c2(2))))) {
            int e, neg;
            spos++;
            neg = 0;
            if (peek_c2(0) == '-') { neg = 1; spos++; }
            else if (peek_c2(0) == '+') spos++;
            e = 0;
            while (is_digit2(peek_c2(0))) {
                e = e * 10 + peek_c2(0) - '0';
                spos++;
            }
            if (!neg)
                while (e > 0) { v = v * 10; e--; }
            else
                while (e > 0) { v = v / 10; e--; }
            frac = 1;
        }
        (void)frac;
        tok = T_INT;
        tokval = v;
        return;
    }
    if (c == '"') {
        int triple;
        triple = peek_c2(1) == '"' && peek_c2(2) == '"';
        spos += triple ? 3 : 1;
        i = 0;
        for (;;) {
            c = peek_c2(0);
            if (c == 0) break;
            if (triple && c == '"' && peek_c2(1) == '"' &&
                peek_c2(2) == '"') {
                spos += 3;
                break;
            }
            if (!triple && c == '"') { spos++; break; }
            if (!triple && c == '\n') break;
            if (c == '\\' && peek_c2(1)) {
                if (i < 188) {
                    tokstr[i] = c;
                    tokstr[i + 1] = peek_c2(1);
                    i += 2;
                }
                spos += 2;
                continue;
            }
            if (i < 29) tokstr[i++] = c;
            spos++;
        }
        tokstr[i] = 0;
        tok = T_STR;
        return;
    }
    if (c == '\'') {
        /* char literal 'a' (a 1-char String here) */
        if (peek_c2(1) && peek_c2(2) == '\'') {
            tokstr[0] = peek_c2(1);
            tokstr[1] = 0;
            spos += 3;
            tok = T_STR;
            return;
        }
        if (peek_c2(1) == '\\' && peek_c2(3) == '\'') {
            tokstr[0] = '\\';
            tokstr[1] = peek_c2(2);
            tokstr[2] = 0;
            spos += 4;
            tok = T_STR;
            return;
        }
        spos++;
        tok = '\'';
        return;
    }
    if (c == ':' && is_alpha2(peek_c2(1))) {
        char buf[40];
        spos++;
        i = 0;
        while (is_alpha2(peek_c2(0)) || is_digit2(peek_c2(0))) {
            if (i < 38) buf[i++] = peek_c2(0);
            spos++;
        }
        buf[i] = 0;
        tokname = intern(buf);
        tok = T_SYMLIT;
        return;
    }
    if (is_alpha2(c)) {
        char buf[40];
        i = 0;
        while (is_alpha2(peek_c2(0)) || is_digit2(peek_c2(0))) {
            if (i < 38) buf[i++] = peek_c2(0);
            spos++;
        }
        if (peek_c2(0) == '!' || peek_c2(0) == '?') {
            if (i < 38) buf[i++] = peek_c2(0);
            spos++;
        }
        buf[i] = 0;
        tokname = intern(buf);
        tok = T_ID;
        return;
    }
    c2 = peek_c2(1);
    spos++;
    if (c == '(' || c == '[' || c == '{') brdepth++;
    if (c == ')' || c == ']' || c == '}') {
        if (brdepth > 0) brdepth--;
    }
    if (c == '=' && c2 == '=') {
        spos++;
        if (peek_c2(0) == '=') { spos++; tok = T_EGAL; }
        else tok = T_EQEQ;
        return;
    }
    if (c == '!' && c2 == '=') {
        spos++;
        if (peek_c2(0) == '=') { spos++; tok = T_NEGAL; }
        else tok = T_NEQ;
        return;
    }
    if (c == '<' && c2 == '=') { spos++; tok = T_LE; return; }
    if (c == '>' && c2 == '=') { spos++; tok = T_GE; return; }
    if (c == '&' && c2 == '&') { spos++; tok = T_ANDAND; return; }
    if (c == '|' && c2 == '|') { spos++; tok = T_OROR; return; }
    if (c == '|' && c2 == '>') { spos++; tok = T_PIPE; return; }
    if (c == '+' && c2 == '=') { spos++; tok = T_PLUSEQ; return; }
    if (c == '-' && c2 == '=') { spos++; tok = T_MINUSEQ; return; }
    if (c == '*' && c2 == '=') { spos++; tok = T_MULEQ; return; }
    if (c == '/' && c2 == '=') { spos++; tok = T_DIVEQ; return; }
    if (c == '%' && c2 == '=') { spos++; tok = T_MODEQ; return; }
    if (c == '^' && c2 == '=') { spos++; tok = T_POWEQ; return; }
    if (c == '-' && c2 == '>') { spos++; tok = T_ARROW; return; }
    if (c == '=' && c2 == '>') { spos++; tok = T_PAIR; return; }
    if (c == ':' && c2 == ':') { spos++; tok = T_DCOLON; return; }
    if (c == '<' && c2 == ':') { spos++; tok = T_SUBTYPE; return; }
    if (c == '>' && c2 == ':') { spos++; tok = T_SUPERTYPE; return; }
    if (c == '<' && c2 == '<') { spos++; tok = T_SHL; return; }
    if (c == '>' && c2 == '>') { spos++; tok = T_SHR; return; }
    if (c == '/' && c2 == '/') { spos++; tok = T_IDIV; return; }
    if (c == '.') {
        if (c2 == '.' && peek_c2(1) == '.') {
            spos += 2;
            tok = T_ELLIPSIS;
            return;
        }
        if (c2 == '+') { spos++; tok = T_BPLUS; return; }
        if (c2 == '-') { spos++; tok = T_BMINUS; return; }
        if (c2 == '*') { spos++; tok = T_BMUL; return; }
        if (c2 == '/') { spos++; tok = T_BDIV; return; }
        if (c2 == '%') { spos++; tok = T_BMOD; return; }
        if (c2 == '^') { spos++; tok = T_BPOW; return; }
        if (c2 == '=' && peek_c2(1) == '=') {
            spos += 2; tok = T_BEQ; return;
        }
        if (c2 == '!' && peek_c2(1) == '=') {
            spos += 2; tok = T_BNE; return;
        }
        if (c2 == '<' && peek_c2(1) == '=') {
            spos += 2; tok = T_BLE; return;
        }
        if (c2 == '>' && peek_c2(1) == '=') {
            spos += 2; tok = T_BGE; return;
        }
        if (c2 == '<') { spos++; tok = T_BLT; return; }
        if (c2 == '>') { spos++; tok = T_BGT; return; }
    }
    tok = c;
}
