/* m4.c - M4 macro processor (subset), main TU:
 * scanner, argument collection, builtins, CLI.
 * Helpers live in m4b.c; see src/m4.h for why
 * stdio is not linked and docs/programs/m4.md
 * for the language subset and limits.
 *
 * Model: the main input streams character by
 * character (CFIO file or GETLIN console).  A
 * macro expansion is built as a string and
 * rescanned recursively; include() reads the
 * whole file into the heap, closes it, then
 * rescans it; only one CFIO handle is ever open
 * (include closes and reopens the main input,
 * and -o output accumulates in GRAM).  Tokens do
 * not join across an expansion boundary.
 *
 * Filter silence: stdout carries data only.
 * Diagnostics go to the console (there is no
 * separate stderr channel, so under redirection
 * they land in the data; the exit code is the
 * reliable signal) and only for real errors.
 * NOTE: no adjacent-literal concatenation, and
 * locals only at function top (CC quirks, see
 * m4b.c header). */
#include "m4.h"

#define MAXDEPTH 24

int m4_err;
static int depth;
int cur_divert;
struct Buf divbuf[DIVN];
static int have_ofile;
static int out_len;     /* -o bytes in GRAM */
static char *ofile;
char qopen[9] = "`";
char qclose[9] = "'";
char copen[9] = "#";
char cclose[9] = "\n";
/* Only one CFIO handle is ever open: include()
 * closes the main input, reads the included
 * file, then reopens the main input and skips
 * back to the saved position (see m4f.c).  The
 * parallel-open workspace (2756 bytes per extra
 * handle) has no home: the CFIO seat tail is
 * CFIO's own DIRBUF/IDXBUF/SECBUF/FATBUF area
 * (0xBB00..), and the image must end below
 * 0x9000. */
/* capture stack for builtin argument expansion */
struct Buf *cap_top;
struct Src *main_src;
char *main_name;
int main_handle;
int m4_exit_flag;
int m4_exit_code;

/* ---------- console / error ---------- */

void con_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++)
        __cc_conout(s[i] & 255);
}

void m4_error(char *msg)
{
    con_s("M4: ");
    con_s(msg);
    con_s("\r\n");
    m4_err = 1;
}

void heap_fail(void)
{
    m4_error("no memory");
}

/* ---------- output ---------- */

void out_c(int c)
{
    if (cap_top) {
        buf_putc(cap_top, c);
        return;
    }
    if (cur_divert < 0)
        return;
    if (cur_divert > 0) {
        buf_putc(&divbuf[cur_divert], c);
        return;
    }
    if (have_ofile) {
        /* -o output accumulates in GRAM (the
         * CPP pf_write protocol), not the heap:
         * a heap buffer for the whole output
         * would starve expansions.  Cap 8192. */
        if (out_len < 8192)
            __cc_gram_put(out_len, c);
        out_len++;
        return;
    }
    __cc_conout(c & 255);
}

void out_n(char *s, int n)
{
    int i;
    for (i = 0; i < n; i++)
        out_c(s[i] & 255);
}

void out_s(char *s)
{
    out_n(s, m4_slen(s));
}

/* ---------- CFIO handle (only one open) ---- */

int file_open(char *name, int mode)
{
    return __cc_cfio_open(name, mode);
}

int file_getc(int h)
{
    int c;
    c = __cc_cfio_getc();
    return c < 0 ? -1 : (c & 255);
}

static int file_putc(int h, int c)
{
    return __cc_cfio_putc(c & 255) < 0 ? -1 : c;
}

int file_close(int h)
{
    return __cc_cfio_close();
}

/* ---------- input sources ---------- */

int src_getc(struct Src *s)
{
    int n;
    if (s->npb > 0)
        return s->pb[--s->npb] & 255;
    if (s->kind == 1) {
        if (s->llen >= 0) {
            if (s->pos >= s->llen)
                return -1;
        } else if (s->str[s->pos] == 0)
            return -1;
        return s->str[s->pos++] & 255;
    }
    if (s->kind == 2) {
        if (s->lpos >= s->llen) {
            if (s->leof)
                return -1;
            n = __cc_getlin(s->line, 127);
            if (n <= 0) {
                s->leof = 1;
                return -1;
            }
            s->line[n] = '\n';
            s->llen = n + 1;
            s->lpos = 0;
        }
        return s->line[s->lpos++] & 255;
    }
    n = file_getc(s->handle);
    if (n >= 0)
        s->fpos++;
    return n;
}

void src_unget(struct Src *s, int c)
{
    if (c >= 0 && s->npb < 8)
        s->pb[s->npb++] = (char)c;
}

/* If the input at the current position starts
 * with pat (nonempty), consume it and return 1.
 * Otherwise push everything back and return 0.
 * first is the already-read first character. */
int match_rest(struct Src *s, char *pat,
                      int first)
{
    int i;
    int c;
    int got[8];
    int ngot;
    if (pat[0] == 0 || first != (pat[0] & 255))
        return 0;
    ngot = 0;
    for (i = 1; pat[i]; i++) {
        c = src_getc(s);
        if (c != (pat[i] & 255)) {
            src_unget(s, c);
            while (ngot > 0)
                src_unget(s, got[--ngot]);
            return 0;
        }
        got[ngot++] = c;
    }
    return 1;
}

