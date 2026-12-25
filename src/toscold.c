/* toscold.c - cold half of the TOS platform layer
 * for CC: file open/close and name parsing, split
 * out of tosplat.c into an overlay TU so the
 * resident image stays within its 32,768-byte cap
 * (the EMM big-buffer support and larger tables
 * live in the resident part).  The hot paths
 * (pf_read_getc / pf_write_putc / big_get / big_put)
 * and all read/write state stay resident in
 * tosplat.c; only these once-per-file functions
 * ride the overlay seat.  Written in the CC subset
 * so CC compiles it itself.  See tosplat.c for the
 * file-specification contract: FS2 volumes resolve
 * hierarchical descriptor paths through the common
 * FSMOD services, ver.0/legacy volumes keep the
 * root 1..10-char legacy interface, and every
 * over-limit or unsupported form is refused
 * explicitly, never truncated. */
#include "cc.h"

int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_poke16(int addr, int val);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_fs_alloc(int flags, int *out);
int __cc_fs_commit(void);
extern char __cc_fs2_base[];
int __cc_fs2_path(int base);
int __cc_fs2_alloc(int base);
int __cc_fs2_commit(int base);
int __cc_env_cwd(int drv, char *out);
int __cc_minfo(int drv, char *buf);

/* kernel shared cells (X1, spec 2.2 / 11.1) */
#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
#define K_FWLEN 0xE909
#define K_FWSEC 0xE90B
#define K_FWLOAD 0xE920
#define K_PB 0xE9C0

/* resident state (tosplat.c) */
extern int rd_open;
extern int rd_drv[];
extern int rd_rec[];
extern unsigned int rd_left[];
extern int rd_pos[];
extern int rd_len[];
extern char rd_buf[];
extern int wr_open;
extern int wr_drv;
extern int wr_rec;
extern int wr_sec_left;
extern int wr_reserved;
extern int wr_pos;
extern int wr_err;
extern unsigned int wr_total;
extern char wr_name10[];
extern int wr_fs2;
extern char wr_name16[];
extern char wr_buf[];
void wr_flush(void);

static int upcase(int c)
{
    if (c >= 'a' && c <= 'z')
        return c - 32;
    return c;
}

/* spec_parse: validate a file specification against
 * docs/file-specification.md and pick the drive.
 * *drv in: default drive, out: chosen drive.
 * Returns the offset of the path part (past any
 * descriptor), or -1.  Rules: total <= 127 chars,
 * components 1..16 chars, '/' the only separator
 * (no empty components, no trailing '/'), no
 * backslash / colon / wildcard in a component, the
 * final component is not "." or "..".  Only FD0: /
 * RD0: / RD1: descriptors are accepted (RD1: B15,
 * 2026-12-26); HD0:, SG0: and every other
 * ?D<digit>: form is refused. */
static int spec_parse(char *name, int *drv)
{
    int i;
    int off;
    int comp;
    int c;
    i = 0;
    while (name[i])
        i++;
    if (i == 0 || i > 127)
        return -1;
    off = 0;
    if (name[0] && upcase(name[1] & 255) == 'D' &&
        name[2] >= '0' && name[2] <= '9' &&
        name[3] == ':') {
        if (upcase(name[0] & 255) == 'F' &&
            name[2] == '0')
            *drv = 0;
        else if (upcase(name[0] & 255) == 'R' &&
                 name[2] == '0')
            *drv = 1;
        else if (upcase(name[0] & 255) == 'R' &&
                 name[2] == '1')
            *drv = 2;
        else
            return -1;
        off = 4;
    }
    i = off;
    if (name[i] == '/')
        i++;
    if (!name[i])
        return -1;
    comp = 0;
    while (name[i]) {
        c = name[i] & 255;
        if (c == '/') {
            if (comp == 0)
                return -1;
            comp = 0;
            i++;
            if (!name[i])
                return -1;
            continue;
        }
        if (c <= 32 || c == 127 || c == '\\' ||
            c == ':' || c == '*' || c == '?')
            return -1;
        comp++;
        if (comp > 16)
            return -1;
        i++;
    }
    if (comp == 0)
        return -1;
    /* final component "." / ".." names a directory */
    i--;
    while (i > off && name[i] != '/')
        i--;
    if (name[i] == '/')
        i++;
    if (name[i] == '.' &&
        (name[i + 1] == 0 ||
         (name[i + 1] == '.' && name[i + 2] == 0)))
        return -1;
    return off;
}

