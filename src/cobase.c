/* cobase.c - COBASE: OUROBase tiny database, C
 * version for CC (see docs/programs/cobase.md).
 * The Scheme version OBASE (src/obase.scm) stays
 * beside it; the .OB table format is identical
 * both ways.  B31: .tables (root directory
 * scan), S-expression input, SQL/dBASE syntax
 * switching, MEMO/BLOB side files, .import and
 * .browse (CALC) live in cobase3.c.
 *
 * One table = one file NAME.OB; NAME is a
 * file-specification path (descriptor and
 * directories allowed, B14) whose final
 * component is 1..12 chars without a dot.  First
 * line is the column names, then one record per
 * line, fields separated by single spaces, LF
 * line ends, values without spaces or commas.
 *
 * Table cap 2048 bytes (header + all rows, LF
 * included): TOSD/FS1 writes through CFIO are
 * staged in RAM with a 2048-byte cap
 * (src/cfio.z80 STAGE_MAX; the 2049th byte is
 * refused), so a table inside the cap always
 * saves.  Inserts/updates past the cap are
 * refused with ERR big and change nothing.
 * At most 16 columns; rows are bounded only by
 * the byte cap.  The table is held in memory as
 * its serialized text and flushed to file on
 * .close/.quit/.open/.create, as in OBASE.
 *
 * I/O note: this file does NOT link the C
 * stdio library.  Measured 2026-12-16: ccrt
 * (5323) + this TU (8799) + stdio (10025, of
 * which 8265 is the FOPEN_MAX context
 * workspace) + printf (1867, pulled in by the
 * stdio.h prototypes) ends at 0xA562, past the
 * CFIO pool seat at 0x9000; even without printf
 * it ends at 0x9E17.  COBASE only ever needs
 * one file open at a time, so it calls the
 * CCRT CFIO/console entries directly, exactly
 * as src/stdio.c declares them, and links with
 * CCRT.OBJ alone.  The code is split into two
 * TUs (cobase.c + cobase2.c): one TU hit CC's
 * per-file relocation cap (827 measured) once
 * cmd_insert was extracted from the command
 * switch, where its tlen store was lost under
 * CC (read back as -2 on the emulator).
 * NOTE: no adjacent-literal concatenation in
 * this file; CC spins on it (measured). */
int __cc_conout(int c);
int __cc_getlin(char *buf, int max);
int __cc_cfio_open(char *name, int mode);
int __cc_cfio_close(void);
int __cc_cfio_getc(void);
int __cc_cfio_putc(int c);

#define TBL_MAX 2048

/* shared with cobase2.c */
extern int tlen;
extern int ncols;
extern int isopen;
extern int hend;
extern char tbl[];
int slen(char *s);
int seq(char *a, char *b);
int out(char *s);
int okmsg(void);
int nl(void);
void outnum(int n);
int errc(int code);
int bad_comma(char *s);
int flush(void);
int next_line(char *b, int pos, int len);
int field_eq(int s, int e, int idx, char *v);
int col_index(char *name);
int join_tok(char **tok, int start, int n, char *dst);
int cmd_create(char **tok, int ntok);
int do_open(char *name);
void print_line(int s, int e);
int cmd_update(char **tok);
int cmd_export(char *name);
int cmd_tables(void);
int cmd_memo(char **tok, int ntok);
int cmd_blob(char **tok, int ntok);
int cmd_import(char *name);
int cmd_browse(char **tok, int ntok);
int set_syntax(char *name);
int cobase_line(char *line);

#define TBL_MAX 2048
#define TOK_MAX 24
#define E_NOTBL 5
#define E_VALS 2
#define E_BIG 6
#define E_COL 3
#define E_DIR 9
#define E_Q 10
#define E_USAGE 11

/* Input line buffers are static, not stack:
 * with them in main's frame (the topmost frame
 * under the shell stack), the GETLIN history
 * commit through the pool-seat .HISTMOD module
 * corrupted the line state on xmil (measured
 * 2026-12-26: ".create apple a b" as the first
 * command failed ERR cols?, the header came
 * back garbled, and evicting .HISTMOD first --
 * any CFIO open -- made the same session work;
 * an image padded past the 0x9000 seat, which
 * overwrites the .HISTMOD magic at load, also
 * worked).  Static buffers sit in the image,
 * below every service stack. */
static char linebuf[128];
static char copybuf[128];

static char *cmdpool = ".create\0.open\0.close\0.insert\0.select\0.update\0.delete\0.tables\0.export\0.help\0.quit\0.syntax\0.memo\0.blob\0.browse\0.import";

static int cmd_insert(char **tok, int ntok)
{
    int i, n, nc, len;
    nc = ncols;
    if (ntok - 1 != nc)
        return errc(E_VALS);
    n = nc - 1;
    for (i = 0; i < nc; i++) {
        if (!tok[1 + i][0] || bad_comma(tok[1 + i]))
            return errc(E_VALS);
        n = n + slen(tok[1 + i]);
    }
    len = tlen;
    if (len + n + 1 > TBL_MAX)
        return errc(E_BIG);
    join_tok(tok, 1, nc, tbl + len);
    tbl[len + n] = '\n';
    tlen = len + n + 1;
    tbl[tlen] = 0;
    return out("1\r\n");
}


