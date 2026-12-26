/* cobase3.c - COBASE B31 extensions, part 1:
 * .tables (directory scan), MEMO/BLOB side
 * files (NAME.MEM / NAME.BLB), .import
 * (CSV -> table) and .browse (export + one-way
 * chain to CALC on the CSV; CALC's argument
 * form imports a .CSV argument, and CALC exit
 * returns to the shell -- the image must stay
 * below the CFIO pool seat, so there is no room
 * for the returning-exec stub; OBASE browses
 * returning).  S-expression input and SQL /
 * dBASE syntax switching are in cobase4.c.
 * Split from cobase.c/cobase2.c for CC's
 * per-file relocation cap.  The .OB format is
 * unchanged; side files are new files beside
 * the table, so old readers/writers keep
 * working on the table itself (they simply do
 * not see NAME.MEM / NAME.BLB). */
int __cc_cfio_open(char *name, int mode);
int __cc_cfio_close(void);
int __cc_cfio_getc(void);
int __cc_peek(int addr);
int __cc_peek16(int addr);
int __cc_blk_read(int drv, int rec, char *buf);
int __cc_exec_stub(int drv, int start, int size,
                   int load, char *args);

#define TBL_MAX 2048
#define E_NAME 0
#define E_VALS 2
#define E_NOTBL 5
#define E_BIG 6
#define E_FILE 8
#define E_DIR 9
#define E_Q 10
#define E_MEMO 12

extern int tlen;
extern int isopen;
extern char tbl[];
extern char tname[];
int slen(char *s);
int seq(char *a, char *b);
int out(char *s);
int okmsg(void);
int nl(void);
void outnum(int n);
int errc(int code);
int flush(void);
int ok_name(char *n);
void fname(char *buf, char *name, int ext);
int write_bytes(char *fn, char *buf, int len,
                int csv);
int validate_tbl(int n);
void set_open(char *name);
int export_as(char *name, char *outname);
int load_file(char *name);
int dot_command(char *line);

/* side-file buffer shares tbl: memo/blob
 * flush the open table first and reload it
 * afterwards (see side_begin/side_end) */
#define mbuf tbl

int upc(int c);
int kw(char *t, char *w);

/* ---- root directory scan (.tables, and
 * PATHRUN lookup for .browse) ---- */

static int print_ob(char *name, int len)
{
    int i;
    if (len < 4)
        return 0;
    if (name[len - 3] != '.' ||
        upc(name[len - 2] & 255) != 'O' ||
        upc(name[len - 1] & 255) != 'B')
        return 0;
    name[len - 3] = 0;
    out(name);
    nl();
    return 1;
}

#define DIRBUF 0xE500
static int f_drv;
static int f_start;
static int f_size;
static int f_load;

/* one entry: print it (.tables) or match want
 * and record its extent (.browse) */
static int scan_ent(int ent, int maxlen,
                    char *want, int fs2)
{
    char name[18];
    int len;
    int j;
    if (__cc_peek(ent) == 0)
        return 0;
    if (fs2 && (__cc_peek(ent + 16) & 1))
        return 0;               /* subdirectory */
    len = maxlen;
    while (len > 0 &&
           (__cc_peek(ent + len - 1) == ' ' ||
            __cc_peek(ent + len - 1) == 0))
        len--;
    for (j = 0; j < len; j++)
        name[j] = __cc_peek(ent + j);
    name[len] = 0;
    if (!want)
        return print_ob(name, len);
    if (!seq(name, want))
        return 0;
    if (fs2) {
        f_load = __cc_peek16(ent + 18);
        f_start = __cc_peek16(ent + 20);
        f_size = __cc_peek16(ent + 24);
    } else {
        f_start = __cc_peek16(ent + 10);
        f_size = __cc_peek16(ent + 12);
        f_load = __cc_peek16(ent + 14);
    }
    return 1;
}

/* scan the current drive root; want=0 prints
 * *.OB table names.  Returns the count, or -1
 * when the directory is unreadable.  FS2
 * (FS1 ver.1) walks the root TDIR chain
 * directly (the TASH glob shape), no ENUM
 * service call into the driver seat. */