/* Parse a TOSD root name into name10 (space padded,
 * upper case) for the legacy interface.  *drv in:
 * default drive, out: chosen drive.  Returns 0/-1. */
static int parse_name(char *name, char *name10,
                      int *drv)
{
    int i;
    int c;
    if (name[0] && upcase(name[1] & 255) == 'D' &&
        name[2] >= '0' && name[2] <= '9' &&
        name[3] == ':') {
        if (upcase(name[0] & 255) == 'F' &&
            name[2] == '0')
            *drv = 0;
        else if (upcase(name[0] & 255) == 'R' &&
                 name[2] == '0')
            *drv = 1;
        else if (upcase(name[0] & 255) == 'R' &&
                 name[2] == '1')
            *drv = 2;
        else
            return -1;
        name += 4;
    }
    if (name[0] == '/')
        name++;
    i = 0;
    while (name[i]) {
        c = name[i] & 255;
        if (i >= 10 || c <= 32 || c == 127 ||
            c == '/' || c == '\\' || c == ':')
            return -1;
        name10[i] = c;
        i++;
    }
    if (i == 0)
        return -1;
    while (i < 10)
        name10[i++] = ' ';
    return 0;
}

static int cur_drive(void)
{
    return __cc_peek(K_CURDRV);
}

static void set_namebuf(char *name10)
{
    int i;
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, name10[i] & 255);
}

/* is_fs2: the MINFO claim test (descriptor
 * generation 3 + flag bit1, spec 3.7.2).
 * MINFO reads the whole 256-byte directory
 * sector into buf (spec 3.6): the buffer must
 * be 256 bytes, not 32 -- the short buffer
 * overwrote the stack frame and return
 * addresses on every file open (2026-12-23,
 * same defect as cppplat.c). */
static int is_fs2(int drv)
{
    char buf[256];
    int i;
    for (i = 0; i < 16; i++) {
        if (__cc_minfo(drv, buf) == 0 &&
            buf[0] == 'T' && buf[1] == 'O' &&
            buf[2] == 'S' && buf[3] == 'D')
            return buf[4] == 3 &&
                (buf[14] & 2) != 0;
    }
    return -1;
}

static void pb_clear(void)
{
    int i;
    for (i = 0; i < 64; i++)
        __cc_poke(K_PB + i, 0);
}

/* pb_path: seed FSMPB for FS2_PATH on drv with that
 * drive's ENV cwd and resolve name.  Returns
 * __cc_fs2_path's 0 exists / 1 absent / -1 error. */
static int pb_path(char *name, int drv)
{
    char cwd[4];
    int i;
    pb_clear();
    __cc_poke(K_PB, drv);
    cwd[0] = 0;
    cwd[1] = 0;
    cwd[2] = 0;
    cwd[3] = 0;
    __cc_env_cwd(drv, cwd);
    for (i = 0; i < 4; i++)
        __cc_poke(K_PB + 18 + i, cwd[i] & 255);
    __cc_poke16(K_PB + 36, (int)name);
    return __cc_fs2_path((int)__cc_fs2_base);
}

int pf_read_open(char *name)
{
    char name10[10];
    int drv;
    int old;
    int ent;
    int r;
    drv = cur_drive();
    if (drv > 2 && !(name[0] &&
        upcase(name[1] & 255) == 'D' && name[3] == ':'))
        return -1;
    if (spec_parse(name, &drv) < 0)
        return -1;
    r = is_fs2(drv);
    if (r < 0)
        return -1;
    if (r) {
        r = pb_path(name, drv);
        if (r != 0)
            return -1;
        if (__cc_peek(K_PB + 1) & 2)
            return -1;
        if (__cc_peek16(K_PB + 28) != 0)
            return -1;
        rd_drv[0] = __cc_peek(K_PB);
        if (rd_drv[0] > 2)
            return -1;
        rd_rec[0] = __cc_peek16(K_PB + 22);
        rd_left[0] =
            (unsigned int)__cc_peek16(K_PB + 26);
        rd_pos[0] = 0;
        rd_len[0] = 0;
        rd_open = 1;
        return 0;
    }
    drv = cur_drive();
    if (parse_name(name, name10, &drv) != 0)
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
    rd_drv[0] = drv;
    rd_rec[0] = __cc_peek16(ent + 10);
    rd_left[0] = (unsigned int)__cc_peek16(ent + 12);
    rd_pos[0] = 0;
    rd_len[0] = 0;
    rd_open = 1;
    return 0;
}

