/* cobase2.c - COBASE helpers and table I/O.
 * Split from cobase.c: one TU hit CC's
 * relocation cap (827, measured 2026-12-16)
 * once cmd_insert was extracted from the
 * command switch.  See the cobase.c header
 * for the format and design notes. */
int __cc_conout(int c);
int __cc_cfio_open(char *name, int mode);
int __cc_cfio_close(void);
int __cc_cfio_getc(void);
int __cc_cfio_putc(int c);

#define TBL_MAX 2048
#define COL_MAX 16
#define TOK_MAX 24

/* error codes, in pool order */
#define E_NAME 0
#define E_COLS 1
#define E_VALS 2
#define E_COL 3
#define E_ARGS 4
#define E_NOTBL 5
#define E_BIG 6
#define E_EXISTS 7
#define E_FILE 8
#define E_DIR 9
#define E_Q 10
#define E_USAGE 11
#define E_MEMO 12

int tlen;
int ncols;
char tname[64];
int isopen;
int hend;        /* header line length + LF */
/* tbl last: with the big array first, CC placed
 * the following globals past the module SIZE
 * (measured 2026-12-16: hend at 8865, SIZE 8860)
 * and tlen stores were lost on the emulator */
char tbl[TBL_MAX + 1];

char *errpool = "ERR name?\r\n\0ERR cols?\r\n\0ERR vals?\r\n\0ERR col?\r\n\0ERR args?\r\n\0ERR no tbl\r\n\0ERR big\r\n\0ERR exists\r\n\0ERR file?\r\n\0ERR dir?\r\n\0ERR ?\r\n\0ERR usage\r\n\0ERR memo?\r\n";

int slen(char *s)
{
    int n;
    n = 0;
    while (s[n])
        n++;
    return n;
}

int seq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return a[i] == b[i];
}

/* returns 0, for "return out(...)" sites */
int out(char *s)
{
    while (*s)
        __cc_conout(*s++ & 255);
    return 0;
}

int okmsg(void)
{
    return out("ok\r\n");
}

int nl(void)
{
    return out("\r\n");
}

void outnum(int n)
{
    if (n >= 10)
        outnum(n / 10);
    __cc_conout('0' + n % 10);
}

/* returns 0, for "return errc(...)" sites */
int errc(int code)
{
    char *p;
    p = errpool;
    while (code-- > 0) {
        while (*p)
            p++;
        p++;
    }
    return out(p);
}

int bad_char(char *s, char *set)
{
    int i, j;
    for (i = 0; s[i]; i++)
        for (j = 0; set[j]; j++)
            if (s[i] == set[j])
                return 1;
    return 0;
}

int bad_comma(char *s)
{
    return bad_char(s, ",");
}

/* Table spec (B14): a file-specification path
 * whose final component is the table base name
 * (1..12 chars, no dot, so NAME.OB / NAME.CSV
 * stay within the 16-char component cap).
 * Components are at most 16 chars, the whole
 * spec at most 59 chars (CFIO name cap 63 minus
 * ".CSV").  A descriptor, when present, is the
 * usual ?D<digit>: form; CFIO resolves it and
 * refuses unknown devices.  Backslash and
 * wildcards are refused, never truncated. */
int ok_name(char *n)
{
    int len;
    int i;
    int comp;
    int last;
    len = slen(n);
    if (len < 1 || len > 59)
        return 0;
    if (bad_char(n, "\\*?"))
        return 0;
    comp = 0;
    last = 0;
    for (i = 0; i < len; i++) {
        if (n[i] == '/') {
            if (comp == 0 && i != 0 &&
                n[i - 1] != ':')
                return 0;
            comp = 0;
            last = i + 1;
        } else if (n[i] == ':') {
            if (i != 3 || comp != 3)
                return 0;
            comp = 0;
            last = i + 1;
        } else {
            comp++;
            if (comp > 16)
                return 0;
        }
    }
    if (comp < 1 || comp > 12)
        return 0;
    for (i = last; i < len; i++)
        if (n[i] == '.')
            return 0;
    return 1;
}

/* build "NAME.OB" (ext 0) / ".CSV" (1) /
 * ".MEM" (2) / ".BLB" (3) in buf[64] */
void fname(char *buf, char *name, int ext)
{
    char *e;
    int i;
    i = 0;
    while (*name)
        buf[i++] = *name++;
    e = ".OB\0.CSV\0.MEM\0.BLB";
    while (ext-- > 0) {
        while (*e)
            e++;
        e++;
    }
    while (*e)
        buf[i++] = *e++;
    buf[i] = 0;
}

