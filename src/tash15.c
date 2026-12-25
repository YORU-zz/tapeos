/* tash15.c - TASH word expansion */
#include "tash.h"
void expand_word(char *raw, int split)
{
    char *p;
    int quoted;
    int any;
    int ed;
    char *inner;
    char *seg;
    int save_pending;
    ed = exp_depth < 2 ? exp_depth : 1;
    exp_depth++;
    /* pathname expansion applies when the raw
       word has an unquoted, unescaped glob
       character and the caller allows it
       (not for assignment values or redirect
       targets: glob_ok). */
    {
        char *q;
        save_pending = glob_pending;
        glob_pending = 0;
        if (split && glob_ok) {
            q = raw;
            while (*q) {
                if (*q == '\\' && q[1]) {
                    q += 2;
                    continue;
                }
                if (*q == '\'' || *q == '"') {
                    int qc;
                    qc = *q;
                    q++;
                    while (*q && *q != qc)
                        q++;
                    if (*q)
                        q++;
                    continue;
                }
                if (*q == '*' || *q == '?' ||
                    *q == '[')
                    glob_pending = 1;
                q++;
            }
        }
    }
    inner = exp_inner + ed * 64;
    seg = exp_seg + ed * 64;
    explen = 0;
    expbuf[0] = 0;
    quoted = 0;
    any = 0;
    p = raw;
    while (*p) {
        if (*p == '\'') {
            quoted = 1;
            any = 1;
            p++;
            while (*p && *p != '\'') {
                exp_putc(*p & 255);
                p++;
            }
            if (*p == '\'')
                p++;
            continue;
        }
        if (*p == '"') {
            int i;
            quoted = 1;
            any = 1;
            p++;
            i = 0;
            while (*p && *p != '"' && i < 63) {
                if (*p == '\\' && p[1] &&
                    i < 62) {
                    inner[i] = *p;
                    i++;
                    p++;
                }
                inner[i] = *p;
                i++;
                p++;
            }
            inner[i] = 0;
            if (*p == '"')
                p++;
            /* "$@" with no params = no field;
               approximation: expand joined */
            expand_into(inner, 1);
            continue;
        }
        if (*p == '~' && p == raw &&
            (p[1] == '/' || p[1] == 0)) {
            char *home;
            home = get_var("HOME");
            if (home)
                exp_puts(home);
            else
                exp_putc('~');
            any = 1;
            p++;
            continue;
        }
        {
            int i;
            i = 0;
            while (*p && *p != '\'' && *p != '"' &&
                   i < 63) {
                if (*p == '\\' && p[1] &&
                    i < 62) {
                    seg[i] = *p;
                    i++;
                    p++;
                }
                if (*p == '$' && p[1] == '(') {
                    int close;
                    close = find_close(p + 1,
                                       '(', ')');
                    if (close >= 0) {
                        int j;
                        for (j = 0;
                             j <= close + 1 &&
                             i < 63; j++) {
                            seg[i] = p[j];
                            i++;
                        }
                        p += close + 2;
                        continue;
                    }
                }
                seg[i] = *p;
                i++;
                p++;
            }
            seg[i] = 0;
            if (i)
                any = 1;
            expand_into(seg, 0);
        }
    }
    if (any || explen > 0 || quoted)
        flush_field(split, quoted);
    else if (!split)
        flush_field(0, 1);
    glob_pending = save_pending;
    exp_depth--;
}

void expand_heredoc(int idx, char *out, int cap)
{
    if (idx < 0 || idx >= nheredoc) {
        out[0] = 0;
        return;
    }
    if (heredoc_quoted[idx]) {
        s_ncpy(out, heredoc_body[idx], cap);
        return;
    }
    explen = 0;
    expbuf[0] = 0;
    expand_into(heredoc_body[idx], 0);
    s_ncpy(out, expbuf, cap);
}

