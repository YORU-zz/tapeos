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
 * file-service contract. */
#include "cc.h"

int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_poke16(int addr, int val);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_fs_alloc(int flags, int *out);
int __cc_fs_commit(void);

/* kernel shared cells (X1, spec 2.2 / 11.1) */
#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
#define K_FWLEN 0xE909
#define K_FWSEC 0xE90B
#define K_FWLOAD 0xE920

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
extern char wr_buf[];
void wr_flush(void);

/* Parse a TOSD root name into name10 (space padded,
   upper case).  *drv in: default drive, out: chosen
   drive.  Returns 0 or -1. */
static int upcase(int c)
{
    if (c >= 'a' && c <= 'z')
        return c - 32;
    return c;
}

static int parse_name(char *name, char *name10,
                      int *drv)
{
    int i;
    int c;
    /* drive prefix ?D<digit>: ; only FD0:/RD0: live */
    if (name[0] && upcase(name[1] & 255) == 'D' &&
        name[2] >= '0' && name[2] <= '9' &&
        name[3] == ':') {
        if (upcase(name[0] & 255) == 'F' &&
            name[2] == '0')
            *drv = 0;
        else if (upcase(name[0] & 255) == 'R' &&
                 name[2] == '0')
            *drv = 1;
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
        name10[i] = upcase(c);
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
    int d;
    d = __cc_peek(K_CURDRV);
    return d == 1 ? 1 : 0;
}

static void set_namebuf(char *name10)
{
    int i;
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, name10[i] & 255);
}

static void rd_copy(int dst, int src)
{
    int i;
    rd_drv[dst] = rd_drv[src];
    rd_rec[dst] = rd_rec[src];
    rd_left[dst] = rd_left[src];
    rd_pos[dst] = rd_pos[src];
    rd_len[dst] = rd_len[src];
    for (i = 0; i < 256; i++)
        rd_buf[dst * 256 + i] = rd_buf[src * 256 + i];
}

void pf_read_save(int slot)
{
    if (slot >= 0 && slot < 4)
        rd_copy(slot + 1, 0);
}

void pf_read_restore(int slot)
{
    if (slot >= 0 && slot < 4) {
        rd_copy(0, slot + 1);
        rd_open = 1;
    }
}

int pf_read_open(char *name)
{
    char name10[10];
    int drv;
    int old;
    int ent;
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
    wr_open = 1;
    return 0;
}

int pf_write_close(void)
{
    int old;
    int commit_len;
    int flushed;
    int bad;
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
