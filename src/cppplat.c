/* cppplat.c - TOS (X1) platform layer for CPP.
 *
 * Written in the CC subset so CC compiles it
 * itself (after a CPP pass).  The machine-touching
 * primitives are the __cc_* helpers in ccrt.z80;
 * CPP links the truncated ccrt_cc runtime (the
 * CFIO/signal/exec tail is library-only), so it
 * needs no .CFIO, no GRAM/EMM big buffers and no
 * overlay files: a plain program-seat command.
 *
 * Files are TOSD root files through the legacy
 * shell services (spec 11.1), exactly as CC's
 * platform layer (tosplat.c + toscold.c, from
 * which this file is derived): FS_BEGIN + FS_FIND
 * + sector reads for input, FS_ALLOC
 * (reserve-max) + sector writes + FS_COMMIT for
 * output, so the output streams far past the
 * CFIO 2048-byte staging cap that stdio writes
 * have on TOSD/FS1 media.  On a ver.1 volume this
 * resolves in the root (spec 3.7.2 compat), so
 * names are 1..10 chars and subdirectories are
 * not reachable; both are refused, never
 * truncated.  An optional FD0:/RD0: prefix (and
 * one leading '/' for the root) selects the
 * drive; without it the shell current drive
 * (cur_drv cell) is used, and the cell is
 * restored after each service call.  Between
 * ALLOC and COMMIT nothing here touches the
 * kernel NAMEBUF/DIRBUF/IDXBUF/fw_* cells except
 * the documented re-sync at COMMIT.
 *
 * Output is capped at 65535 bytes (the legacy
 * entry size is LE16): pf_write_close commits
 * what fits and returns -1 past the cap or past
 * the reserved extent.  Include nesting
 * (depth <= 4) is served by copying the whole
 * read state, sector buffer included, into
 * per-slot storage.  Input "-" is the console,
 * line-cooked through GETLIN (echo and editing
 * apply; an empty line ends it, lines are at
 * most 127 chars): only the main input can be
 * "-", an #include always names a file.  The
 * stdin line buffer is separate from the sector
 * buffers, so an include from a "-" main input
 * leaves the pending stdin line untouched. */
#include "cpp.h"

/* ccrt.z80 helpers */
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_poke16(int addr, int val);
int __cc_conout(int c);
int __cc_getlin(char *buf, int max);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_fs_alloc(int flags, int *out);
int __cc_fs_commit(void);
int __cc_blk_read(int drv, int rec, char *buf);
int __cc_blk_write(int drv, int rec, char *buf);
int __cc_gram_get(int off);
int __cc_gram_put(int off, int val);
int __cc_gram_probe(void);
int __cc_gram_hide(void);

/* kernel shared cells (X1, spec 2.2 / 11.1) */
#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
#define K_FWLEN 0xE909
#define K_FWSEC 0xE90B
#define K_FWLOAD 0xE920
#define K_GRAMST 0xE6F0

void pf_con_putc(int c)
{
    __cc_conout(c & 255);
}

int main(int argc, char **argv)
{
    return cpp_main(argc, argv);
}

/* ---- file reading (state 0 = current, 1..4 saved;
   rd_drv -1 = stdin) */
static int rd_open;
static int rd_drv[5];
static int rd_rec[5];
static unsigned int rd_left[5];
static int rd_pos[5];
static int rd_len[5];
static char rd_buf[256];
static char stdin_line[130];

