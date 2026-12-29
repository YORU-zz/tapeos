/* tclas9.c - Tiny FORTRAN FUNCTION calls,
 * COMMON blocks, FORMAT records and value
 * lists, split from tclas3.c for CC's
 * per-file text cap (B37). */
#include "tclas.h"
#define MAXSUB 12
#define MAXFMT 8
#define MAXCBLK 4
#define MAXCMAP 32
char subname[MAXSUB][NAMELEN];
int substart[MAXSUB];
int subend[MAXSUB];
char subparams[MAXSUB][64];
int nsub;
int subisfunc[MAXSUB];
int fmtlabel[MAXFMT];
char fmttext[MAXFMT][80];
int nfmt;
char cblk[MAXCBLK][NAMELEN];
int cblkn[MAXCBLK];
int ncblk;
char cmap_name[MAXCMAP][NAMELEN];
char cmap_slot[MAXCMAP][NAMELEN];
int cmap_frame[MAXCMAP];
int ncmap;
int fort_call_sub(int si, int *args, int nargs);
/* FUNCTION call from an expression */
int fort_call(char *name, int *handled)
{
    static int args[8];
    int nargs;
    int i;
    int si;
    si = -1;
    for (i = 0; i < nsub; i++)
        if (s_eq(subname[i], name) &&
            subisfunc[i])
            si = i;
    if (si < 0) {
        *handled = 0;
        return 0;
    }
    *handled = 1;
    nargs = 0;
    skip_ws();
    if (*ep == '(') {
        ep++;
        skip_ws();
        if (*ep != ')')
            for (;;) {
                if (nargs < 8)
                    args[nargs++] =
                        parse_expr();
                else
                    parse_expr();
                skip_ws();
                if (*ep == ',') {
                    ep++;
                    continue;
                }
                break;
            }
        skip_ws();
        if (*ep == ')')
            ep++;
    }
    return fort_call_sub(si, args, nargs);
}

static void slot_name(char *buf, char *blk,
                      int idx)
{
    int i;
    int j;
    buf[0] = 'Z';
    j = 1;
    for (i = 0; blk[i] && j < NAMELEN - 3; i++) {
        buf[j] = blk[i];
        j++;
    }
    if (idx >= 10) {
        buf[j] = '0' + idx / 10;
        j++;
    }
    buf[j] = '0' + idx % 10;
    j++;
    buf[j] = 0;
}
void fort_common_sync(int frame, int to_slot)
{
    int i;
    for (i = 0; i < ncmap; i++) {
        if (cmap_frame[i] != frame)
            continue;
        if (to_slot)
            set_ival(cmap_slot[i], -1,
                     get_ival(cmap_name[i], -1));
        else
            set_ival(cmap_name[i], -1,
                     get_ival(cmap_slot[i], -1));
    }
}
void fort_do_common(void)
{
    char blk[NAMELEN];
    char name[NAMELEN];
    int bi;
    int idx;
    blk[0] = 0;
    skip_ws();
    if (*ep == '/') {
        ep++;
        read_name(blk);
        skip_ws();
        if (*ep == '/')
            ep++;
    }
    bi = -1;
    {
        int i;
        for (i = 0; i < ncblk; i++)
            if (s_eq(cblk[i], blk))
                bi = i;
    }
    if (bi < 0 && ncblk < MAXCBLK) {
        bi = ncblk;
        ncblk++;
        s_ncpy(cblk[bi], blk, NAMELEN);
        cblkn[bi] = 0;
    }
    idx = 0;
    for (;;) {
        char slot[NAMELEN];
        int i;
        int found;
        read_name(name);
        if (!name[0])
            break;
        skip_ws();
        if (*ep == '(') {
            /* array in COMMON: skip dimension,
               slot holds element 0 only in
               this tiny form */
            while (*ep && *ep != ')')
                ep++;
            if (*ep == ')')
                ep++;
        }
        slot_name(slot, blk, idx);
        if (find_var(slot) < 0) {
            int saved;
            saved = curframe;
            curframe = 0;
            make_var(slot, 0, 0);
            curframe = saved;
        }
        found = 0;
        for (i = 0; i < ncmap; i++)
            if (cmap_frame[i] == curframe &&
                s_eq(cmap_name[i], name))
                found = 1;
        if (!found && ncmap < MAXCMAP) {
            s_ncpy(cmap_name[ncmap], name,
                   NAMELEN);
            s_ncpy(cmap_slot[ncmap], slot,
                   NAMELEN);
            cmap_frame[ncmap] = curframe;
            ncmap++;
        }
        if (bi >= 0 && idx + 1 > cblkn[bi])
            cblkn[bi] = idx + 1;
        idx++;
        skip_ws();
        if (*ep == ',') {
            ep++;
            continue;
        }
        break;
    }
    /* copy slots into the local names */
    {
        int saved;
        saved = curframe;
        fort_common_sync(saved, 0);
    }
}
/* FORMAT output: build one record from the
   format text and the value list already
   parsed into vals/strs by the caller.
   Descriptors: [n]Iw[.m] [n]Fw.d [n]A[w]
   [n]X 'literal' / , parentheses group
   with repeat.  F prints the integer value
   with d fractional zeros (the core is
   integer; documented). */
