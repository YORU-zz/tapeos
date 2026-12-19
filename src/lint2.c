/* lint2.c - LINT scanner (see lint.h).  The
 * scan is streaming (toolio peek reader), so
 * source size is not bounded by memory. */
#include "lint.h"

void lint_buf(void)
{
    int line;
    int linelen;
    int bol;
    int c;
    int lastc;
    long total;
    char ident[32];
    char prevident[32];
    char typecand[32];
    line = 1;
    linelen = 0;
    bol = 1;
    lastc = '\n';
    total = 0;
    nframe = 0;
    nbrk = 0;
    curfunc = -1;
    bracedepth = 0;
    have_await = 0;
    prevident[0] = 0;
    typecand[0] = 0;
    while ((c = tio_sgetc()) >= 0) {
        total++;
        lastc = c;
        if (c == '\n') {
            if (linelen > 127)
                diag(line, "W-LONGLINE",
                     "line over 127 chars", 0);
            line++;
            linelen = 0;
            bol = 1;
            continue;
        }
        linelen++;
        if (c == ' ' || c == '\t' || c == '\r')
            continue;
        if (bol && c == '#') {
            while (tio_speek() >= 0 &&
                   tio_speek() != '\n') {
                tio_sgetc();
                linelen++;
                total++;
            }
            continue;
        }
        bol = 0;
        if (c == '/' && tio_speek() == '*') {
            int start;
            int d;
            start = line;
            tio_sgetc();
            linelen++;
            total++;
            d = 0;
            for (;;) {
                d = tio_sgetc();
                if (d < 0)
                    break;
                total++;
                lastc = d;
                if (d == '*' && tio_speek() == '/') {
                    tio_sgetc();
                    linelen += 2;
                    total++;
                    lastc = '/';
                    break;
                }
                if (d == '/' && tio_speek() == '*')
                    diag(line, "W-NESTCOM",
                         "comment start inside "
                         "comment", 0);
                if (d == '\n') {
                    if (linelen > 127)
                        diag(line, "W-LONGLINE",
                             "line over 127 chars",
                             0);
                    line++;
                    linelen = 0;
                } else
                    linelen++;
            }
            if (d < 0)
                diag(start, "E-COMMENT",
                     "unterminated comment", 0);
            continue;
        }
        if (c == '/' && tio_speek() == '/') {
            while (tio_speek() >= 0 &&
                   tio_speek() != '\n') {
                tio_sgetc();
                linelen++;
                total++;
            }
            continue;
        }
        if (c == '"' || c == '\'') {
            int q;
            int start;
            int d;
            q = c;
            start = line;
            d = 0;
            for (;;) {
                d = tio_speek();
                if (d < 0 || d == q || d == '\n')
                    break;
                tio_sgetc();
                linelen++;
                total++;
                if (d == '\\' &&
                    tio_speek() >= 0 &&
                    tio_speek() != '\n') {
                    tio_sgetc();
                    linelen++;
                    total++;
                }
            }
            if (d == q) {
                tio_sgetc();
                linelen++;
                total++;
                lastc = q;
            } else
                diag(start, "E-STRING",
                     q == '"' ?
                     "unterminated string" :
                     "unterminated char literal",
                     0);
            resolve_await(0);
            prevident[0] = 0;
            typecand[0] = 0;
            continue;
        }
        if (is_name1(c)) {
            int n;
            n = 0;
            ident[n++] = (char)c;
            while (is_name(tio_speek())) {
                int d;
                d = tio_sgetc();
                linelen++;
                total++;
                lastc = d;
                if (n < 31)
                    ident[n++] = (char)d;
            }
            ident[n] = 0;
            if (have_await && await.depth == 0 &&
                bracedepth == 0 && curfunc < 0)
                await.oldstyle = 1;
            else
                resolve_await(0);
            if (strcmp(ident, "return") == 0 &&
                curfunc >= 0)
                funcs[curfunc].hasret = 1;
            if (prevident[0] != 0)
                strncpy(typecand, prevident, 31);
            strncpy(prevident, ident, 31);
            continue;
        }
        if (c >= '0' && c <= '9') {
            resolve_await(0);
            while (is_name(tio_speek()) ||
                   tio_speek() == '.') {
                lastc = tio_sgetc();
                linelen++;
                total++;
            }
            prevident[0] = 0;
            typecand[0] = 0;
            continue;
        }
        {
            int p2;
            p2 = tio_speek();
            if (((c == '=' || c == '!' ||
                  c == '<' || c == '>') &&
                 p2 == '=') ||
                (c == '&' && p2 == '&') ||
                (c == '|' && p2 == '|')) {
                int k;
                for (k = 0; k < nframe; k++)
                    if (frames[k].cond)
                        frames[k].compared = 1;
            }
            if ((c == '=' && p2 == '=') ||
                (c == '!' && p2 == '=') ||
                (c == '<' && p2 == '=') ||
                (c == '>' && p2 == '=') ||
                (c == '&' && p2 == '&') ||
                (c == '|' && p2 == '|') ||
                (c == '+' && p2 == '+') ||
                (c == '-' && p2 == '-') ||
                (c == '+' && p2 == '=') ||
                (c == '-' && p2 == '=') ||
                (c == '*' && p2 == '=') ||
                (c == '/' && p2 == '=') ||
                (c == '%' && p2 == '=') ||
                (c == '-' && p2 == '>') ||
                (c == '<' && p2 == '<') ||
                (c == '>' && p2 == '>')) {
                resolve_await(0);
                lastc = tio_sgetc();
                linelen++;
                total++;
                prevident[0] = 0;
                typecand[0] = 0;
                continue;
            }
        }
        if (c == '(') {
            resolve_await(0);
            bracket_push(c, line);
            if (nframe < MAXFRAME) {
                struct Frame *fr;
                fr = &frames[nframe++];
                fr->name[0] = 0;
                fr->type[0] = 0;
                fr->line = line;
                fr->depth = bracedepth;
                fr->cond = 0;
                fr->oldstyle = 0;
                fr->assignline = 0;
                fr->compared = 0;
                if (prevident[0] != 0 &&
                    !in_list(keywords, prevident)) {
                    strncpy(fr->name, prevident,
                            15);
                    fr->name[15] = 0;
                    strncpy(fr->type, typecand, 15);
                    fr->type[15] = 0;
                }
                if (strcmp(prevident, "if") == 0 ||
                    strcmp(prevident, "while") == 0)
                    fr->cond = 1;
            }
        } else if (c == ')') {
            bracket_pop(c, line);
            resolve_await(0);
            if (nframe > 0) {
                nframe--;
                if (frames[nframe].cond &&
                    frames[nframe].assignline != 0 &&
                    !frames[nframe].compared)
                    diag(frames[nframe].assignline,
                         "W-CONDASSIGN",
                         "assignment in condition",
                         0);
                await = frames[nframe];
                have_await = 1;
            }
        } else if (c == '{') {
            bracket_push(c, line);
            resolve_await('{');
            bracedepth++;
        } else if (c == '}') {
            resolve_await(0);
            bracket_pop(c, line);
            bracedepth--;
            if (curfunc >= 0 &&
                bracedepth < curdepth)
                finish_func();
        } else if (c == '[') {
            resolve_await(0);
            bracket_push(c, line);
        } else if (c == ']') {
            resolve_await(0);
            bracket_pop(c, line);
        } else if (c == ';') {
            if (have_await && await.oldstyle &&
                await.depth == 0)
                ;
            else
                resolve_await(';');
        } else if (c == '=') {
            int k;
            resolve_await(0);
            for (k = 0; k < nframe; k++)
                if (frames[k].cond &&
                    frames[k].assignline == 0)
                    frames[k].assignline = line;
        } else if (c == '*') {
            resolve_await(0);
            strncpy(typecand, prevident, 31);
            prevident[0] = 0;
            continue;
        } else {
            resolve_await(0);
        }
        prevident[0] = 0;
        typecand[0] = 0;
    }
    resolve_await(0);
    if (linelen > 127)
        diag(line, "W-LONGLINE",
             "line over 127 chars", 0);
    if (total > 0 && lastc != '\n')
        diag(line, "W-NONEWL",
             "no newline at end of file", 0);
    while (nbrk > 0) {
        nbrk--;
        diag(brk_line[nbrk], "E-BRACKET",
             "unclosed bracket", 0);
    }
    finish_func();
}

void lint_finish(void)
{
    int k;
    for (k = 0; k < nfunc; k++) {
        struct Func *f;
        f = &funcs[k];
        fname = f->file;
        if (f->called && !f->defined &&
            !f->declared &&
            !in_list(known, f->name))
            diag(f->callline, "W-UNDECL",
                 "call to undeclared", f->name);
        if (f->defined && !f->called &&
            strcmp(f->name, "main") != 0)
            diag(f->defline, "W-UNUSED",
                 "defined but never called",
                 f->name);
    }
}

int lint_file(char *name)
{
    fname = name;
    if (!tio_stream_open(name))
        return 2;
    lint_buf();
    tio_stream_close();
    return 0;
}