/* write len bytes of buf to file fn (spaces
 * become commas when csv); 1 ok, 0 fail */
int write_bytes(char *fn, char *buf,
                       int len, int csv)
{
    int i, bad, c;
    if (!__cc_cfio_open(fn, 'w'))
        return 0;
    for (i = bad = 0; i < len; i++) {
        c = buf[i] & 255;
        if (csv && c == ' ')
            c = ',';
        bad += __cc_cfio_putc(c) < 0;
    }
    bad += __cc_cfio_close() != 0;
    return !bad;
}

int flush(void)
{
    char fn[64];
    if (!isopen)
        return 1;
    fname(fn, tname, 0);
    return write_bytes(fn, tbl, tlen, 0) ||
           errc(E_FILE);
}

/* index of the LF ending the line at pos */
int next_line(char *b, int pos, int len)
{
    while (pos < len && b[pos] != '\n')
        pos++;
    return pos;
}

/* load NAME.OB into tbl, normalized (CR before
 * LF/EOF dropped, final LF added) and validated.
 * Returns 0 ok (tlen/ncols/hend set), 1 no such
 * file (tbl untouched), 2 bad format, 3 over
 * the cap (tbl clobbered on 2/3). */
int load_file(char *name)
{
    char fn[64];
    char *b;
    int c, n, r, pos, e, i, fields, nc;
    fname(fn, name, 0);
    if (!__cc_cfio_open(fn, 'r'))
        return 1;
    b = tbl;
    n = r = 0;
    while ((c = __cc_cfio_getc()) >= 0) {
        if (c == '\r')
            continue;       /* CRLF normalized */
        if (n >= TBL_MAX) {
            r = 3;
            break;
        }
        b[n++] = c;
    }
    __cc_cfio_close();
    if (r != 0)
        return r;
    if (n == 0)
        return 2;
    if (b[n - 1] != '\n') {
        if (n >= TBL_MAX)
            return 3;
        b[n++] = '\n';
    }
    b[n] = 0;
    return validate_tbl(n) ? 2 : 0;
}

/* validate tbl[0..n) as a table (LF-ended);
 * 0 ok (tlen/ncols/hend set), 2 bad format */
int validate_tbl(int n)
{
    char *b;
    int pos, e, i, fields, nc, c;
    b = tbl;
    nc = pos = 0;
    while (pos < n) {
        e = next_line(b, pos, n);
        fields = 1;
        for (i = pos; i < e; i++) {
            c = b[i] & 255;
            if (c == ',' || c == 127 || c < 32)
                return 2;
            fields += c == ' ';
        }
        if (pos == 0) {
            if ((nc = fields) > COL_MAX)
                return 2;
            hend = e + 1;
        } else if (fields != nc)
            return 2;
        pos = e + 1;
    }
    tlen = n;
    ncols = nc;
    return 0;
}

/* bounds of field idx in line [s,e) */
void field_bounds(int s, int e, int idx,
                         int *pfs, int *pfe)
{
    char *b;
    int i, f;
    b = tbl;
    i = s;
    f = 0;
    while (f < idx) {
        while (i < e && b[i] != ' ')
            i++;
        i++;        /* skip the space */
        f++;
    }
    *pfs = i;
    while (i < e && b[i] != ' ')
        i++;
    *pfe = i;
}

int field_eq(int s, int e, int idx, char *v)
{
    char *b;
    int fs, fe, c, r;
    b = tbl;
    field_bounds(s, e, idx, &fs, &fe);
    c = b[fe];
    b[fe] = 0;
    r = seq(b + fs, v);
    b[fe] = c;
    return r;
}

int col_index(char *name)
{
    int i;
    for (i = 0; i < ncols; i++)
        if (field_eq(0, hend - 1, i, name))
            return i;
    return -1;
}

void set_open(char *name)
{
    int i;
    i = 0;
    while (name[i]) {
        tname[i] = name[i];
        i++;
    }
    tname[i] = 0;
    isopen = 1;
}

/* join tok[start..start+n) with spaces into dst;
 * return the length (no LF, no NUL) */
int join_tok(char **tok, int start, int n,
                    char *dst)
{
    int i, j, len;
    for (i = len = 0; i < n; i++) {
        if (i > 0)
            dst[len++] = ' ';
        for (j = 0; tok[start + i][j]; j++)
            dst[len++] = tok[start + i][j];
    }
    return len;
}

