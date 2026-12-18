/* tash4.c - TASH tokenizer */
#include "tash.h"
int tokenize(char *src)
{
    char *p;
    int depth;
    ntok = 0;
    tokp = 0;
    p = preprocess_heredoc(src);
    while (*p) {
        char *start;
        int c;
        c = *p & 255;
        if (c == ' ' || c == '\t' || c == '\r') {
            p++;
            continue;
        }
        if (c == '#') {
            while (*p && *p != '\n')
                p++;
            continue;
        }
        if (c == '\\' && p[1] == '\n') {
            p += 2;
            continue;
        }
        if (c == '\n') {
            add_tok(TK_NL, p, 1);
            p++;
            continue;
        }
        if (c == ';' && p[1] == ';') {
            add_tok(TK_DSEMI, p, 2);
            p += 2;
            continue;
        }
        if (c == ';') {
            add_tok(TK_SEMI, p, 1);
            p++;
            continue;
        }
        if (c == '&' && p[1] == '&') {
            add_tok(TK_AND, p, 2);
            p += 2;
            continue;
        }
        if (c == '&') {
            add_tok(TK_AMP, p, 1);
            p++;
            continue;
        }
        if (c == '|' && p[1] == '|') {
            add_tok(TK_OR, p, 2);
            p += 2;
            continue;
        }
        if (c == '|') {
            add_tok(TK_PIPE, p, 1);
            p++;
            continue;
        }
        if (c == '(') {
            add_tok(TK_LP, p, 1);
            p++;
            continue;
        }
        if (c == ')') {
            add_tok(TK_RP, p, 1);
            p++;
            continue;
        }
        if (c == '>' && p[1] == '>') {
            add_tok(TK_APP, p, 2);
            p += 2;
            continue;
        }
        if (c == '>') {
            add_tok(TK_GT, p, 1);
            p++;
            continue;
        }
        if (c == '<' && p[1] == '<' &&
            p[2] == 1) {
            add_tok(TK_HEREDOC, p, 4);
            p += 4;
            continue;
        }
        if (c == '<') {
            add_tok(TK_LT, p, 1);
            p++;
            continue;
        }
        /* word */
        start = p;
        depth = 0;
        while (*p) {
            c = *p & 255;
            if (depth == 0 &&
                (c == ' ' || c == '\t' || c == '\n' ||
                 c == ';' || c == '&' || c == '|' ||
                 c == '<' || c == '>' || c == '\r'))
                break;
            if (c == '(' && depth == 0 &&
                p > start && p[-1] == '$') {
                depth++;
                p++;
                continue;
            }
            if (c == '(' && depth > 0) {
                depth++;
                p++;
                continue;
            }
            if (c == ')' && depth > 0) {
                depth--;
                p++;
                continue;
            }
            if ((c == '(' || c == ')') && depth == 0)
                break;
            if (c == '\'') {
                p++;
                while (*p && *p != '\'')
                    p++;
                if (*p)
                    p++;
                continue;
            }
            if (c == '"') {
                p++;
                while (*p && *p != '"') {
                    if (*p == '\\' && p[1])
                        p++;
                    p++;
                }
                if (*p)
                    p++;
                continue;
            }
            if (c == '`') {
                p++;
                while (*p && *p != '`')
                    p++;
                if (*p)
                    p++;
                continue;
            }
            if (c == '\\' && p[1]) {
                p += 2;
                continue;
            }
            p++;
        }
        if (p == start) {
            p++;
            continue;
        }
        /* standalone { } are brace tokens */
        if (p - start == 1 && start[0] == '{')
            add_tok(TK_LB, start, 1);
        else if (p - start == 1 && start[0] == '}')
            add_tok(TK_RB, start, 1);
        else
            add_tok(TK_WORD, start, p - start);
    }
    return ntok;
}

