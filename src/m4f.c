/* m4f.c - M4 argument collection, user macro
 * expansion and include.  Split from m4d.c for
 * CC's per-file relocation cap.  See src/m4.h.
 * NOTE: no adjacent-literal concatenation, and
 * locals only at function top (CC quirks). */
#include "m4.h"

/* ---------- argument collection ---------- */

/* Collect arguments; the '(' is already
 * consumed.  Arguments are raw: one quote level
 * is stripped, comments are copied verbatim,
 * leading blanks of each argument are dropped,
 * and no macro expansion happens here (builtin
 * argument expansion is a separate step, user
 * macro arguments expand via $ substitution and
 * rescanning).  Returns the argument count;
 * args[] entries point into one shared heap
 * block (see the end of this function). */
int collect_args(struct Src *s, char **args)
{
    int nargs;
    int paren;
    int started;
    int c;
    int astart;
    struct Buf b;
    nargs = 0;
    paren = 1;
    started = 0;
    astart = 0;
    buf_init(&b);
    while (1) {
        c = src_getc(s);
        if (c < 0) {
            m4_error("unterminated");
            break;
        }
        if (!started && (c == ' ' || c == '\t' ||
                         c == '\r' || c == '\n'))
            continue;
        if (match_rest(s, qopen, c)) {
            started = 1;
            buf_puts(&b, qopen);
            copy_until(s, &b, 1);
            buf_puts(&b, qclose);
            continue;
        }
        if (match_rest(s, copen, c)) {
            started = 1;
            buf_puts(&b, copen);
            copy_until(s, &b, 0);
            continue;
        }
        if (c == '(') {
            paren++;
            started = 1;
            buf_putc(&b, c);
            continue;
        }
        if (c == ')') {
            paren--;
            if (paren == 0)
                break;
            started = 1;
            buf_putc(&b, c);
            continue;
        }
        if (c == ',' && paren == 1) {
            if (nargs < MAXARGS) {
                buf_putc(&b, 0);
                args[nargs] = (char *)astart;
                nargs++;
            } else
                m4_error("too many args");
            astart = b.len;
            started = 0;
            continue;
        }
        started = 1;
        buf_putc(&b, c);
    }
    if (nargs < MAXARGS) {
        buf_putc(&b, 0);
        args[nargs] = (char *)astart;
        nargs++;
    } else
        m4_error("too many args");
    /* All argument strings live in one heap
     * block (args[MAXARGS]..args[MAXARGS+1]);
     * offsets become pointers now that the
     * buffer will not move again.  This keeps
     * nested calls from fragmenting the 2 KB
     * heap with one allocation per argument. */
    if (b.p == 0)
        buf_putc(&b, 0);
    else
        buf_shrink(&b);
    args[MAXARGS] = b.p;
    args[MAXARGS + 1] = b.p + b.len;
    for (c = 0; c < nargs; c++)
        args[c] = b.p + (int)args[c];
    return nargs;
}

/* An argument still pointing into the shared
 * block is freed with the block; expanded
 * replacements live outside it. */
static int in_block(char **args, char *p)
{
    return p >= args[MAXARGS] &&
           p < args[MAXARGS + 1];
}

void free_args(char **args, int nargs)
{
    int i;
    for (i = 0; i < nargs; i++) {
        if (args[i] && !in_block(args, args[i]))
            free(args[i]);
    }
    if (args[MAXARGS])
        free(args[MAXARGS]);
}

/* Expand text into a fresh heap string by
 * capturing the output (builtin arguments). */
char *expand_capture(char *text)
{
    struct Buf b;
    struct Buf *saved_top;
    buf_init(&b);
    saved_top = cap_top;
    cap_top = &b;
    process_string(text);
    cap_top = saved_top;
    buf_shrink(&b);
    if (b.p == 0)
        buf_putc(&b, 0);
    return b.p;
}

/* Replace args[i] with its expansion. */
void expand_arg(char **args, int i)
{
    char *e;
    e = expand_capture(args[i]);
    if (!in_block(args, args[i]))
        free(args[i]);
    args[i] = e;
}

static int is_blank(int c)
{
    return c == ' ' || c == '\t' ||
           c == '\r' || c == '\n';
}

/* Strip one quote level if the whole argument
 * (modulo surrounding blanks) is quoted; else
 * return the trimmed argument.  Used where a
 * name is taken literally (define/ifdef/$*). */
static int match_at(char *s, int pos, char *pat)
{
    int i;
    if (pat[0] == 0)
        return 0;
    for (i = 0; pat[i]; i++) {
        if (s[pos + i] != pat[i])
            return 0;
    }
    return 1;
}

/* Bounds of the stripped argument inside s
 * (one quote level removed, or blanks trimmed),
 * without copying: rescan_arg processes the
 * substring in place, which saves a heap copy
 * per ifdef/ifelse level. */