static int scan_root(char *want)
{
    int drv;
    int cnt;
    int blk;
    int guard;
    int i;
    drv = __cc_peek(0xE904) == 1 ? 1 : 0;
    f_drv = drv;
    cnt = 0;
    if (__cc_blk_read(drv, drv ? 9 : 41,
                      (char *)DIRBUF) == 0 &&
        __cc_peek(DIRBUF) == 'T' &&
        __cc_peek(DIRBUF + 1) == 'O' &&
        __cc_peek(DIRBUF + 2) == 'S' &&
        __cc_peek(DIRBUF + 3) == '1') {
        blk = __cc_peek16(DIRBUF + 12);
        guard = 128;
        while (blk > 0 && guard > 0) {
            guard--;
            if (__cc_blk_read(drv, blk,
                              (char *)DIRBUF) != 0)
                break;
            if (__cc_peek(DIRBUF) != 'T' ||
                __cc_peek(DIRBUF + 1) != 'D' ||
                __cc_peek(DIRBUF + 2) != 'I' ||
                __cc_peek(DIRBUF + 3) != 'R')
                break;
            for (i = 0; i < 7; i++) {
                cnt += scan_ent(
                    DIRBUF + 32 + i * 32, 16,
                    want, 1);
                if (want && cnt)
                    return cnt;
            }
            if (__cc_peek16(DIRBUF + 6) != 0)
                break;
            blk = __cc_peek16(DIRBUF + 4);
        }
        return cnt;
    }
    /* flat TOSD / FS1 ver.0 / legacy root */
    blk = drv ? 0 : 32;
    if (__cc_blk_read(drv, blk,
                      (char *)DIRBUF) != 0 ||
        __cc_peek(DIRBUF) != 'T' ||
        __cc_peek(DIRBUF + 1) != 'O' ||
        __cc_peek(DIRBUF + 2) != 'S' ||
        __cc_peek(DIRBUF + 3) != 'D')
        return -1;
    guard = __cc_peek(DIRBUF + 5) & 255;
    if (guard == 0)
        guard = 1;
    if (guard > 8)
        guard = 8;
    for (i = 0; i < guard; i++) {
        int off;
        if (i > 0 &&
            __cc_blk_read(drv, blk + i,
                          (char *)DIRBUF) != 0)
            break;
        off = i == 0 ? 16 : 0;
        for (; off + 16 <= 256; off += 16) {
            cnt += scan_ent(DIRBUF + off, 10,
                            want, 0);
            if (want && cnt)
                return cnt;
        }
    }
    return cnt;
}

int cmd_tables(void)
{
    int cnt;
    cnt = scan_root(0);
    if (cnt < 0)
        return errc(E_DIR);
    if (cnt == 0)
        out("(none)\r\n");
    return 0;
}

/* ---- side files: MEMO / BLOB / import ---- */

/* mbuf is tbl, so a side-file operation flushes
 * the open table, uses the buffer, then reloads
 * the table.  side_begin: 1 ok. */
static int side_begin(void)
{
    return flush();
}
static void side_end(void)
{
    if (isopen && load_file(tname) != 0)
        isopen = 0;
}

/* read fn into buf (cap bytes); 0 ok (*len set),
 * 1 absent, 3 over cap */
static int read_raw(char *fn, char *buf, int cap,
                    int *len)
{
    int c;
    int n;
    if (!__cc_cfio_open(fn, 'r'))
        return 1;
    n = 0;
    while ((c = __cc_cfio_getc()) >= 0) {
        if (n >= cap) {
            __cc_cfio_close();
            return 3;
        }
        buf[n++] = c;
    }
    __cc_cfio_close();
    buf[n] = 0;
    *len = n;
    return 0;
}

/* MEMO file: lines "ID text" (text may hold
 * spaces and commas), whole file capped at
 * 2048 bytes like the table (CFIO staging). */
static int memo_load(int *len)
{
    char fn[64];
    int r;
    fname(fn, tname, 2);
    r = read_raw(fn, mbuf, TBL_MAX, len);
    if (r == 1) {
        *len = 0;
        mbuf[0] = 0;
        return 0;
    }
    return r;
}

static int memo_save(int len)
{
    char fn[64];
    fname(fn, tname, 2);
    if (!write_bytes(fn, mbuf, len, 0))
        return errc(E_FILE);
    return okmsg();
}

/* find ID's line in mbuf[0..len); returns the
 * line start or -1, *end = past the LF */
