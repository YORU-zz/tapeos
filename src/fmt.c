/* fmt.c - FMT: source formatter for C and
 * SmallC (see docs/programs/fmt.md).  Written
 * in C for CC, in the M4/LINT line of language
 * tools; stdio is not linked, CFIO entries are
 * called directly through toolio.
 *
 * Token level, no full parse: brace depth sets
 * the indent, { } and statement ; end lines,
 * blank lines collapse to one, runs of blanks
 * collapse to one space, and a space is forced
 * after ',' and ';' inside parentheses and
 * before '(' after if/while/for/switch/sizeof.
 * Other spacing presence is preserved, so
 * pointer style (char *p / char* p) and
 * operator spacing stay as written.  Strings,
 * char literals, comments and preprocessor
 * lines pass through unchanged.  Formatting
 * is idempotent.
 *
 * Usage (82 argument convention; argument form
 * runs to completion, no interactive input):
 *   FMT [-V] [-s] [-2|-4|-8] FILE...
 *   FMT -            (stdin, line-cooked)
 * -s selects SmallC: the layout rules are the
 * same as C, the option exists so pipelines
 * can state the language (LINT -s symmetry).
 * Formatted source is the data: stdout carries
 * nothing else.  Exit 0 ok, 2 usage or
 * unreadable file. */
#include "toolio.h"
#include "string.h"

static int width;       /* indent step */
static int depth;       /* brace depth */
static int paren;       /* paren depth */
static int bol;         /* at line start */
static int pending_nl;  /* newline before next */
static int pending_blank;
static int after_close; /* just emitted } */
static int prev_kind;   /* 0 none 1 ident 2 other */
static char prev_word[16];

static int is_name1(int c)
{
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') || c == '_';
}

static int is_name(int c)
{
    return is_name1(c) || (c >= '0' && c <= '9');
}

static void newline(void)
{
    tio_putc('\r');
    tio_putc('\n');
    bol = 1;
}

static void indent(void)
{
    int i;
    int n;
    n = depth * width;
    for (i = 0; i < n; i++)
        tio_putc(' ');
    bol = 0;
}

/* begin a token: settle pending line breaks and
 * indentation.  kind: 1 ident/number/string,
 * 2 punctuation, 3 comment.  word is the ident
 * text when kind is 1 and it is a name. */
static void begin_tok(int kind, char *word,
                      int had_space, int first)
{
    if (after_close) {
        after_close = 0;
        if (first == ';' || first == ',' ||
            first == ')' || first == ']' ||
            (word != 0 &&
             (strcmp(word, "else") == 0 ||
              strcmp(word, "while") == 0))) {
            if (first != ';' && first != ',' &&
                first != ')' && first != ']')
                tio_putc(' ');
            bol = 0;
            pending_nl = 0;
            pending_blank = 0;
            return;
        }
        pending_nl = 1;
    }
    if (pending_nl) {
        if (!bol)
            newline();
        if (pending_blank)
            newline();
        pending_nl = 0;
        pending_blank = 0;
    }
    if (bol) {
        if (first == '}')
            depth = depth > 0 ? depth - 1 : 0;
        indent();
        return;
    }
    if (first == ';' || first == ',' ||
        first == ')' || first == ']')
        return;
    if (prev_kind == 1 && first == '(' &&
        strcmp(prev_word, "if") != 0 &&
        strcmp(prev_word, "while") != 0 &&
        strcmp(prev_word, "for") != 0 &&
        strcmp(prev_word, "switch") != 0 &&
        strcmp(prev_word, "sizeof") != 0 &&
        strcmp(prev_word, "return") != 0)
        return;
    if (first == '{' || prev_kind == 3 ||
        (first == '(' && prev_kind == 1 &&
         (strcmp(prev_word, "if") == 0 ||
          strcmp(prev_word, "while") == 0 ||
          strcmp(prev_word, "for") == 0 ||
          strcmp(prev_word, "switch") == 0 ||
          strcmp(prev_word, "sizeof") == 0 ||
          strcmp(prev_word, "return") == 0)) ||
        had_space || kind == 3)
        tio_putc(' ');
}

static void end_tok(int kind, char *word)
{
    prev_kind = kind;
    if (word != 0) {
        strncpy(prev_word, word, 15);
        prev_word[15] = 0;
    } else
        prev_word[0] = 0;
}

