/* tash5.c - TASH word expansion */
#include "tash.h"
void exp_save(char *buf, int *len)
{
    s_ncpy(buf, expbuf, 64);
    *len = explen;
}
void exp_restore(char *buf, int len)
{
    s_ncpy(expbuf, buf, 64);
    explen = len;
}
/* One field piece: pathname expansion when
   the raw word carried an unquoted glob
   character (glob_pending, set by expand_word)
   and the piece itself has one; no match
   keeps the literal piece. */
static void add_piece(char *piece, int len)
{
    int i;
    int has_glob;
    has_glob = 0;
    if (glob_pending) {
        for (i = 0; i < len; i++)
            if (piece[i] == '*' ||
                piece[i] == '?' ||
                piece[i] == '[')
                has_glob = 1;
    }
    if (has_glob) {
        char *pat;
        pat = val_buf;
        if (len > 47)
            len = 47;
        for (i = 0; i < len; i++)
            pat[i] = piece[i];
        pat[len] = 0;
        if (ta_glob(pat) > 0)
            return;
    }
    if (nfields < MAXFIELD) {
        int n;
        n = len > FIELDSZ - 1 ? FIELDSZ - 1 : len;
        for (i = 0; i < n; i++)
            fields[nfields][i] = piece[i];
        fields[nfields][n] = 0;
        nfields++;
    }
}
void flush_field(int split, int quoted)
{
    int i;
    int start;
    if (!split) {
        if (nfields < MAXFIELD) {
            s_ncpy(fields[nfields], expbuf,
                   FIELDSZ);
            nfields++;
        }
        explen = 0;
        expbuf[0] = 0;
        return;
    }
    if (quoted) {
        add_piece(expbuf, s_len(expbuf));
        explen = 0;
        expbuf[0] = 0;
        return;
    }
    /* split expbuf on IFS whitespace */
    i = 0;
    while (expbuf[i]) {
        while (expbuf[i] == ' ' ||
               expbuf[i] == '\t' ||
               expbuf[i] == '\n')
            i++;
        if (!expbuf[i])
            break;
        start = i;
        while (expbuf[i] && expbuf[i] != ' ' &&
               expbuf[i] != '\t' &&
               expbuf[i] != '\n')
            i++;
        add_piece(expbuf + start, i - start);
    }
    explen = 0;
    expbuf[0] = 0;
}
/* find matching close paren/brace in raw word;
   p points just after opener; returns index of
   closer or -1 */
int find_close(char *p, int open, int close)
{
    int depth;
    int i;
    depth = 1;
    i = 1;
    while (p[i]) {
        if (p[i] == '\'' && open == '(') {
            i++;
            while (p[i] && p[i] != '\'')
                i++;
        } else if (p[i] == open)
            depth++;
        else if (p[i] == close) {
            depth--;
            if (depth == 0)
                return i;
        }
        i++;
    }
    return -1;
}
void expand_dollar(char **pp);
void expand_into(char *raw, int in_dq)
{
    char *p;
    p = raw;
    while (*p) {
        int c;
        c = *p & 255;
        if (c == '\\' && p[1]) {
            if (in_dq && p[1] != '$' &&
                p[1] != '`' && p[1] != '"' &&
                p[1] != '\\' && p[1] != '\n') {
                exp_putc('\\');
                p++;
                continue;
            }
            if (p[1] != '\n')
                exp_putc(p[1] & 255);
            p += 2;
            continue;
        }
        if (c == '$') {
            expand_dollar(&p);
            continue;
        }
        if (c == '`') {
            char *cmd;
            cmd = dollar_buf;
            int i;
            p++;
            i = 0;
            while (*p && *p != '`' && i < 63) {
                cmd[i] = *p;
                i++;
                p++;
            }
            cmd[i] = 0;
            if (*p == '`')
                p++;
            {
                int savecap;
                int savelen;
                char savebuf[CAPSZ];
                savecap = capon;
                savelen = caplen;
                s_ncpy(savebuf, capbuf, CAPSZ);
                capon = 1;
                caplen = 0;
                capbuf[0] = 0;
                exec_subshell_str(cmd);
                /* strip trailing newlines */
                while (caplen > 0 &&
                       capbuf[caplen - 1] == '\n') {
                    caplen--;
                    capbuf[caplen] = 0;
                }
                exp_puts(capbuf);
                capon = savecap;
                caplen = savelen;
                s_ncpy(capbuf, savebuf, CAPSZ);
            }
            continue;
        }
        exp_putc(c);
        p++;
    }
}