int cmd_create(char **tok, int ntok)
{
    char fn[64];
    int i, n, nc;
    if (!ok_name(tok[1]))
        return errc(E_NAME);
    if ((nc = ntok - 2) < 1 || nc > COL_MAX)
        return errc(E_COLS);
    for (i = 0; i < nc; i++)
        if (!tok[2 + i][0] || bad_comma(tok[2 + i]))
            return errc(E_COLS);
    fname(fn, tok[1], 0);
    if (__cc_cfio_open(fn, 'r')) {
        __cc_cfio_close();
        return errc(E_EXISTS);
    }
    if (!flush())
        return 0;
    /* old table is flushed; tbl is ours now */
    n = join_tok(tok, 2, nc, tbl);
    tbl[n] = '\n';
    hend = n + 1;
    tlen = hend;
    tbl[tlen] = 0;
    if (!write_bytes(fn, tbl, tlen, 0)) {
        isopen = 0;
        return errc(E_FILE);
    }
    ncols = nc;
    set_open(tok[1]);
    return okmsg();
}

int do_open(char *name)
{
    int r;
    if (!ok_name(name))
        return errc(E_NAME);
    if (!flush())
        return 0;
    if ((r = load_file(name)) != 0) {
        if (r != 1)
            isopen = 0; /* clobbered; file is safe */
        return errc(r == 1 ? E_NOTBL :
                    r == 3 ? E_BIG : E_FILE);
    }
    set_open(name);
    return 1;
}

void print_line(int s, int e)
{
    char *b;
    int c;
    b = tbl;
    c = b[e];
    b[e] = 0;
    out(b + s);
    b[e] = c;
    nl();
}

/* separate function: inline in the command
 * switch, the tlen store after the row copy
 * was lost under CC (tlen read back as -2,
 * measured 2026-12-16 on the emulator) */
int cmd_update(char **tok)
{
    char *b;
    int ci, wi, pos, e, cnt, newlen, len;
    int fs, fe, diff, i;
    ci = col_index(tok[1]);
    wi = col_index(tok[3]);
    if (ci < 0 || wi < 0 || !tok[2][0] ||
        bad_comma(tok[2]))
        return errc(E_ARGS);
    /* flush first: if the edit would pass the
     * cap, the table is restored by reloading */
    if (!flush())
        return 0;
    b = tbl;
    len = tlen;
    newlen = slen(tok[2]);
    cnt = 0;
    pos = hend;
    while (pos < len) {
        e = next_line(b, pos, len);
        if (field_eq(pos, e, wi, tok[4])) {
            field_bounds(pos, e, ci, &fs, &fe);
            diff = newlen - (fe - fs);
            if (len + diff > TBL_MAX) {
                if (load_file(tname) != 0)
                    isopen = 0;
                return errc(E_BIG);
            }
            if (diff > 0) {
                for (i = len - 1; i >= fe; i--)
                    b[i + diff] = b[i];
            } else if (diff < 0) {
                for (i = fe; i < len; i++)
                    b[i + diff] = b[i];
            }
            for (i = 0; i < newlen; i++)
                b[fs + i] = tok[2][i];
            len += diff;
            b[len] = 0;
            e += diff;
            cnt++;
        }
        pos = e + 1;
    }
    tlen = len;
    outnum(cnt);
    return nl();
}

/* export table name to outname.CSV (the two
 * differ for .browse: CALC folds its argument
 * to upper case, so the CSV it opens must be
 * the upper-case name even for a lower-case
 * table, measured 2026-12-26) */
int export_as(char *name, char *outname)
{
    char fn[64];
    int ok, r;
    if (!ok_name(name))
        return errc(E_NAME);
    fname(fn, outname, 1);
    if (isopen && seq(name, tname)) {
        /* from memory, as OBASE does; the .OB
         * file itself is not flushed here */
        ok = write_bytes(fn, tbl, tlen, 1);
    } else {
        /* load the other table, write it, then
         * reload the open one (flushed first) */
        if (!flush())
            return 0;
        if ((r = load_file(name)) != 0) {
            if (isopen && load_file(tname) != 0)
                isopen = 0;
            return errc(r == 1 ? E_NOTBL :
                    r == 3 ? E_BIG : E_FILE);
        }
        ok = write_bytes(fn, tbl, tlen, 1);
        if (isopen && load_file(tname) != 0)
            isopen = 0;
    }
    if (!ok)
        return errc(E_FILE);
    out(fn);
    return out("\r\nok\r\n");
}

int cmd_export(char *name)
{
    return export_as(name, name);
}

/* fixed token counts per command (cmdpool
 * order); 0 = variadic (.create/.insert/.select) */