int pf_read_getc(void)
{
    int n;
    if (!rd_open)
        return -1;
    if (rd_drv[0] < 0) {
        if (rd_pos[0] >= rd_len[0]) {
            n = __cc_getlin(stdin_line, 127);
            if (n <= 0)
                return -1;
            stdin_line[n] = 10;
            rd_len[0] = n + 1;
            rd_pos[0] = 0;
        }
        return stdin_line[rd_pos[0]++] & 255;
    }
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

/* ---- file writing (GRAM-buffered) ----
   The output is buffered in GRAM (48 KB) and
   only allocated/written/committed at close.
   Streaming ALLOC -> sector writes -> COMMIT
   cannot work for a preprocessor: between ALLOC
   and COMMIT no other FS service may be used
   (spec 3.7.3), but CPP opens the main input and
   every #include in exactly that window, and the
   FS module's pending state lives where a
   caller-side save/restore cannot reach it.
   Measured 2026-12-17: the committed entry
   pointed one record before the data written.
   CC's own pf_write streams safely only because
   it opens nothing between ALLOC and COMMIT.
   GRAM is claimed with the same GRAMST token
   CC uses ('C'); if another owner holds it
   (JCON, GRAM RAMDISK) file output is refused
   and stdout remains available.  The 48 KB cap
   is above what CC can read back (31,744 bytes
   in EMM mode). */
static int wr_open;
static int wr_drv;
static int wr_err;
static unsigned int wr_total;
static char wr_name10[10];
static char wr_buf[256];

void pf_write_putc(int c)
{
    if (!wr_open)
        return;
    if (wr_total < 49152)
        __cc_gram_put((int)wr_total, c & 255);
    else
        wr_err = 1;
    if (wr_total < 65536)
        wr_total++;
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

static void rd_copy(int dst, int src)
{
    rd_drv[dst] = rd_drv[src];
    rd_rec[dst] = rd_rec[src];
    rd_left[dst] = rd_left[src];
    rd_pos[dst] = rd_pos[src];
    rd_len[dst] = rd_len[src];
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
        /* One shared sector buffer (the per-slot
           copies cost 1 KB of image): re-read the
           sector the saved state was in the middle
           of.  rd_rec already points past it. */
        if (rd_drv[0] >= 0 && rd_len[0] > 0 &&
            rd_pos[0] < rd_len[0])
            __cc_blk_read(rd_drv[0], rd_rec[0] - 1,
                          rd_buf);
    }
}

int pf_read_open(char *name)
{
    char name10[10];
    int drv;
    int old;
    int ent;
    if (name[0] == '-' && name[1] == 0) {
        rd_drv[0] = -1;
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
    if (ent != 0) {
        rd_drv[0] = drv;
        rd_rec[0] = __cc_peek16(ent + 10);
        rd_left[0] = (unsigned int)__cc_peek16(ent + 12);
    }
    if (ent == 0)
        return -1;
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
    drv = cur_drive();
    if (parse_name(name, wr_name10, &drv) != 0)
        return -1;
    /* claim GRAM (tosplat pf_init protocol) */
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
    __cc_gram_probe();
    __cc_gram_hide();
    __cc_poke(K_GRAMST + 2, 1);
    wr_drv = drv;
    wr_err = 0;
    wr_total = 0;
    wr_open = 1;
    return 0;
}

int pf_write_close(void)
{
    int old;
    int out[2];
    int rec;
    int left;
    int i;
    int bad;
    unsigned int pos;
    if (!wr_open)
        return -1;
    bad = wr_err || wr_total > 49152;
    old = __cc_peek(K_CURDRV);
    set_namebuf(wr_name10);
    __cc_poke(K_CURDRV, wr_drv);
    __cc_fs_begin();
    __cc_fs_find();
    set_namebuf(wr_name10);
    __cc_poke16(K_FWSEC, 0);    /* reserve-max */
    __cc_poke16(K_FWLOAD, 0);
    out[0] = 0;
    out[1] = 0;
    if (__cc_fs_alloc(0, out) != 0) {
        __cc_poke(K_CURDRV, old);
        bad = 1;
    } else {
        __cc_poke(K_CURDRV, old);
        rec = out[0];
        left = out[1];
        pos = 0;
        while (pos < wr_total && pos < 49152) {
            for (i = 0; i < 256; i++) {
                if (pos + i < wr_total)
                    wr_buf[i] =
                        __cc_gram_get((int)(pos + i));
                else
                    wr_buf[i] = 0;
            }
            if (left <= 0 ||
                __cc_blk_write(wr_drv, rec,
                               wr_buf) != 0) {
                bad = 1;
                break;
            }
            rec++;
            left--;
            pos += 256;
        }
        old = __cc_peek(K_CURDRV);
        set_namebuf(wr_name10);
        __cc_poke(K_CURDRV, wr_drv);
        __cc_poke16(K_FWLEN,
                    wr_total > 49152 ? 49152
                                     : (int)wr_total);
        __cc_poke16(K_FWLOAD, 0);
        if (__cc_fs_commit() != 0)
            bad = 1;
        __cc_poke(K_CURDRV, old);
    }
    wr_open = 0;
    __cc_gram_hide();
    if (__cc_peek(K_GRAMST) == 'C') {
        __cc_poke(K_GRAMST, 0);
        __cc_poke(K_GRAMST + 1, 0);
        __cc_poke(K_GRAMST + 2, 0);
    }
    return bad ? -1 : 0;
}