/* Copy verbatim until the close delimiter.
 * kind 1 = quoted string (open quote already
 * consumed; nesting counted, the matching close
 * is consumed and not copied); kind 0 = comment
 * (start already consumed and emitted by the
 * caller; the end delimiter is copied).  Text
 * goes to out (arg collection) or, when out is
 * NULL, to the current output. */
static void emit_to(struct Buf *out, char *str,
                    int c)
{
    if (out) {
        if (str)
            buf_puts(out, str);
        else
            buf_putc(out, c);
    } else {
        if (str)
            out_s(str);
        else
            out_c(c);
    }
}

void copy_until(struct Src *s, struct Buf *out,
                int kind)
{
    int c;
    int nest;
    char *close_pat;
    close_pat = kind ? qclose : cclose;
    nest = 1;
    while (nest > 0) {
        c = src_getc(s);
        if (c < 0) {
            if (kind)
                m4_error("unterm");
            return;
        }
        if (match_rest(s, close_pat, c)) {
            nest--;
            if (nest == 0) {
                if (!kind)
                    emit_to(out, close_pat, 0);
                return;
            }
            emit_to(out, close_pat, 0);
        } else if (kind &&
                   match_rest(s, qopen, c)) {
            nest++;
            emit_to(out, qopen, 0);
        } else
            emit_to(out, 0, c);
    }
}

/* ---------- scanner ---------- */

static void process_src(struct Src *s)
{
    int c;
    int i;
    int nargs;
    int has_paren;
    /* name is static: it is only read before
     * the nested expansion starts (expand_user
     * copies $0 while building its text), and
     * the next loop iteration rewrites it. */
    static char name[MAXNAME + 1];
    /* The argument array lives on the stack:
     * nested expansions would otherwise spend
     * the 2 KB heap on arrays and Src blocks.
     * Depth is capped (MAXDEPTH) for the stack. */
    char *args[MAXARGS + 2];
    struct Mac *m;
    int bi;
    if (++depth > MAXDEPTH) {
        depth--;
        m4_error("deep");
        return;
    }
    while (!m4_exit_flag) {
        c = src_getc(s);
        if (c < 0)
            break;
        if (match_rest(s, qopen, c)) {
            copy_until(s, 0, 1);
            continue;
        }
        if (match_rest(s, copen, c)) {
            out_s(copen);
            copy_until(s, 0, 0);
            continue;
        }
        if (!m4_isname1(c)) {
            out_c(c);
            continue;
        }
        i = 0;
        while (c >= 0 && m4_isname(c)) {
            if (i < MAXNAME)
                name[i++] = (char)c;
            c = src_getc(s);
        }
        name[i] = 0;
        src_unget(s, c);
        m = mac_find(name);
        bi = is_builtin(name);
        if (m == 0 && bi == 0) {
            out_s(name);
            continue;
        }
        /* macro or builtin: '(' must follow
         * immediately for an argument list */
        c = src_getc(s);
        has_paren = c == '(';
        if (!has_paren)
            src_unget(s, c);
        if (!has_paren && m == 0 &&
            !bare_builtin(bi)) {
            out_s(name);
            continue;
        }
        nargs = 0;
        args[MAXARGS] = 0;
        args[MAXARGS + 1] = 0;
        if (has_paren)
            nargs = collect_args(s, args);
        if (m) {
            /* expand_user only reads the body
             * while building the expansion text,
             * before any rescanning can redefine
             * this macro, so no copy is needed */
            expand_user(name, m->body, args,
                        nargs);
        } else
            builtin(bi, args, nargs, has_paren,
                    s);
        free_args(args, nargs);
    }
    depth--;
}

int process_string_n(char *text, int len)
{
    struct Src src;
    struct Src *s;
    s = &src;
    s->line = 0;
    s->kind = 1;
    s->handle = 0;
    s->str = text;
    s->pos = 0;
    s->npb = 0;
    s->lpos = 0;
    s->llen = len;
    s->leof = 0;
    s->fpos = 0;
    process_src(s);
    return 1;
}

int process_string(char *text)
{
    return process_string_n(text, -1);
}

static int process_file(char *name)
{
    struct Src src;
    struct Src *s;
    int h;
    s = &src;
    if (m4_seq(name, "-")) {
        s->line = (char *)malloc(130);
        if (s->line == 0) {
            heap_fail();
            return 0;
        }
        s->kind = 2;
        s->handle = 0;
        s->str = 0;
        s->pos = 0;
        s->npb = 0;
        s->lpos = 0;
        s->llen = 0;
        s->leof = 0;
        s->fpos = 0;
        process_src(s);
        free(s->line);
        return 1;
    }
    h = file_open(name, 'r');
    if (h == 0) {
        m4_error("input");
        return 0;
    }
    s->line = 0;
    s->kind = 0;
    s->handle = h;
    s->str = 0;
    s->pos = 0;
    s->npb = 0;
    s->lpos = 0;
    s->llen = 0;
    s->leof = 0;
    s->fpos = 0;
    main_src = s;
    main_name = name;
    main_handle = h;
    process_src(s);
    main_src = 0;
    main_name = 0;
    h = main_handle;
    main_handle = 0;
    file_close(h);
    return 1;
}