void strip_bounds(char *s, int *start, int *len)
{
    int i;
    int n;
    int nest;
    int st;
    i = 0;
    while (is_blank(s[i] & 255))
        i++;
    if (match_at(s, i, qopen)) {
        st = i + m4_slen(qopen);
        nest = 1;
        i = st;
        while (s[i]) {
            if (match_at(s, i, qclose)) {
                nest--;
                if (nest == 0) {
                    n = i;
                    i += m4_slen(qclose);
                    while (is_blank(s[i] & 255))
                        i++;
                    if (s[i] == 0) {
                        *start = st;
                        *len = n - st;
                        return;
                    }
                    break;
                }
                i += m4_slen(qclose);
            } else if (match_at(s, i, qopen)) {
                nest++;
                i += m4_slen(qopen);
            } else
                i++;
        }
    }
    i = 0;
    while (is_blank(s[i] & 255))
        i++;
    n = m4_slen(s);
    while (n > i && is_blank(s[n - 1] & 255))
        n--;
    *start = i;
    *len = n - i;
}

char *strip_quotes(char *s)
{
    int start;
    int len;
    strip_bounds(s, &start, &len);
    return m4_ndup(s + start, len);
}

int valid_name(char *s)
{
    int i;
    if (!m4_isname1(s[0] & 255))
        return 0;
    for (i = 1; s[i]; i++) {
        if (!m4_isname(s[i] & 255))
            return 0;
    }
    return i <= MAXNAME;
}

/* ---------- user macro expansion ---------- */

void expand_user(char *name, char *body,
                        char **args, int nargs)
{
    struct Buf b;
    int i;
    int j;
    int n;
    char num[16];
    char *t;
    buf_init(&b);
    for (i = 0; body[i]; i++) {
        if (body[i] != '$' || body[i + 1] == 0) {
            buf_putc(&b, body[i] & 255);
            continue;
        }
        i++;
        if (body[i] >= '0' && body[i] <= '9') {
            n = body[i] - '0';
            if (n == 0) {
                buf_puts(&b, name);
            } else if (n <= nargs) {
                buf_puts(&b, args[n - 1]);
            }
        } else if (body[i] == '{') {
            n = 0;
            j = i + 1;
            while (body[j] >= '0' &&
                   body[j] <= '9') {
                n = n * 10 + (body[j] - '0');
                j++;
            }
            if (body[j] == '}' && j > i + 1) {
                i = j;
                if (n == 0) {
                    buf_puts(&b, name);
                } else if (n <= nargs) {
                    buf_puts(&b, args[n - 1]);
                }
            } else {
                buf_putc(&b, '$');
                i--;
            }
        } else if (body[i] == '#') {
            m4_ltoa((long)nargs, num);
            buf_puts(&b, num);
        } else if (body[i] == '@' ||
                   body[i] == '*') {
            for (j = 0; j < nargs; j++) {
                if (j > 0) {
                    buf_putc(&b, ',');
                }
                if (body[i] == '@') {
                    buf_puts(&b, args[j]);
                } else {
                    t = strip_quotes(args[j]);
                    if (t == 0)
                        heap_fail();
                    else {
                        buf_puts(&b, t);
                        free(t);
                    }
                }
            }
        } else {
            buf_putc(&b, '$');
            buf_putc(&b, body[i] & 255);
        }
    }
    buf_shrink(&b);
    if (b.p) {
        process_string(b.p);
        free(b.p);
    }
}

/* ---------- include ---------- */

int do_include(char *name, int silent)
{
    int h;
    int c;
    int i;
    struct Buf b;
    char *fn;
    strip_bounds(name, &c, &i);
    fn = m4_ndup(name + c, i);
    if (fn == 0) {
        heap_fail();
        return 0;
    }
    /* Single-handle CFIO: close the main input
     * first, read the included file whole, then
     * reopen the main input and skip back to
     * where the scanner had read to.  Pushback
     * characters in main_src stay valid because
     * fpos counts every byte taken from the
     * file, pushback included. */
    if (main_handle) {
        file_close(main_handle);
        main_handle = 0;
    }
    buf_init(&b);
    h = file_open(fn, 'r');
    if (h == 0) {
        if (!silent)
            m4_error("no include");
    } else {
        while ((c = file_getc(h)) >= 0)
            buf_putc(&b, c);
        file_close(h);
    }
    free(fn);
    if (main_name) {
        h = file_open(main_name, 'r');
        if (h == 0) {
            m4_error("reopen failed");
            buf_free(&b);
            return 0;
        }
        for (i = 0; i < main_src->fpos; i++) {
            if (file_getc(h) < 0)
                break;
        }
        main_handle = h;
        main_src->handle = h;
    }
    if (b.p) {
        process_string(b.p);
        free(b.p);
    }
    return h != 0;
}