static int memo_find(char *id, int len, int *end)
{
    int pos;
    int e;
    int i;
    int idlen;
    idlen = slen(id);
    pos = 0;
    while (pos < len) {
        e = pos;
        while (e < len && mbuf[e] != '\n')
            e++;
        if (e - pos > idlen &&
            mbuf[pos + idlen] == ' ') {
            for (i = 0; i < idlen; i++)
                if (mbuf[pos + i] != id[i])
                    break;
            if (i == idlen) {
                *end = e < len ? e + 1 : e;
                return pos;
            }
        }
        pos = e + 1;
    }
    return -1;
}

static int memo_remove(char *id, int len)
{
    int s;
    int e;
    int i;
    s = memo_find(id, len, &e);
    if (s < 0)
        return len;
    for (i = e; i < len; i++)
        mbuf[s + i - e] = mbuf[i];
    len -= e - s;
    mbuf[len] = 0;
    return len;
}

static int memo_body(char **tok, int ntok)
{
    int len;
    int r;
    int s;
    int e;
    int i;
    if (!isopen)
        return errc(E_NOTBL);
    if (ntok < 2)
        return errc(E_Q);
    if (kw(tok[1], "LIST")) {
        if ((r = memo_load(&len)) != 0)
            return errc(E_BIG);
        s = 0;
        i = 0;
        while (s < len) {
            e = s;
            while (e < len && mbuf[e] != ' ' &&
                   mbuf[e] != '\n')
                e++;
            mbuf[e] = 0;
            out(mbuf + s);
            nl();
            i++;
            while (e < len && mbuf[e] != '\n')
                e++;
            s = e + 1;
        }
        if (i == 0)
            out("(none)\r\n");
        return 0;
    }
    if (ntok < 3 || slen(tok[2]) > 16)
        return errc(E_Q);
    if ((r = memo_load(&len)) != 0)
        return errc(E_BIG);
    if (kw(tok[1], "GET")) {
        s = memo_find(tok[2], len, &e);
        if (s < 0)
            return errc(E_MEMO);
        mbuf[e - 1] = 0;
        out(mbuf + s + slen(tok[2]) + 1);
        return nl();
    }
    if (kw(tok[1], "DEL")) {
        s = memo_find(tok[2], len, &e);
        len = memo_remove(tok[2], len);
        {
            char fn[64];
            fname(fn, tname, 2);
            if (!write_bytes(fn, mbuf, len, 0))
                return errc(E_FILE);
        }
        outnum(s >= 0 ? 1 : 0);
        return nl();
    }
    if (kw(tok[1], "PUT")) {
        if (ntok < 4)
            return errc(E_VALS);
        len = memo_remove(tok[2], len);
        /* append "ID text...\n" */
        e = slen(tok[2]) + 1;
        for (i = 3; i < ntok; i++)
            e += slen(tok[i]) + 1;
        if (len + e > TBL_MAX)
            return errc(E_BIG);
        for (i = 0; tok[2][i]; i++)
            mbuf[len++] = tok[2][i];
        for (i = 3; i < ntok; i++) {
            int j;
            mbuf[len++] = ' ';
            for (j = 0; tok[i][j]; j++)
                mbuf[len++] = tok[i][j];
        }
        mbuf[len++] = '\n';
        mbuf[len] = 0;
        return memo_save(len);
    }
    return errc(E_Q);
}

static int blob_body(char **tok, int ntok)
{
    char fn[64];
    int len;
    int r;
    if (!isopen)
        return errc(E_NOTBL);
    if (ntok < 2)
        return errc(E_Q);
    fname(fn, tname, 3);
    if (kw(tok[1], "INFO")) {
        r = read_raw(fn, mbuf, TBL_MAX, &len);
        if (r == 1)
            return errc(E_FILE);
        if (r == 3)
            return errc(E_BIG);
        outnum(len);
        return nl();
    }
    if (ntok != 3 || slen(tok[2]) > 63)
        return errc(E_Q);
    if (kw(tok[1], "PUT")) {
        r = read_raw(tok[2], mbuf, TBL_MAX, &len);
        if (r == 1)
            return errc(E_FILE);
        if (r == 3)
            return errc(E_BIG);
        if (!write_bytes(fn, mbuf, len, 0))
            return errc(E_FILE);
        outnum(len);
        return nl();
    }
    if (kw(tok[1], "GET")) {
        r = read_raw(fn, mbuf, TBL_MAX, &len);
        if (r == 1)
            return errc(E_FILE);
        if (r == 3)
            return errc(E_BIG);
        if (!write_bytes(tok[2], mbuf, len, 0))
            return errc(E_FILE);
        outnum(len);
        return nl();
    }
    return errc(E_Q);
}