/* Claim GRAM for -o output, following the
 * CPP pf_write GRAMST token protocol: refuse
 * when another owner (JCON, GRAM RAMDISK)
 * holds it.  Graphics are hidden, as in CPP. */
static int gram_claim(void)
{
    if (__cc_peek(0xE6F3) != 'G' ||
        __cc_peek(0xE6F4) != 'R') {
        __cc_poke(0xE6F0, 0);
        __cc_poke(0xE6F1, 0);
        __cc_poke(0xE6F2, 0);
        __cc_poke(0xE6F3, 'G');
        __cc_poke(0xE6F4, 'R');
    }
    if (__cc_peek(0xE6F0) != 0 &&
        __cc_peek(0xE6F0) != 'C')
        return 0;
    __cc_poke(0xE6F0, 'C');
    __cc_poke(0xE6F1, 1);
    __cc_poke(0xE6F2, 0);
    __cc_gram_probe();
    __cc_gram_hide();
    __cc_poke(0xE6F2, 1);
    return 1;
}

/* ---------- main ---------- */

static void usage(void)
{
    con_s("USAGE:M4 [-V][-Dname[=v]][-Uname][-oOUT][FILE]\r\n");
}

int main(int argc, char **argv)
{
    int i;
    int j;
    int nfiles;
    int opts_done;
    char *eq;
    char *nm;
    int h;
    /* globals are zero-initialised in the
     * image; qopen/qclose/copen/cclose carry
     * their defaults as initialisers above */
    nfiles = 0;
    opts_done = 0;
    for (i = 0; i < argc; i++) {
        if (!opts_done &&
            m4_seq(argv[i], "--")) {
            opts_done = 1;
            continue;
        }
        if (!opts_done &&
            m4_seq(argv[i], "-V")) {
            con_s("M4 1.0\r\n");
            return 0;
        }
        if (!opts_done && argv[i][0] == '-' &&
            argv[i][1] == 'D') {
            eq = argv[i] + 2;
            if (*eq == 0 && i + 1 < argc)
                eq = argv[++i];
            for (j = 0; eq[j] && eq[j] != '=';
                 j++)
                ;
            nm = m4_ndup(eq, j);
            if (nm == 0) {
                heap_fail();
                return 1;
            }
            if (!valid_name(nm)) {
                m4_error("bad -D");
                free(nm);
                return 2;
            }
            if (!mac_define(nm,
                            eq[j] ? eq + j + 1
                                  : "1",
                            0, 0))
                heap_fail();
            free(nm);
            continue;
        }
        if (!opts_done && argv[i][0] == '-' &&
            argv[i][1] == 'U') {
            eq = argv[i] + 2;
            if (*eq == 0 && i + 1 < argc)
                eq = argv[++i];
            mac_remove(eq, 1);
            continue;
        }
        if (!opts_done && argv[i][0] == '-' &&
            argv[i][1] == 'o') {
            if (argv[i][2])
                ofile = argv[i] + 2;
            else if (i + 1 < argc)
                ofile = argv[++i];
            else {
                usage();
                return 2;
            }
            if (!have_ofile && !gram_claim()) {
                m4_error("GRAM");
                return 1;
            }
            have_ofile = 1;
            continue;
        }
        if (!opts_done && argv[i][0] == '-' &&
            argv[i][1] != 0 &&
            !m4_seq(argv[i], "-")) {
            usage();
            return 2;
        }
        /* Files are processed as they are met:
         * options therefore belong before the
         * first file (documented). */
        nfiles++;
        process_file(argv[i]);
        if (m4_exit_flag)
            break;
    }
    if (nfiles == 0)
        process_file("-");
    /* Flush diverted output in numeric
     * order; m4exit skips the flush
     * (immediate exit), but a -o file
     * still gets what was produced. */
    cur_divert = 0;
    for (i = 1; !m4_exit_flag && i < DIVN;
         i++) {
        if (divbuf[i].p) {
            out_n(divbuf[i].p, divbuf[i].len);
            buf_free(&divbuf[i]);
        }
    }
    if (have_ofile) {
        h = file_open(ofile, 'w');
        if (h == 0) {
            m4_error("output");
            return 1;
        }
        if (out_len > 8192)
            m4_error("big");
        for (i = 0; i < out_len && i < 8192;
             i++) {
            if (file_putc(h,
                          __cc_gram_get(i)) < 0) {
                m4_error("write");
                break;
            }
        }
        if (file_close(h) != 0 && !m4_err)
            m4_error("close");
    }
    if (m4_exit_flag)
        return m4_exit_code;
    return m4_err ? 1 : 0;
}
