/* prof2.c - PROF static profile (see prof.h). */
#include "prof.h"

struct Func funcs[MAXFUNC];
int nfunc;




static int is_name1(int c)
{
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') || c == '_';
}

static int is_name(int c)
{
    return is_name1(c) || (c >= '0' && c <= '9');
}

static int is_keyword(char *s)
{
    static char *kw[] = {
        "if", "while", "for", "switch", "return",
        "sizeof", "do", "else", "case", "default",
        "break", "continue", "goto", "typedef",
        "struct", "union", "enum", "static",
        "extern", "const", "volatile", "register",
        "auto", "void", "char", "short", "int",
        "long", "float", "double", "signed",
        "unsigned", 0
    };
    int i;
    for (i = 0; kw[i] != 0; i++)
        if (strcmp(kw[i], s) == 0)
            return 1;
    return 0;
}

void static_file(char *name)
{
    int c;
    int depth;
    int cur;
    int curdepth;
    int startline;
    int line;
    char prevident[32];
    char pendname[32];
    int penddepth;
    int paren;
    int pendparen;
    if (!tio_stream_open(name))
        return;
    depth = 0;
    cur = -1;
    curdepth = 0;
    line = 1;
    startline = 1;
    paren = 0;
    pendname[0] = 0;
    penddepth = -1;
    pendparen = -1;
    prevident[0] = 0;
    while ((c = tio_sgetc()) >= 0) {
        if (c == '\n') {
            line++;
            continue;
        }
        if (c == '/' && tio_speek() == '*') {
            int d;
            tio_sgetc();
            for (;;) {
                d = tio_sgetc();
                if (d < 0)
                    break;
                if (d == '*' && tio_speek() == '/') {
                    tio_sgetc();
                    break;
                }
                if (d == '\n')
                    line++;
            }
            continue;
        }
        if (c == '/' && tio_speek() == '/') {
            while (tio_speek() >= 0 &&
                   tio_speek() != '\n')
                tio_sgetc();
            continue;
        }
        if (c == '"' || c == '\'') {
            int q;
            int d;
            q = c;
            for (;;) {
                d = tio_speek();
                if (d < 0 || d == q || d == '\n')
                    break;
                tio_sgetc();
                if (d == '\\' && tio_speek() >= 0)
                    tio_sgetc();
            }
            if (d == q)
                tio_sgetc();
            prevident[0] = 0;
            continue;
        }
        if (is_name1(c)) {
            char ident[32];
            int m;
            m = 0;
            ident[m++] = (char)c;
            while (is_name(tio_speek())) {
                int d;
                d = tio_sgetc();
                if (m < 31)
                    ident[m++] = (char)d;
            }
            ident[m] = 0;
            if (cur >= 0 &&
                (strcmp(ident, "if") == 0 ||
                 strcmp(ident, "for") == 0 ||
                 strcmp(ident, "while") == 0 ||
                 strcmp(ident, "case") == 0))
                funcs[cur].branches++;
            strncpy(prevident, ident, 31);
            continue;
        }
        if (c == '(') {
            paren++;
            if (prevident[0] != 0 &&
                !is_keyword(prevident)) {
                if (depth == 0 && cur < 0) {
                    strncpy(pendname, prevident,
                            31);
                    penddepth = depth;
                    pendparen = paren;
                } else if (cur >= 0)
                    funcs[cur].calls++;
            }
        } else if (c == ')') {
            paren--;
        } else if (c == '{') {
            if (pendname[0] != 0 &&
                penddepth == 0 && depth == 0 &&
                paren == pendparen - 1 &&
                nfunc < MAXFUNC) {
                cur = nfunc++;
                strncpy(funcs[cur].name, pendname, 15);
                funcs[cur].name[15] = 0;
                funcs[cur].lines = 0;
                funcs[cur].branches = 0;
                funcs[cur].calls = 0;
                curdepth = depth + 1;
                startline = line;
                pendname[0] = 0;
            }
            depth++;
        } else if (c == '}') {
            depth--;
            if (cur >= 0 && depth < curdepth) {
                funcs[cur].lines =
                    line - startline + 1;
                cur = -1;
            }
        } else if (c == ';') {
            if (depth == 0)
                pendname[0] = 0;
        } else if (c == '?' && cur >= 0) {
            funcs[cur].branches++;
        } else if ((c == '&' || c == '|') &&
                   tio_speek() == c && cur >= 0) {
            funcs[cur].branches++;
            tio_sgetc();
        }
        if (c != '(')
            prevident[0] = 0;
    }
    tio_stream_close();
}

void static_report(void)
{
    int i;
    int j;
    for (i = 0; i < nfunc; i++)
        for (j = i + 1; j < nfunc; j++)
            if (funcs[j].branches >
                funcs[i].branches) {
                struct Func t;
                t = funcs[i];
                funcs[i] = funcs[j];
                funcs[j] = t;
            }
    tio_printf("LINES BRANCH CALLS NAME\r\n");
    for (i = 0; i < nfunc; i++)
        tio_printf("%5d %6d %5d %s\r\n",
               funcs[i].lines, funcs[i].branches,
               funcs[i].calls, funcs[i].name);
}

