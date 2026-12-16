/* tosplat.c - TOS (X1) platform layer for CC.
 *
 * Written in the CC subset so CC compiles it itself.
 * The machine-touching primitives are the __cc_*
 * helpers appended to ccrt.z80 (fixed 0x4000 base;
 * the TOSOBJ asm path has no internal relocation).
 *
 * Big buffers live in GRAM (48 KB, one bank):
 * port = ((8 + (off >> 11)) << 11) | (off & 2047).
 * On turbo-class machines the storage bank is the
 * non-display bank (screen-mode port 1FD0h bit4
 * access / bit3 display, GWDRV form), selected and
 * restored around every byte access; on a stock X1
 * the display bank is the storage and the plane is
 * hidden by the palette convention (spec 2.11), so
 * the screen is not garbled while compiling.
 * Ownership is the GRAMST cell arbitration
 * (spec 13.4) with token 'C': another owner (JCON
 * 'J', RAMDISK GRAM backing 'R', ...) makes pf_init
 * fail.  main() below releases ownership and hides
 * the plane on every exit path, including -V and
 * usage errors (cc_main calls pf_init first).
 *
 * Files are TOSD root files through the legacy shell
 * services (spec 11.1): FS_BEGIN + FS_FIND + sector
 * reads for input, FS_ALLOC (reserve-max) + sector
 * writes + FS_COMMIT for output.  On a ver.1 volume
 * this resolves in the root (spec 3.7.2 compat), so
 * names are 1..10 chars and subdirectories are not
 * reachable; both are refused, never truncated.
 * An optional FD0:/RD0: prefix (and one leading '/'
 * for the root) selects the drive; without it the
 * shell current drive (cur_drv cell) is used.  The
 * cell is restored after each service call, so an
 * explicit prefix does not change the shell drive.
 * Between ALLOC and COMMIT nothing here touches the
 * kernel NAMEBUF/DIRBUF/IDXBUF/fw_* cells except
 * the documented re-sync at COMMIT.
 *
 * Output is capped at 65535 bytes (the legacy entry
 * size is LE16): pf_write_close commits what fits
 * and returns -1 past the cap or past the reserved
 * extent.  Include nesting (depth <= 4) is served by
 * copying the whole read state, sector buffer
 * included, into per-slot storage.
 */
#include "cc.h"

/* compiler tables (BSS; about 8.2 KB) */
int sym_name[MAXSYM];
int sym_type[MAXSYM];
int sym_off[MAXSYM];
int sym_val[MAXSYM];
char sym_kind[MAXSYM];
char sym_scope[MAXSYM];
char sym_flags[MAXSYM];
char ty_kind[MAXTYPE];
int ty_base[MAXTYPE];
int ty_size[MAXTYPE];
int ty_count[MAXTYPE];
int st_name[MAXSTRUCT];
int st_size[MAXSTRUCT];
int st_fstart[MAXSTRUCT];
int st_fcount[MAXSTRUCT];
char st_union[MAXSTRUCT];
int fld_name[MAXFIELD];
int fld_type[MAXFIELD];
int fld_off[MAXFIELD];
int fld_bit[MAXFIELD];

/* ccrt.z80 helpers */
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_poke16(int addr, int val);
int __cc_conout(int c);
int __cc_gram_probe(void);
int __cc_gram_get(int off);
int __cc_gram_put(int off, int val);
int __cc_gram_hide(void);
int __cc_svc_check(void);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_fs_alloc(int flags, int *out);
int __cc_fs_commit(void);
int __cc_blk_read(int drv, int rec, char *buf);
int __cc_blk_write(int drv, int rec, char *buf);

/* kernel shared cells (X1, spec 2.2 / 11.1) */
#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
#define K_FWLEN 0xE909
#define K_FWSEC 0xE90B
#define K_FWLOAD 0xE920
#define K_GRAMST 0xE6F0

static unsigned int region_base[6] =
    {0, 20480, 32768, 35840, 41984, 44032};
static int gram_held;

