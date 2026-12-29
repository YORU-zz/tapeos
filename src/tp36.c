/* tp36.c - Tiny Perl regex x-flag pattern
 * preprocessing, split from tp10.c so its
 * overlay group fits the 4,608-byte seat
 * (B37). */
#include "tperl.h"
/* B37 x flag: strip unescaped whitespace
 * and #-comments outside character classes
 * while x mode is on; (?x) / (?-x) toggle
 * it and are removed, (?x:...) scopes it.
 * Runs in place on the interpolated
 * pattern; returns the new length. */
int tp_rx_strip_x(char *pat, int len,
                      int xmode)
{
    int i = 0, o = 0;
    int inclass = 0;
    int stack[16];
    int sp = 0;
    while (i < len) {
        char c = pat[i];
        if (c == '\\' && i + 1 < len) {
            pat[o++] = pat[i++];
            pat[o++] = pat[i++];
            continue;
        }
        if (inclass) {
            pat[o++] = c;
            i++;
            if (c == ']')
                inclass = 0;
            continue;
        }
        if (c == '[') {
            inclass = 1;
            pat[o++] = c;
            i++;
            continue;
        }
        if (c == '(' && i + 2 < len &&
            pat[i + 1] == '?') {
            /* (?x) (?-x) (?x:...) (?-x:...)
               and other (?...) pass through */
            int j = i + 2;
            int neg = 0;
            int hasx = 0;
            int scoped = 0;
            if (pat[j] == '-') {
                neg = 1;
                j++;
            }
            while (j < len &&
                   ((pat[j] >= 'a' &&
                     pat[j] <= 'z') ||
                    pat[j] == '-')) {
                if (pat[j] == 'x')
                    hasx = 1;
                if (pat[j] == '-')
                    neg = 1;
                j++;
            }
            if (j < len && pat[j] == ':')
                scoped = 1;
            if (hasx &&
                (scoped ||
                 (j < len && pat[j] == ')'))) {
                if (scoped) {
                    if (sp < 16)
                        stack[sp++] = xmode;
                    xmode = !neg;
                    /* keep the group opener
                       minus the x flag: emit
                       (?: */
                    pat[o++] = '(';
                    pat[o++] = '?';
                    pat[o++] = ':';
                    i = j + 1;
                } else {
                    xmode = !neg;
                    i = j + 1;
                }
                continue;
            }
            if (scoped && sp < 16)
                stack[sp++] = xmode;
            pat[o++] = c;
            i++;
            continue;
        }
        if (c == '(') {
            if (sp < 16)
                stack[sp++] = xmode;
            pat[o++] = c;
            i++;
            continue;
        }
        if (c == ')') {
            if (sp > 0)
                xmode = stack[--sp];
            pat[o++] = c;
            i++;
            continue;
        }
        if (xmode &&
            (c == ' ' || c == '\t' ||
             c == '\n' || c == '\r')) {
            i++;
            continue;
        }
        if (xmode && c == '#') {
            while (i < len && pat[i] != '\n')
                i++;
            continue;
        }
        pat[o++] = c;
        i++;
    }
    pat[o] = 0;
    return o;
}
