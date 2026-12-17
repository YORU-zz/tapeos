#include "tperl.h"
int op_prec(char *op, int *oplen)
{
    char *q;
    skip();
    q = p;
    *oplen = 0;
    if (q[0] == 'o' && q[1] == 'r' &&
        !isalnum_(q[2])) {
        *op = 'o'; *oplen = 2; return 1;
    }
    if (sncmp(q, "xor", 3) == 0 &&
        !isalnum_(q[3])) {
        *op = 'o'; *oplen = 3; return 1;
    }
    if (sncmp(q, "and", 3) == 0 &&
        !isalnum_(q[3])) {
        *op = 'a'; *oplen = 3; return 2;
    }
    if (q[0] == '.' && q[1] == '.') {
        *op = 'D';
        *oplen = q[2] == '.' ? 3 : 2;
        return 6;
    }
    if (q[0] == '|' && q[1] == '|' && q[2] != '=') {
        *op = 'O'; *oplen = 2; return 7;
    }
    if (q[0] == '/' && q[1] == '/' && q[2] != '=') {
        *op = 'F'; *oplen = 2; return 7;
    }
    if (q[0] == '&' && q[1] == '&' && q[2] != '=') {
        *op = 'A'; *oplen = 2; return 8;
    }
    if (q[0] == '|' || q[0] == '^') {
        *op = q[0]; *oplen = 1; return 9;
    }
    if (q[0] == '&') {
        *op = '&'; *oplen = 1; return 10;
    }
    if (sncmp(q, "<=>", 3) == 0) {
        *op = 'C'; *oplen = 3; return 11;
    }
    if (q[0] == '=' && q[1] == '=') {
        *op = 'E'; *oplen = 2; return 11;
    }
    if (q[0] == '!' && q[1] == '=') {
        *op = 'N'; *oplen = 2; return 11;
    }
    if (q[0] == '=' && q[1] == '~') {
        *op = 'M'; *oplen = 2; return 11;
    }
    if (q[0] == '!' && q[1] == '~') {
        *op = 'm'; *oplen = 2; return 11;
    }
    if (sncmp(q, "eq", 2) == 0 &&
        !isalnum_(q[2])) {
        *op = 'e'; *oplen = 2; return 11;
    }
    if (sncmp(q, "ne", 2) == 0 &&
        !isalnum_(q[2])) {
        *op = 'n'; *oplen = 2; return 11;
    }
    if (sncmp(q, "cmp", 3) == 0 &&
        !isalnum_(q[3])) {
        *op = 'c'; *oplen = 3; return 11;
    }
    if (q[0] == '<' && q[1] == '<') {
        *op = 'L'; *oplen = 2; return 13;
    }
    if (q[0] == '>' && q[1] == '>') {
        *op = 'R'; *oplen = 2; return 13;
    }
    if (q[0] == '<' && q[1] == '=') {
        *op = 'l'; *oplen = 2; return 12;
    }
    if (q[0] == '>' && q[1] == '=') {
        *op = 'g'; *oplen = 2; return 12;
    }
    if (q[0] == '<' || q[0] == '>') {
        *op = q[0]; *oplen = 1; return 12;
    }
    if (sncmp(q, "lt", 2) == 0 &&
        !isalnum_(q[2])) {
        *op = '1'; *oplen = 2; return 12;
    }
    if (sncmp(q, "gt", 2) == 0 &&
        !isalnum_(q[2])) {
        *op = '2'; *oplen = 2; return 12;
    }
    if (sncmp(q, "le", 2) == 0 &&
        !isalnum_(q[2])) {
        *op = '3'; *oplen = 2; return 12;
    }
    if (sncmp(q, "ge", 2) == 0 &&
        !isalnum_(q[2])) {
        *op = '4'; *oplen = 2; return 12;
    }
    if ((q[0] == '+' || q[0] == '-' ||
         q[0] == '.') && q[1] != '=') {
        *op = q[0]; *oplen = 1; return 14;
    }
    if (q[0] == '*' && q[1] == '*' &&
        q[2] != '=') {
        *op = 'P'; *oplen = 2; return 17;
    }
    if ((q[0] == '*' || q[0] == '/' ||
         q[0] == '%') && q[1] != '=') {
        *op = q[0]; *oplen = 1; return 15;
    }
    if (q[0] == 'x' && !isalnum_(q[1]) && q[1] != '=') {
        *op = 'x'; *oplen = 1; return 15;
    }
    return 0;
}

void skip_bin(int minprec)
{
    int depth = 0;
    for (;;) {
        char op;
        int oplen, prec;
        skip();
        if (!*p) return;
        if (depth == 0) {
            if (*p == ';' || *p == ',' ||
                *p == ')' || *p == ']' ||
                *p == '}' || *p == '?' ||
                *p == ':')
                return;
            prec = op_prec(&op, &oplen);
            if (prec && prec < minprec) return;
            if (prec) { p += oplen; continue; }
            if (*p == '=') return;
        }
        if (*p == '\'' || *p == '"' ||
            *p == '`') {
            int len;
            char *s;
            int c = *p++;
            s = read_delimited(c, &len);
            hfree(s);
            continue;
        }
        if (*p == '(' || *p == '[' ||
            *p == '{') depth++;
        else if (*p == ')' || *p == ']' ||
                 *p == '}') depth--;
        p++;
    }
}

