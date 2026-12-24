/* lint2.c - LINT scanner (see lint.h).  The
 * scan is streaming (toolio peek reader), so
 * source size is not bounded by memory. */
#include "lint.h"

/* library names a call may use undeclared: the
 * clib surface a TapeOS C program normally sees */
char *known[] = {
    "printf", "fprintf", "sprintf", "snprintf",
    "vprintf", "vfprintf", "vsprintf", "puts",
    "putchar", "getchar", "fgets", "fputs",
    "fgetc", "fputc", "fopen", "fclose", "fread", "fload",
    "fwrite", "fseek", "ftell", "rewind", "remove",
    "rename", "perror", "malloc", "calloc",
    "realloc", "free", "exit", "abort", "atoi",
    "atol", "atof", "abs", "labs", "rand", "srand",
    "strlen", "strcpy", "strncpy", "strcat",
    "strncat", "strcmp", "strncmp", "strchr",
    "strrchr", "strstr", "strtok", "memcpy",
    "memmove", "memset", "memcmp", "memchr",
    "isalpha", "isdigit", "isspace", "isupper",
    "islower", "toupper", "tolower", "gets",
    "setjmp", "longjmp", "signal", "raise",
    "sscanf", "scanf", "fscanf",
    "time", "clock", "sin", "cos", "tan", "sqrt",
    "exp", "log", "pow", "fabs", "floor", "ceil",
    "main", 0
};

/* SmallC tables as space-separated strings,
 * not char* arrays: a second/third pointer
 * array in one TU does not survive CC
 * relocation on the machine (xmil-measured:
 * known[] worked, known_smallc[] matched
 * nothing), a single string does. */
static char known_smallc_s[] = "printf puts putchar getchar gets fgets fputs input locate cls inkey stick vsync peek poke rd wr signal raise fsave fread fload fopen fclose fgetc fputc fflush scmeval scmcall scmerr scmbind main";
static char smallc_bad_s[] = "typedef enum float double long short signed unsigned goto switch case default static extern const volatile register auto";

static int word_in(char *tab, char *name)
{
    int i;
    int j;
    i = 0;
    while (tab[i] != 0) {
        j = 0;
        while (name[j] != 0 &&
               tab[i + j] == name[j])
            j++;
        if (name[j] == 0 &&
            (tab[i + j] == 0 ||
             tab[i + j] == ' '))
            return 1;
        while (tab[i] != 0 && tab[i] != ' ')
            i++;
        if (tab[i] == ' ')
            i++;
    }
    return 0;
}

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
            char word[16];
            int n;
            n = 0;
            while (tio_speek() == ' ' ||
                   tio_speek() == '\t') {
                tio_sgetc();
                linelen++;
                total++;
            }
            while (is_name(tio_speek())) {
                int d;
                d = tio_sgetc();
                linelen++;
                total++;
                if (n < 15)
                    word[n++] = (char)d;
            }
            word[n] = 0;
            if (smallc &&
                strcmp(word, "define") == 0) {
                static int nmacro;
                nmacro++;
                if (nmacro == 17)
                    diag(line, "W-SMALLC",
                         "over 16 macros (SCC"
                         " limit)", 0);
            }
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
            int len;
            n = 0;
            len = 1;
            ident[n++] = (char)c;
            while (is_name(tio_speek())) {
                int d;
                d = tio_sgetc();
                linelen++;
                total++;
                lastc = d;
                len++;
                if (n < 31)
                    ident[n++] = (char)d;
            }
            ident[n] = 0;
            if (smallc &&
                word_in(smallc_bad_s, ident))
                diag(line, "W-SMALLC",
                     "not in SmallC:", ident);
            if (smallc && len > 15)
                diag(line, "W-SMALLC",
                     "identifier over 15 chars",
                     ident);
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
            !(smallc
                  ? word_in(known_smallc_s,
                            f->name)
                  : in_list(known, f->name)))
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