static char *arity = "\0\2\1\0\0\5\3\1\2\1\1\2\0\0\0\2";

/* run one input line; return 1 to quit.
 * Command index is the cmdpool order. */
int dot_command(char *line)
{
    char *tok[TOK_MAX];
    char *p;
    char *b;
    int ntok, i, cmd, n, nc, len;
    int pos, e, cnt, ci, r, w;
    ntok = i = 0;
    p = line;
    while (*p) {
        while (*p == ' ' || *p == '\t' ||
               *p == '\r' || *p == '\n')
            p++;
        if (*p == 0)
            break;
        if (ntok < TOK_MAX)
            tok[ntok++] = p;
        while (*p && *p != ' ' && *p != '\t' &&
               *p != '\r' && *p != '\n')
            p++;
        if (*p)
            *p++ = 0;
    }
    if (ntok == 0)
        return 0;
    cmd = -1;
    p = cmdpool;
    for (i = 0; i < 16; i++) {
        if (seq(tok[0], p))
            cmd = i;
        p += slen(p) + 1;
    }
    if (cmd < 0 ||
        (arity[cmd] && ntok != arity[cmd]) ||
        (cmd == 0 && ntok < 2))
        return errc(E_Q);
    if (cmd >= 2 && cmd <= 6 && !isopen)
        return errc(E_NOTBL);
    switch (cmd) {
    case 0:                     /* .create */
        return cmd_create(tok, ntok);
    case 1:                     /* .open */
        return do_open(tok[1]) && okmsg();
    case 2:                     /* .close */
        if (flush()) {
            isopen = tlen = 0;
            return okmsg();
        }
        return 0;
    case 3:                     /* .insert */
        return cmd_insert(tok, ntok);

    case 4:                     /* .select */
        ci = -1;
        if (ntok == 3)
            ci = col_index(tok[1]);
        if (ntok != 1 && ci < 0)
            return errc(E_USAGE);
        b = tbl;
        len = tlen;
        pos = hend;
        print_line(0, pos - 1);
        cnt = 0;
        while (pos < len) {
            e = next_line(b, pos, len);
            if (ci < 0 || field_eq(pos, e, ci, tok[2])) {
                print_line(pos, e);
                cnt++;
            }
            pos = e + 1;
        }
        outnum(cnt);
        return out(" rows\r\n");
    case 5:                     /* .update */
        return cmd_update(tok);
    case 6:                     /* .delete */
        ci = col_index(tok[1]);
        if (ci < 0)
            return errc(E_COL);
        b = tbl;
        len = tlen;
        cnt = 0;
        w = r = hend;
        while (r < len) {
            e = next_line(b, r, len);
            if (field_eq(r, e, ci, tok[2])) {
                cnt++;
            } else {
                for (i = r; i <= e; i++)
                    b[w++] = b[i];
            }
            r = e + 1;
        }
        tlen = w;
        b[w] = 0;
        outnum(cnt);
        return nl();
    case 7:                     /* .tables */
        return cmd_tables();
    case 8:                     /* .export */
        return cmd_export(tok[1]);
    case 9:                     /* .help */
        return out(".create N c.. .open N .insert v..
.select [c v] .update/.delete
.tables .export/.import/.browse N
.memo/.blob put get del list info
.syntax dot/sexp/sql/dbase .close .quit
");
    case 11:                    /* .syntax */
        return set_syntax(tok[1]);
    case 12:                    /* .memo */
        return cmd_memo(tok, ntok);
    case 13:                    /* .blob */
        return cmd_blob(tok, ntok);
    case 14:                    /* .browse */
        return cmd_browse(tok, ntok);
    case 15:                    /* .import */
        return cmd_import(tok[1]);
    default:                    /* .quit */
        return 1;
    }
}

int main(int argc, char **argv)
{
    char *line;
    char *copy;
    int n;
    int i;
    int r;
    if (argc >= 1 && argv[0][0] == '-' &&
        ((argv[0][1] == 'V' && argv[0][2] == 0) ||
         (argv[0][1] == '-' && argv[0][2] == 'v')))
        return out("COBASE (C VERSION)\r\n");
    if (argc > 1 ||
        (argc == 1 && argv[0][0] == '-')) {
        out("USAGE: COBASE [-V] [NAME]\r\n");
        return 1;
    }
    /* single-open CFIO (cap 1, no workspace);
     * an older CFIO is single-open anyway */
    line = linebuf;
    copy = copybuf;
    out("COBASE OUROBase .help\r\n");
    if (argc == 1 && do_open(argv[0]))
        okmsg();
    for (;;) {
        out("obase> ");
        n = __cc_getlin(line, 127);
        if (n < 0) {
            flush();
            return out("BYE\r\n");
        }
        line[n] = 0;
        for (i = 0; i <= n; i++)
            copy[i] = line[i];
        r = cobase_line(copy);
        if (r < 0)
            r = dot_command(line);
        if (r) {
            flush();
            return out("BYE\r\n");
        }
    }
}