int cmd_memo(char **tok, int ntok)
{
    int r;
    if (!side_begin())
        return 0;
    r = memo_body(tok, ntok);
    side_end();
    return r;
}

int cmd_blob(char **tok, int ntok)
{
    int r;
    if (!side_begin())
        return 0;
    r = blob_body(tok, ntok);
    side_end();
    return r;
}

/* .import NAME: NAME.CSV -> table NAME (the
 * .export inverse; commas become spaces, the
 * result is validated like .open and flushed
 * to NAME.OB at once). */
int cmd_import(char *name)
{
    char fn[64];
    int len;
    int r;
    int i;
    if (!ok_name(name))
        return errc(E_NAME);
    if (!flush())
        return 0;
    fname(fn, name, 1);
    r = read_raw(fn, tbl, TBL_MAX, &len);
    if (r == 1)
        return errc(E_FILE);
    if (r == 3) {
        isopen = 0;
        return errc(E_BIG);
    }
    for (i = 0; i < len; i++)
        if (tbl[i] == ',')
            tbl[i] = ' ';
    /* normalize CR / final LF like load_file */
    r = 0;
    for (i = 0; i < len; i++)
        if (tbl[i] != '\r')
            tbl[r++] = tbl[i];
    len = r;
    if (len == 0 || tbl[len - 1] != '\n') {
        if (len >= TBL_MAX) {
            isopen = 0;
            return errc(E_BIG);
        }
        tbl[len++] = '\n';
    }
    tbl[len] = 0;
    if (validate_tbl(len) != 0) {
        isopen = 0;
        return errc(E_FILE);
    }
    set_open(name);
    if (!flush())
        return 0;
    return okmsg();
}

/* .browse [NAME]: export NAME.CSV and chain
 * to CALC on it through PATHRUN (CALC imports
 * a .CSV argument at startup).  NAME must be a
 * bare base name of at most 6 chars so
 * NAME.CSV fits CALC's 10-char name field.
 * This is a one-way chain: COBASE's image must
 * end below the 0x9000 CFIO pool seat, so the
 * returning-exec snapshot (rexec, ~4.3KB) does
 * not fit beside the other B31 extensions;
 * OBASE's .browse does return.  Edit in CALC,
 * export with /E, then .import back here. */
int cmd_browse(char **tok, int ntok)
{
    char *name;
    char arg[32];
    char upper[16];
    int i;
    int len;
    if (ntok > 2)
        return errc(E_Q);
    name = ntok == 2 ? tok[1] :
        (isopen ? tname : 0);
    if (!name)
        return errc(E_NOTBL);
    if (!ok_name(name) || slen(name) > 6)
        return errc(E_NAME);
    for (i = 0; name[i]; i++)
        if (name[i] == '/' || name[i] == ':')
            return errc(E_NAME);
    if (scan_root("PATHRUN") <= 0)
        return errc(E_FILE);
    /* CALC folds its argument to upper case:
     * export the CSV under the upper-case name
     * so the file it opens is the file written */
    for (i = 0; name[i]; i++)
        upper[i] = name[i] >= 'a' &&
            name[i] <= 'z' ? name[i] - 32 : name[i];
    upper[i] = 0;
    export_as(name, upper);
    if (!flush())
        return 0;
    len = 0;
    arg[len++] = '-';
    arg[len++] = 'x';
    arg[len++] = ' ';
    arg[len++] = 'C';
    arg[len++] = 'A';
    arg[len++] = 'L';
    arg[len++] = 'C';
    arg[len++] = ' ';
    for (i = 0; upper[i]; i++)
        arg[len++] = upper[i];
    arg[len++] = '.';
    arg[len++] = 'C';
    arg[len++] = 'S';
    arg[len++] = 'V';
    arg[len] = 0;
    out("CALC ");
    out(arg + 8);
    nl();
    /* never returns on success */
    __cc_exec_stub(f_drv, f_start, f_size,
                   f_load, arg);
    return errc(E_FILE);
}