int big_get(int region, int idx)
{
    unsigned int off;
    off = region_base[region] + idx;
    return __cc_gram_get((int)off);
}

void big_put(int region, int idx, int v)
{
    unsigned int off;
    off = region_base[region] + idx;
    __cc_gram_put((int)off, v & 255);
}

void pf_con_putc(int c)
{
    __cc_conout(c & 255);
}

int pf_init(void)
{
    if (gram_held)
        return 0;
    if (__cc_svc_check() != 0)
        return -1;
    /* GRAMST signature "GR" at +3/+4; absent means
       boot garbage, initialise to free (spec 13.4) */
    if (__cc_peek(K_GRAMST + 3) != 'G' ||
        __cc_peek(K_GRAMST + 4) != 'R') {
        __cc_poke(K_GRAMST, 0);
        __cc_poke(K_GRAMST + 1, 0);
        __cc_poke(K_GRAMST + 2, 0);
        __cc_poke(K_GRAMST + 3, 'G');
        __cc_poke(K_GRAMST + 4, 'R');
    }
    if (__cc_peek(K_GRAMST) != 0 &&
        __cc_peek(K_GRAMST) != 'C')
        return -1;
    __cc_poke(K_GRAMST, 'C');
    __cc_poke(K_GRAMST + 1, 1);
    __cc_poke(K_GRAMST + 2, 0);
    gram_held = 1;
    __cc_gram_probe();
    __cc_gram_hide();
    __cc_poke(K_GRAMST + 2, 1);
    return 0;
}

static void pf_cleanup(void)
{
    if (!gram_held)
        return;
    gram_held = 0;
    __cc_gram_hide();
    if (__cc_peek(K_GRAMST) == 'C') {
        __cc_poke(K_GRAMST, 0);
        __cc_poke(K_GRAMST + 1, 0);
        __cc_poke(K_GRAMST + 2, 0);
    }
}

int ovl_init(void);

int main(int argc, char **argv)
{
    int r;
    if (ovl_init() != 0)
        return 1;
    r = cc_main(argc, argv);
    pf_cleanup();
    return r;
}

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

/* ---- file reading (state 0 = current, 1..4 saved) */
static int rd_open;
static int rd_drv[5];
static int rd_rec[5];
static unsigned int rd_left[5];
static int rd_pos[5];
static int rd_len[5];
static char rd_buf[1280];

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

int pf_read_getc(void)
{
    int n;
    if (!rd_open)
        return -1;
    if (rd_pos[0] >= rd_len[0]) {
        if (rd_left[0] == 0)
            return -1;
        if (__cc_blk_read(rd_drv[0], rd_rec[0],
                          rd_buf) != 0) {
            rd_left[0] = 0;
            return -1;
        }
        rd_rec[0]++;
        n = rd_left[0] > 256 ? 256 : (int)rd_left[0];
        rd_left[0] -= n;
        rd_len[0] = n;
        rd_pos[0] = 0;
    }
    return rd_buf[rd_pos[0]++] & 255;
}

void pf_read_close(void)
{
    rd_open = 0;
}

/* ---- file writing (streaming ALLOC/COMMIT) ---- */
static int wr_open;
static int wr_drv;
static int wr_rec;
static int wr_sec_left;
static int wr_reserved;
static int wr_pos;
static int wr_err;
static unsigned int wr_total;
static char wr_name10[10];
static char wr_buf[256];

static void wr_flush(void)
{
    if (wr_err) {
        wr_pos = 0;
        return;
    }
    if (wr_sec_left <= 0) {
        wr_err = 1;
        wr_pos = 0;
        return;
    }
    if (__cc_blk_write(wr_drv, wr_rec, wr_buf) != 0) {
        wr_err = 1;
        wr_pos = 0;
        return;
    }
    wr_rec++;
    wr_sec_left--;
    wr_pos = 0;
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

void pf_write_putc(int c)
{
    if (!wr_open)
        return;
    if (wr_total < 65536)
        wr_total++;
    wr_buf[wr_pos++] = c & 255;
    if (wr_pos >= 256)
        wr_flush();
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
