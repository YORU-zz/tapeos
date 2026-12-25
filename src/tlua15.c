/* tlua15.c - Tiny Lua resident lexer helpers.
 * These must stay resident: callers in overlay
 * TUs pass string literals (eat_kw("local"))
 * that live in the overlay seat, so the callee
 * must not switch the seat before reading
 * them.  tl_mkstr is resident for the same
 * reason (tl_mkstr("nil") from other overlays).
 */
#include "tlua.h"

/* Numeric 12/11, not '\f'/'\v': CC compiles
 * those escapes as the plain letters, so
 * skip_ws ate the f of "function" after a
 * space (measured 2026-12-25 on xmil). */
void skip_ws(void)
{
    for (;;) {
        while (*ep == ' ' || *ep == '\t' ||
               *ep == '\r' || *ep == '\n' ||
               *ep == 12 || *ep == 11)
            ep++;
        if (ep[0] == '-' && ep[1] == '-') {
            if (ep[2] == '[' && ep[3] == '[') {
                ep += 4;
                while (*ep &&
                       !(ep[0] == ']' && ep[1] == ']'))
                    ep++;
                if (*ep)
                    ep += 2;
            } else {
                while (*ep && *ep != '\n')
                    ep++;
            }
            continue;
        }
        return;
    }
}
/* Compare by index and advance only on a
 * full match, so a failed probe never moves
 * ep past the token start. */
int eat_kw(char *w)
{
    int i;
    skip_ws();
    i = 0;
    while (w[i]) {
        if (ep[i] != w[i])
            return 0;
        i++;
    }
    if (is_name_char(ep[i] & 255))
        return 0;
    ep += i;
    return 1;
}
int peek_kw(char *w)
{
    char *save;
    int r;
    save = ep;
    r = eat_kw(w);
    ep = save;
    return r;
}
int eat_ch(int c)
{
    skip_ws();
    if (*ep == c) {
        ep++;
        return 1;
    }
    return 0;
}
void read_name(char *name)
{
    int i;
    skip_ws();
    i = 0;
    while (is_name_char(*ep & 255)) {
        if (i < NAMELEN - 1) {
            name[i] = *ep;
            i++;
        }
        ep++;
    }
    name[i] = 0;
}
Val *tl_mkstr(char *s)
{
    return mk(T_STR, 0, pool_cstr(s));
}
