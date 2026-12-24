/* m4g.c - M4 user macro expansion.
 * Split from m4f.c 2026-12-24: the combined TU
 * rebooted the on-machine CC (xmil, EMM preload
 * and GRAM modes both), while every other M4 TU
 * compiles byte-identically on-machine.  See
 * src/m4.h.  NOTE: no
 * adjacent-literal concatenation, and locals
 * only at function top (CC quirks). */
#include "m4.h"

/* ---------- user macro expansion ---------- */

void expand_all(struct Buf *b, char **args,
                int nargs, int quoted);
int expand_braced(struct Buf *b, char *name,
                         char *body, int i,
                         char **args, int nargs);

void expand_user(char *name, char *body,
                        char **args, int nargs)
{
    struct Buf b;
    int i;
    int j;
    int n;
    char num[16];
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
            j = expand_braced(&b, name, body, i,
                              args, nargs);
            if (j < 0) {
                buf_putc(&b, '$');
                i--;
            } else {
                i = j;
            }
        } else if (body[i] == '#') {
            m4_ltoa((long)nargs, num);
            buf_puts(&b, num);
        } else if (body[i] == '@' ||
                   body[i] == '*') {
            expand_all(&b, args, nargs,
                       body[i] == '@');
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
