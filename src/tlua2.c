/* tlua2.c - Tiny Lua lexer and expressions */
#include "tlua.h"

int is_keyword(char *name)
{
    return s_eq(name, "and") || s_eq(name, "break") ||
        s_eq(name, "do") || s_eq(name, "else") ||
        s_eq(name, "elseif") || s_eq(name, "end") ||
        s_eq(name, "false") || s_eq(name, "for") ||
        s_eq(name, "function") || s_eq(name, "goto") ||
        s_eq(name, "if") || s_eq(name, "in") ||
        s_eq(name, "local") || s_eq(name, "nil") ||
        s_eq(name, "not") || s_eq(name, "or") ||
        s_eq(name, "repeat") || s_eq(name, "return") ||
        s_eq(name, "then") || s_eq(name, "true") ||
        s_eq(name, "until") || s_eq(name, "while");
}
/* skip a string literal at ep (no evaluation);
 * used by the block scanner */
void skip_string_raw(void)
{
    int q;
    if (ep[0] == '[' && ep[1] == '[') {
        ep += 2;
        while (*ep && !(ep[0] == ']' && ep[1] == ']'))
            ep++;
        if (*ep)
            ep += 2;
        return;
    }
    q = *ep;
    ep++;
    while (*ep && *ep != q) {
        if (*ep == '\\' && ep[1])
            ep++;
        ep++;
    }
    if (*ep)
        ep++;
}
char *tl_parse_string(void)
{
    char buf[192];
    int i;
    int q;
    skip_ws();
    if (ep[0] == '[' && ep[1] == '[') {
        ep += 2;
        if (*ep == '\n')
            ep++;
        i = 0;
        while (*ep && !(ep[0] == ']' && ep[1] == ']')) {
            if (i < 190) {
                buf[i] = *ep;
                i++;
            }
            ep++;
        }
        if (*ep)
            ep += 2;
        buf[i] = 0;
        return pool_str(buf, i);
    }
    q = *ep;
    ep++;
    i = 0;
    while (*ep && *ep != q) {
        int c;
        c = *ep & 255;
        ep++;
        if (c == '\\' && *ep) {
            c = *ep & 255;
            ep++;
            if (c == 'n') c = '\n';
            else if (c == 't') c = '\t';
            else if (c == 'r') c = '\r';
            else if (c == 'a') c = 7;
            else if (c == 'b') c = 8;
            else if (c == 'f') c = 12;
            else if (c == 'v') c = 11;
            else if (c == '0') c = 0;
            /* \\ \" \' and others: literal */
        }
        if (i < 190) {
            buf[i] = c;
            i++;
        }
    }
    if (*ep == q)
        ep++;
    else
        seterr("unterminated string");
    buf[i] = 0;
    return pool_str(buf, i);
}
int tl_parse_number(void)
{
    char buf[32];
    int i;
    int ok;
    skip_ws();
    i = 0;
    if (ep[0] == '0' && (ep[1] == 'x' || ep[1] == 'X')) {
        while (is_name_char(*ep & 255) && i < 30) {
            buf[i] = *ep;
            i++;
            ep++;
        }
    } else {
        while (*ep >= '0' && *ep <= '9' && i < 30) {
            buf[i] = *ep;
            i++;
            ep++;
        }
        if (*ep == '.' && ep[1] >= '0' && ep[1] <= '9') {
            buf[i] = *ep;
            i++;
            ep++;
            while (*ep >= '0' && *ep <= '9' && i < 30) {
                buf[i] = *ep;
                i++;
                ep++;
            }
        }
        if (*ep == 'e' || *ep == 'E') {
            buf[i] = *ep;
            i++;
            ep++;
            if (*ep == '-' || *ep == '+') {
                buf[i] = *ep;
                i++;
                ep++;
            }
            while (*ep >= '0' && *ep <= '9' && i < 30) {
                buf[i] = *ep;
                i++;
                ep++;
            }
        }
    }
    buf[i] = 0;
    return parse_num_str(buf, &ok);
}
/* scan past one expression without evaluating
 * (short-circuit and/or right side) */
void skip_expr(void)
{
    int depth;
    int bdepth;
    char name[NAMELEN];
    depth = 0;
    bdepth = 0;
    for (;;) {
        skip_ws();
        if (!*ep)
            return;
        if (depth == 0 && bdepth == 0) {
            if (peek_kw("and") || peek_kw("or") ||
                peek_kw("then") || peek_kw("do") ||
                peek_kw("end") || peek_kw("else") ||
                peek_kw("elseif") || peek_kw("until"))
                return;
            if (*ep == ',' || *ep == ';' ||
                *ep == ')' || *ep == ']' ||
                *ep == '}')
                return;
        }
        if (*ep == '"' || *ep == '\'' ||
            (ep[0] == '[' && ep[1] == '[')) {
            skip_string_raw();
            continue;
        }
        if (*ep == '(' || *ep == '[' || *ep == '{') {
            depth++;
            ep++;
            continue;
        }
        if (*ep == ')' || *ep == ']' || *ep == '}') {
            depth--;
            ep++;
            continue;
        }
        if (is_name_start(*ep & 255)) {
            read_name(name);
            if (s_eq(name, "function") ||
                s_eq(name, "if") ||
                s_eq(name, "for") ||
                s_eq(name, "while") ||
                s_eq(name, "repeat"))
                bdepth++;
            else if (s_eq(name, "end") ||
                     s_eq(name, "until"))
                bdepth--;
            continue;
        }
        ep++;
    }
}
