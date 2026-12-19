/* tupl2.c - TUPL pad file loading.  Split
 * from tupl.c for CC's per-file relocation
 * cap, so the line buffer can be static
 * (a large local array rebooted on xmil).
 * See src/tupl.c. */
#define NULL 0
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_blk_read(int drv, int rec, char *buf);
#define MAXPAD 24
#define MAXACT 8
#define NAMELEN 13
#define BODYLEN 65
#define K_VALUE 0
#define K_EXPR 1
#define K_TEXT 2
extern char tupl_aname[MAXACT][NAMELEN];
extern char tupl_abody[MAXACT][BODYLEN];
extern int tupl_nact;
int tupl_s_len(char *s);
void tupl_s_cpy(char *d, char *s);
void tupl_s_ncpy(char *d, char *s, int n);
int tupl_is_name_char(int c);
int tupl_add_pad(char *name, int kind,
                 char *body);

#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
#define K_FWSEC 0xE90B
#define K_FWLEN 0xE909
#define K_FWLOAD 0xE920
static char secbuf[256];
static int upcase(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
static int parse_name(char *file, char *name10,
                      int *drv)
{
    int i;
    int c;
    *drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    if (file[0] && upcase(file[1] & 255) == 'D' &&
        file[2] >= '0' && file[2] <= '9' &&
        file[3] == ':') {
        if (upcase(file[0] & 255) == 'F' &&
            file[2] == '0')
            *drv = 0;
        else if (upcase(file[0] & 255) == 'R' &&
                 file[2] == '0')
            *drv = 1;
        else
            return -1;
        file += 4;
    }
    if (file[0] == '/')
        file++;
    i = 0;
    while (file[i]) {
        c = file[i] & 255;
        if (i >= 10 || c <= 32 || c == '/' ||
            c == ':')
            return -1;
        name10[i] = upcase(c);
        i++;
    }
    if (i == 0)
        return -1;
    while (i < 10) {
        name10[i] = ' ';
        i++;
    }
    return 0;
}
static void set_namebuf(char *name10)
{
    int i;
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, name10[i] & 255);
}
static int legacy_load(char *file, char *buf,
                       int cap)
{
    static char name10[10];
    int drv;
    int old;
    int ent;
    int rec;
    int left;
    int len;
    int i;
    if (parse_name(file, name10, &drv) < 0)
        return -1;
    old = __cc_peek(K_CURDRV);
    set_namebuf(name10);
    __cc_poke(K_CURDRV, drv);
    ent = 0;
    if (__cc_fs_begin() == 0)
        ent = __cc_fs_find();
    __cc_poke(K_CURDRV, old);
    if (ent == 0)
        return -1;
    rec = __cc_peek16(ent + 10);
    left = __cc_peek16(ent + 12);
    len = 0;
    while (left > 0 && len < cap - 1) {
        int n;
        if (__cc_blk_read(drv, rec, secbuf) != 0)
            break;
        rec++;
        n = left > 256 ? 256 : left;
        if (n > cap - 1 - len)
            n = cap - 1 - len;
        for (i = 0; i < n; i++) {
            buf[len] = secbuf[i];
            len++;
        }
        left -= n;
    }
    buf[len] = 0;
    return len;
}
static char filebuf[2048];
static int filelen;
static int filepos;

static int next_line(char *line, int cap)
{
    int i;
    if (filepos >= filelen)
        return 0;
    i = 0;
    while (filepos < filelen &&
           filebuf[filepos] != '\n' && i < cap - 1)
        line[i++] = filebuf[filepos++];
    while (filepos < filelen &&
           filebuf[filepos] != '\n')
        filepos++;
    if (filepos < filelen)
        filepos++;
    line[i] = 0;
    return 1;
}

int tupl_load_pads(char *file)
{
    static char line[160];
    char name[NAMELEN];
    char *p;
    int i;
    int kind;
    filelen = legacy_load(file, filebuf, 2048);
    if (filelen < 0)
        return -1;
    filepos = 0;
    while (next_line(line, sizeof(line))) {
        i = tupl_s_len(line);
        while (i > 0 && line[i - 1] == '\r')
            line[--i] = 0;
        p = line;
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p == 0 || *p == ';')
            continue;
        if (*p == '@') {
            p++;
            i = 0;
            while (tupl_is_name_char(*p) &&
                   i < NAMELEN - 1)
                name[i++] = *p++;
            name[i] = 0;
            while (*p == ' ' || *p == '\t')
                p++;
            if (tupl_nact >= MAXACT || name[0] == 0)
                return -1;
            tupl_s_cpy(tupl_aname[tupl_nact], name);
            tupl_s_ncpy(tupl_abody[tupl_nact], p, BODYLEN);
            tupl_nact++;
            continue;
        }
        i = 0;
        while (tupl_is_name_char(*p) && i < NAMELEN - 1)
            name[i++] = *p++;
        name[i] = 0;
        while (*p == ' ' || *p == '\t')
            p++;
        if (name[0] == 0)
            return -1;
        if (p[0] == ':' && p[1] == '=') {
            kind = K_EXPR;
            p += 2;
        } else if (p[0] == '~' && p[1] == '=') {
            kind = K_TEXT;
            p += 2;
        } else if (p[0] == '=') {
            kind = K_VALUE;
            p += 1;
        } else {
            return -1;
        }
        while (*p == ' ' || *p == '\t')
            p++;
        if (tupl_add_pad(name, kind, p) < 0)
            return -1;
    }
    return 0;
}