static void fmt_buf(void)
{
    int c;
    int had_space;
    int newlines;
    int line_bol;
    depth = 0;
    paren = 0;
    bol = 1;
    pending_nl = 0;
    pending_blank = 0;
    after_close = 0;
    prev_kind = 0;
    prev_word[0] = 0;
    had_space = 0;
    newlines = 0;
    line_bol = 1;
    while ((c = tio_sgetc()) >= 0) {
        if (c == '\n') {
            newlines++;
            had_space = 1;
            line_bol = 1;
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r') {
            had_space = 1;
            continue;
        }
        if (newlines >= 2 && prev_kind != 0 &&
            !after_close)
            pending_blank = 1;
        if (newlines >= 1 && prev_kind != 0 &&
            paren == 0 && !pending_nl &&
            !after_close) {
            /* a source line break outside parens
             * is kept, so declarations and calls
             * the author split stay split */
            pending_nl = 1;
        }
        newlines = 0;
        if (line_bol && c == '#') {
            /* preprocessor line: column 0,
             * verbatim except trailing blanks */
            char buf[256];
            int n;
            int d;
            n = 0;
            buf[n++] = '#';
            while ((d = tio_speek()) >= 0 &&
                   d != '\n') {
                tio_sgetc();
                if (n < 255)
                    buf[n++] = (char)d;
            }
            while (n > 1 &&
                   (buf[n - 1] == ' ' ||
                    buf[n - 1] == '\t' ||
                    buf[n - 1] == '\r'))
                n--;
            buf[n] = 0;
            if (!bol)
                newline();
            if (pending_blank)
                newline();
            pending_nl = 0;
            pending_blank = 0;
            after_close = 0;
            {
                int i;
                for (i = 0; buf[i] != 0; i++)
                    tio_putc(buf[i]);
            }
            newline();
            end_tok(2, 0);
            had_space = 0;
            line_bol = 0;
            continue;
        }
        line_bol = 0;
        if (c == '/' && tio_speek() == '*') {
            int d;
            begin_tok(3, 0, had_space, c);
            tio_putc('/');
            tio_putc('*');
            tio_sgetc();
            for (;;) {
                d = tio_sgetc();
                if (d < 0)
                    break;
                if (d == '\n') {
                    newline();
                    continue;
                }
                if (d == '\r')
                    continue;
                bol = 0;
                tio_putc(d);
                if (d == '*' &&
                    tio_speek() == '/') {
                    tio_putc('/');
                    tio_sgetc();
                    break;
                }
            }
            end_tok(3, 0);
            had_space = 0;
            continue;
        }
        if (c == '/' && tio_speek() == '/') {
            int d;
            begin_tok(3, 0, had_space, c);
            tio_putc('/');
            tio_putc('/');
            tio_sgetc();
            while ((d = tio_speek()) >= 0 &&
                   d != '\n') {
                tio_sgetc();
                if (d != '\r')
                    tio_putc(d);
            }
            end_tok(3, 0);
            pending_nl = 1;
            had_space = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            int q;
            int d;
            q = c;
            begin_tok(1, 0, had_space, c);
            tio_putc(c);
            for (;;) {
                d = tio_speek();
                if (d < 0 || d == '\n')
                    break;
                tio_sgetc();
                tio_putc(d);
                if (d == '\\' &&
                    tio_speek() >= 0 &&
                    tio_speek() != '\n')
                    tio_putc(tio_sgetc());
                else if (d == q)
                    break;
            }
            end_tok(1, 0);
            had_space = 0;
            continue;
        }
        if (is_name1(c) ||
            (c >= '0' && c <= '9')) {
            char word[32];
            int n;
            int d;
            n = 0;
            word[n++] = (char)c;
            while (n < 31 &&
                   (is_name(tio_speek()) ||
                    tio_speek() == '.')) {
                d = tio_sgetc();
                word[n++] = (char)d;
            }
            word[n] = 0;
            begin_tok(1, word, had_space, c);
            {
                int i;
                for (i = 0; word[i] != 0; i++)
                    tio_putc(word[i]);
            }
            while (is_name(tio_speek()) ||
                   tio_speek() == '.')
                tio_putc(tio_sgetc());
            end_tok(1, word);
            had_space = 0;
            continue;
        }
        /* punctuation, with two-char operators */
        {
            char op[3];
            int p2;
            op[0] = (char)c;
            op[1] = 0;
            op[2] = 0;
            p2 = tio_speek();
            if ((c == '=' || c == '!' ||
                 c == '<' || c == '>') &&
                p2 == '=' ||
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
                op[1] = (char)tio_sgetc();
            }
            begin_tok(2, 0, had_space, c);
            tio_putc(op[0]);
            if (op[1] != 0)
                tio_putc(op[1]);
            end_tok(2, 0);
            had_space = 0;
            if (c == '(')
                paren++;
            else if (c == ')')
                paren = paren > 0 ? paren - 1 : 0;
            else if (c == '{') {
                depth++;
                pending_nl = 1;
                pending_blank = 0;
            } else if (c == '}') {
                after_close = 1;
            } else if (c == ';') {
                if (paren == 0)
                    pending_nl = 1;
                else
                    had_space = 1;
            } else if (c == ',') {
                had_space = 1;
            }
            continue;
        }
    }
    if (!bol)
        newline();
}

static int fmt_file(char *name)
{
    if (!tio_stream_open(name))
        return 2;
    fmt_buf();
    tio_stream_close();
    return 0;
}

int main(int argc, char **argv)
{
    int i;
    int err;
    int files;
    width = 4;
    err = 0;
    files = 0;
    for (i = 0; i < argc; i++) {
        if (files == 0 &&
            (strcmp(argv[i], "-V") == 0 ||
             strcmp(argv[i], "--version") == 0)) {
            tio_printf("FMT 1.0\r\n");
            return 0;
        }
        if (files == 0 &&
            (strcmp(argv[i], "-s") == 0 ||
             strcmp(argv[i], "--smallc") == 0))
            continue;
        if (files == 0 &&
            strcmp(argv[i], "-2") == 0) {
            width = 2;
            continue;
        }
        if (files == 0 &&
            strcmp(argv[i], "-4") == 0) {
            width = 4;
            continue;
        }
        if (files == 0 &&
            strcmp(argv[i], "-8") == 0) {
            width = 8;
            continue;
        }
        if (files == 0 &&
            strcmp(argv[i], "--") == 0) {
            files = 1;
            continue;
        }
        files = 1;
        if (fmt_file(argv[i]) != 0)
            err = 2;
    }
    if (files == 0) {
        tio_printf(
            "USAGE: FMT [-V] [-s] [-2|-4|-8] "
            "FILE...\r\n");
        return 2;
    }
    return err;
}
