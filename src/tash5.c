/* tash5.c - TASH word expansion */
#include "tash.h"
void exp_save(char *buf, int *len)
{
    s_ncpy(buf, expbuf, 128);
    *len = explen;
}
void exp_restore(char *buf, int len)
{
    s_ncpy(expbuf, buf, 128);
    explen = len;
}
void flush_field(int split, int quoted)
{
    int i;
    int start;
    if (!split || quoted) {
        if (nfields < MAXFIELD) {
            s_ncpy(fields[nfields], expbuf,
                   FIELDSZ);
            nfields++;
        }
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
        if (nfields < MAXFIELD) {
            int j;
            int n;
            n = i - start;
            if (n > FIELDSZ - 1)
                n = FIELDSZ - 1;
            for (j = 0; j < n; j++)
                fields[nfields][j] =
                    expbuf[start + j];
            fields[nfields][n] = 0;
            nfields++;
        }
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
            while (*p && *p != '`' && i < 95) {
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
                exec_list_str(cmd);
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