void pf_read_close(void)
{
    rd_open = 0;
}

int pf_write_open(char *name)
{
    int drv;
    int old;
    int out[2];
    int r;
    int i;
    int parent[2];
    drv = cur_drive();
    if (drv > 2 && !(name[0] &&
        upcase(name[1] & 255) == 'D' && name[3] == ':'))
        return -1;
    if (spec_parse(name, &drv) < 0)
        return -1;
    r = is_fs2(drv);
    if (r < 0)
        return -1;
    if (r) {
        r = pb_path(name, drv);
        if (r < 0)
            return -1;
        if (r == 0 && (__cc_peek(K_PB + 1) & 2))
            return -1;
        for (i = 0; i < 16; i++)
            wr_name16[i] = __cc_peek(K_PB + 2 + i);
        parent[0] = __cc_peek16(K_PB + 18);
        parent[1] = __cc_peek16(K_PB + 20);
        pb_clear();
        __cc_poke(K_PB, drv);
        __cc_poke(K_PB + 1, 3);
        for (i = 0; i < 16; i++)
            __cc_poke(K_PB + 2 + i, wr_name16[i] & 255);
        __cc_poke16(K_PB + 18, parent[0]);
        __cc_poke16(K_PB + 20, parent[1]);
        if (__cc_fs2_alloc((int)__cc_fs2_base) != 0)
            return -1;
        wr_drv = drv;
        wr_rec = __cc_peek16(K_PB + 22);
        wr_sec_left = __cc_peek16(K_PB + 27);
        wr_reserved = wr_sec_left;
        wr_pos = 0;
        wr_err = 0;
        wr_total = 0;
        wr_fs2 = 1;
        wr_open = 1;
        return 0;
    }
    drv = cur_drive();
    if (parse_name(name, wr_name10, &drv) != 0)
        return -1;
    old = __cc_peek(K_CURDRV);
    set_namebuf(wr_name10);
    __cc_poke(K_CURDRV, drv);
    __cc_poke16(K_FWSEC, 0);    /* reserve-max */
    __cc_poke16(K_FWLOAD, 0);
    out[0] = 0;
    out[1] = 0;
    if (__cc_fs_alloc(0, out) != 0) {
        __cc_poke(K_CURDRV, old);
        return -1;
    }
    __cc_poke(K_CURDRV, old);
    wr_drv = drv;
    wr_rec = out[0];
    wr_sec_left = out[1];
    wr_reserved = out[1];
    wr_pos = 0;
    wr_err = 0;
    wr_total = 0;
    wr_fs2 = 0;
    wr_open = 1;
    return 0;
}

int pf_write_close(void)
{
    int old;
    int commit_len;
    int flushed;
    int bad;
    int i;
    if (!wr_open)
        return -1;
    if (wr_pos > 0) {
        while (wr_pos < 256)
            wr_buf[wr_pos++] = 0;
        wr_flush();
    }
    flushed = (wr_reserved - wr_sec_left) * 256;
    if (wr_err || wr_total > 65535) {
        commit_len = flushed;
        if (commit_len > 65535)
            commit_len = 65535;
        bad = 1;
    } else {
        commit_len = (int)wr_total;
        bad = 0;
    }
    if (wr_fs2) {
        for (i = 0; i < 16; i++)
            __cc_poke(K_PB + 2 + i, wr_name16[i] & 255);
        __cc_poke16(K_PB + 26, commit_len);
        __cc_poke16(K_PB + 28, 0);
        __cc_poke16(K_PB + 30, 0);
        if (__cc_fs2_commit((int)__cc_fs2_base) != 0)
            bad = 1;
        wr_open = 0;
        return bad ? -1 : 0;
    }
    old = __cc_peek(K_CURDRV);
    set_namebuf(wr_name10);
    __cc_poke(K_CURDRV, wr_drv);
    __cc_poke16(K_FWLEN, commit_len);
    __cc_poke16(K_FWLOAD, 0);
    if (__cc_fs_commit() != 0)
        bad = 1;
    __cc_poke(K_CURDRV, old);
    wr_open = 0;
    return bad ? -1 : 0;
}