char fmtbuf[160];
static int fmtlen;
static void fmt_putc(int c)
{
    if (fmtlen < 159) {
        fmtbuf[fmtlen] = c;
        fmtlen++;
    }
}
static void fmt_puts(char *s2)
{
    int i;
    for (i = 0; s2[i]; i++)
        fmt_putc(s2[i]);
}
static void fmt_int(int v, int w)
{
    char b[16];
    int i;
    int neg;
    int len;
    i = 0;
    neg = 0;
    if (v < 0) {
        neg = 1;
        v = -v;
    }
    if (v == 0)
        b[i++] = '0';
    while (v > 0) {
        b[i] = '0' + v % 10;
        i++;
        v = v / 10;
    }
    len = i + neg;
    while (len < w) {
        fmt_putc(' ');
        len++;
    }
    if (neg)
        fmt_putc('-');
    while (i > 0) {
        i--;
        fmt_putc(b[i]);
    }
}
int fmt_vals[16];
char fmt_strs[16][STRLEN];
int fmt_isstr[16];
int fmt_nval;
void fort_format_record(char *fmt)
{
    char *save;
    int vi;
    int guard;
    save = ep;
    ep = fmt;
    fmtlen = 0;
    vi = 0;
    guard = 0;
    skip_ws();
    if (*ep == '(')
        ep++;
    while (*ep && guard < 200) {
        int rep;
        int w;
        int d;
        guard++;
        skip_ws();
        if (*ep == ')' || *ep == 0)
            break;
        if (*ep == ',') {
            ep++;
            continue;
        }
        if (*ep == '/') {
            ep++;
            fmt_puts("\r\n");
            continue;
        }
        if (*ep == '\'' || *ep == '"') {
            char buf[STRLEN];
            parse_str(buf, STRLEN);
            fmt_puts(buf);
            continue;
        }
        rep = 1;
        if (*ep >= '0' && *ep <= '9') {
            rep = 0;
            while (*ep >= '0' && *ep <= '9') {
                rep = rep * 10 + *ep - '0';
                ep++;
            }
            skip_ws();
        }
        if (*ep == '(') {
            /* repeated group: expand by
               rescanning is complex; treat
               the group once per repeat by
               remembering its start */
            char *gstart;
            int r;
            ep++;
            gstart = ep;
            for (r = 0; r < rep; r++) {
                ep = gstart;
                /* inline one pass */
                while (*ep && *ep != ')') {
                    int rep2;
                    int w2;
                    skip_ws();
                    if (*ep == ',') {
                        ep++;
                        continue;
                    }
                    if (*ep == '\'' ||
                        *ep == '"') {
                        char buf[STRLEN];
                        parse_str(buf, STRLEN);
                        fmt_puts(buf);
                        continue;
                    }
                    rep2 = 1;
                    if (*ep >= '0' &&
                        *ep <= '9') {
                        rep2 = 0;
                        while (*ep >= '0' &&
                               *ep <= '9') {
                            rep2 = rep2 * 10 +
                                   *ep - '0';
                            ep++;
                        }
                    }
                    w2 = 0;
                    if (*ep == 'I' ||
                        *ep == 'F' ||
                        *ep == 'A' ||
                        *ep == 'X') {
                        int kind;
                        kind = *ep;
                        ep++;
                        while (*ep >= '0' &&
                               *ep <= '9') {
                            w2 = w2 * 10 +
                                 *ep - '0';
                            ep++;
                        }
                        if (*ep == '.') {
                            ep++;
                            while (*ep >= '0' &&
                                   *ep <= '9')
                                ep++;
                        }
                        while (rep2 > 0) {
                            rep2--;
                            if (kind == 'X') {
                                int k;
                                for (k = 0;
                                     k < (w2 ? w2
                                             : 1);
                                     k++)
                                    fmt_putc(' ');
                            } else if (vi <
                                       fmt_nval) {
                                if (kind == 'A')
                                    fmt_puts(
                                      fmt_strs[vi]);
                                else
                                    fmt_int(
                                      fmt_vals[vi],
                                      w2);
                                vi++;
                            }
                        }
                    } else if (*ep)
                        ep++;
                }
            }
            if (*ep == ')')
                ep++;
            continue;
        }
        w = 0;
        d = 0;
        if (*ep == 'I' || *ep == 'F' ||
            *ep == 'A' || *ep == 'X') {
            int kind;
            kind = *ep;
            ep++;
            while (*ep >= '0' && *ep <= '9') {
                w = w * 10 + *ep - '0';
                ep++;
            }
            if (*ep == '.') {
                ep++;
                while (*ep >= '0' &&
                       *ep <= '9') {
                    d = d * 10 + *ep - '0';
                    ep++;
                }
            }
            while (rep > 0) {
                rep--;
                if (kind == 'X') {
                    int k;
                    for (k = 0; k < (w ? w : 1);
                         k++)
                        fmt_putc(' ');
                } else if (vi < fmt_nval) {
                    if (kind == 'A') {
                        int l;
                        l = s_len(fmt_strs[vi]);
                        fmt_puts(fmt_strs[vi]);
                        if (w > l) {
                            int k;
                            for (k = 0;
                                 k < w - l; k++)
                                fmt_putc(' ');
                        }
                    } else if (kind == 'F') {
                        int iw;
                        iw = w - d - 1;
                        if (iw < 1)
                            iw = 1;
                        fmt_int(fmt_vals[vi], iw);
                        fmt_putc('.');
                        {
                            int k;
                            for (k = 0; k < d; k++)
                                fmt_putc('0');
                        }
                    } else
                        fmt_int(fmt_vals[vi], w);
                    vi++;
                }
            }
        } else if (*ep)
            ep++;
    }
    fmtbuf[fmtlen] = 0;
    ep = save;
}
char *fort_find_fmt(int label)
{
    int i;
    for (i = 0; i < nfmt; i++)
        if (fmtlabel[i] == label)
            return fmttext[i];
    return 0;
}
/* parse a value list into fmt_vals/strs */
void fort_parse_value_list(void)
{
    char name[NAMELEN];
    fmt_nval = 0;
    for (;;) {
        char *save;
        skip_ws();
        if (*ep == 0 || fmt_nval >= 16)
            break;
        if (is_str_start()) {
            parse_str(fmt_strs[fmt_nval],
                      STRLEN);
            fmt_isstr[fmt_nval] = 1;
            fmt_vals[fmt_nval] = 0;
            fmt_nval++;
        } else {
            save = ep;
            read_name(name);
            skip_ws();
            if (name[0] && *ep != '(' &&
                *ep != '+' && *ep != '-' &&
                *ep != '*' && *ep != '/' &&
                *ep != '<' && *ep != '>' &&
                *ep != '=') {
                int i;
                i = find_var(name);
                if (i >= 0 && vtype[i] == 1) {
                    s_ncpy(fmt_strs[fmt_nval],
                           vsval[i], STRLEN);
                    fmt_isstr[fmt_nval] = 1;
                    fmt_vals[fmt_nval] = 0;
                } else {
                    fmt_vals[fmt_nval] =
                        get_ival(name, -1);
                    fmt_isstr[fmt_nval] = 0;
                    fmt_strs[fmt_nval][0] = 0;
                }
                fmt_nval++;
            } else {
                ep = save;
                fmt_vals[fmt_nval] =
                    parse_expr();
                fmt_isstr[fmt_nval] = 0;
                fmt_strs[fmt_nval][0] = 0;
                fmt_nval++;
            }
        }
        skip_ws();
        if (*ep == ',') {
            ep++;
            continue;
        }
        break;
    }
}
