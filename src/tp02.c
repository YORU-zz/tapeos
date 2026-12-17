#include "tperl.h"
int fh_close(int i)
{
    int r = 0;
    if (i < 3 || i >= MAXFH || !fhs[i].used)
        return 0;
    __cc_cfio_select(fhs[i].handle);
    r = __cc_cfio_close();
    fhs[i].used = 0;
    return r == 0;
}

int fh_getc(int i)
{
    if (i == 0) return -1;      /* stdin: line mode */
    if (!fhs[i].used || fhs[i].eof) return -1;
    __cc_cfio_select(fhs[i].handle);
    return __cc_cfio_getc();
}

void fh_putc(int i, int c)
{
    if (i == 1 || i == 2) { out_ch(c); return; }
    if (!fhs[i].used) return;
    __cc_cfio_select(fhs[i].handle);
    __cc_cfio_putc(c);
}

void fh_write(int i, Val *v)
{
    int j;
    if (!v) return;
    for (j = 0; j < v->len; j++)
        fh_putc(i, (unsigned char)v->s[j]);
}

Val *fh_readline(int i)
{
    static char linebuf[512];
    int n = 0, c;
    if (i == 0) {
#ifdef __CC__
        n = __cc_getlin(linebuf, 500);
        if (n < 0) n = 0;
        linebuf[n++] = '\n';
        linebuf[n] = 0;
        lineno_dollar++;
        return vnew(linebuf, n);
#else
        if (!fgets(linebuf, 500, stdin)) return 0;
        lineno_dollar++;
        return vstr(linebuf);
#endif
    }
    while (n < 500) {
        c = fh_getc(i);
        if (c < 0) {
            fhs[i].eof = 1;
            break;
        }
        linebuf[n++] = c;
        if (c == '\n') break;
    }
    if (n == 0) return 0;
    lineno_dollar++;
    return vnew(linebuf, n);
}

Val *diamond_readline(void)
{
    Sym *argv = sym_get("ARGV");
    Val *v, *fn;
    for (;;) {
        if (diamond_fh >= 3) {
            v = fh_readline(diamond_fh);
            if (v) return v;
            fh_close(diamond_fh);
            diamond_fh = -1;
            diamond_idx++;
            continue;
        }
        if (!argv->av || diamond_idx >= argv->av->n) {
            if (diamond_idx == 0 &&
                (!argv->av || argv->av->n == 0))
                return fh_readline(0);
            return 0;
        }
        fn = argv->av->v[diamond_idx];
        if (fn && scmp(fn->s, "-") == 0) {
            diamond_idx++;
            return fh_readline(0);
        }
        diamond_fh = fh_open(fn ? fn->s : "", 'r');
        if (diamond_fh < 0) {
            out_str("Can't open ");
            out_val(fn);
            out_ch('\n');
            diamond_idx++;
            continue;
        }
    }
}









int is_keyword(char *w)
{
    static char *kws[] = {
        "if", "elsif", "else", "unless", "while",
        "until", "for", "foreach", "my", "our",
        "local", "sub", "use", "package",
        "and", "or", "not", "xor", "eq", "ne",
        "lt", "gt", "le", "ge", "cmp",
        "BEGIN", "END", 0
    };
    int i;
    for (i = 0; kws[i]; i++)
        if (scmp(w, kws[i]) == 0) return 1;
    return 0;
}

int err_line(char *pos)
{
    int n = 1;
    char *q = script_base;
    if (!q) return 0;
    while (q < pos && *q) {
        if (*q == '\n') n++;
        q++;
    }
    return n;
}








