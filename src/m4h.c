/* m4h.c - M4 include.  Split from m4g.c
 * 2026-12-24: the combined TU rebooted the
 * on-machine CC (xmil), as the original m4f.c
 * had.  See src/m4.h.  NOTE: no adjacent-literal
 * concatenation, and locals only at function
 * top (CC quirks). */
#include "m4.h"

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
            m4_error("no incl");
    } else {
        while ((c = file_getc(h)) >= 0)
            buf_putc(&b, c);
        file_close(h);
    }
    free(fn);
    if (main_name) {
        h = file_open(main_name, 'r');
        if (h == 0) {
            m4_error("reopen fail");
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

/* ${10} form: body[i] is '{'.  Returns the index
 * of the closing '}', or -1 when malformed.
 * In m4h.c: this TU rebooted the on-machine CC
 * with it inline or as a local helper
 * (measured 2026-12-24). */
int expand_braced(struct Buf *b, char *name,
                         char *body, int i,
                         char **args, int nargs)
{
    int j;
    int n;
    int c;
    n = 0;
    j = i;
    for (;;) {
        j++;
        c = body[j] & 255;
        if (c < '0' || c > '9')
            break;
        n = n * 10 + c - '0';
    }
    if (c != '}' || j == i + 1)
        return -1;
    if (n == 0)
        buf_puts(b, name);
    else if (n <= nargs)
        buf_puts(b, args[n - 1]);
    return j;
}

/* $@ (quoted) / $* (unquoted) argument list.
 * In m4h.c: m4g.c rebooted the on-machine CC
 * with this loop inline (measured 2026-12-24). */
void expand_all(struct Buf *b, char **args,
                int nargs, int quoted)
{
    int j;
    char *t;
    for (j = 0; j < nargs; j++) {
        if (j > 0)
            buf_putc(b, ',');
        if (quoted) {
            buf_puts(b, args[j]);
        } else {
            t = strip_quotes(args[j]);
            if (t == 0)
                heap_fail();
            else {
                buf_puts(b, t);
                free(t);
            }
        }
    }
}
