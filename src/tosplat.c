/* tosplat.c - TOS (X1) platform layer for CC.
 *
 * Written in the CC subset so CC compiles it itself.
 * The machine-touching primitives are the __cc_*
 * helpers appended to ccrt.z80 (fixed 0x4000 base;
 * the TOSOBJ asm path has no internal relocation).
 *
 * Big buffers (89,088 bytes) live in EMM when the
 * overlay preload (ccovl.c) could reserve an extent
 * holding every overlay plus the buffers; GRAM is
 * then not touched at all, so JCON / GRAM RAMDISK
 * can stay resident.  Without such an extent the
 * buffers fall back to GRAM (48 KB, one bank):
 * port = ((8 + (off >> 11)) << 11) | (off & 2047).
 * On turbo-class machines the storage bank is the
 * non-display bank (screen-mode port 1FD0h bit4
 * access / bit3 display, GWDRV form), selected and
 * restored around every byte access; on a stock X1
 * the display bank is the storage and the plane is
 * hidden by the palette convention (spec 2.11), so
 * the screen is not garbled while compiling.
 * GRAM ownership is the GRAMST cell arbitration
 * (spec 13.4) with token 'C': another owner (JCON
 * 'J', RAMDISK GRAM backing 'R', ...) makes pf_init
 * fail in GRAM mode.  main() below releases ownership
 * and hides the plane on every exit path, including
 * -V and usage errors (cc_main calls pf_init first).
 * Cold file open/close code lives in toscold.c (an
 * overlay TU) to keep the resident image in cap;
 * the read/write state below stays resident.
 *
 * Files follow the common file specification
 * (docs/file-specification.md): an optional FD0:/RD0:
 * descriptor, hierarchical paths with components of
 * up to 16 chars and a total of up to 127 chars,
 * '/' as the only separator, explicit refusal past
 * every limit (never silent truncation).  On an FS2
 * volume the path resolves through the common FSMOD
 * services (FS2_PATH/ALLOC/COMMIT, spec 3.7.2, with
 * the ENV per-drive cwd, spec 3.7.4); on a ver.0 /
 * legacy volume the legacy shell services (spec
 * 11.1) resolve root names of 1..10 chars and
 * hierarchy is refused explicitly.  Without a
 * descriptor the shell current drive (cur_drv cell)
 * is used; the cell is restored after each legacy
 * service call, so an explicit prefix does not
 * change the shell drive.  RD1:, /DEV/* and the
 * dd-mmap segment descriptors (SG0: etc.) are
 * refused explicitly here (empty cells in the spec
 * matrix; stdio programs reach them through CFIO).
 * Between ALLOC and COMMIT nothing here touches the
 * kernel NAMEBUF/DIRBUF/IDXBUF/fw_* cells or FSMPB
 * except the documented re-sync at COMMIT.
 *
 * Output is capped at 65535 bytes (the legacy entry
 * size is LE16): pf_write_close commits what fits
 * and returns -1 past the cap or past the reserved
 * extent.  Input is a single preprocessed file
 * (CPP does the including now), so the read state
 * is one sector buffer with no save slots.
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
#define K_GRAMST 0xE6F0

static unsigned int region_base[6] =
    {0, 20480, 32768, 35840, 41984, 44032};
static int gram_held;

/* EMM big-buffer placement, decided by the overlay
   preload in ccovl.c before cc_main runs: per-region
   24-bit start addresses (lo16 + hi byte). */
extern int cc_big_emm;
extern unsigned int cc_big_lo[];
extern char cc_big_hi[];
int __ovl_big_get(int lo, int hi);
int __ovl_big_put(int lo, int hi, int v);

int big_get(int region, int idx)
{
    unsigned int lo;
    if (cc_big_emm) {
        lo = cc_big_lo[region];
        return __ovl_big_get((int)(lo + idx),
            (cc_big_hi[region] & 255) +
            (lo > 65535 - idx ? 1 : 0));
    }
    return __cc_gram_get(
        (int)(region_base[region] + idx));
}

void big_put(int region, int idx, int v)
{
    unsigned int lo;
    if (cc_big_emm) {
        lo = cc_big_lo[region];
        __ovl_big_put((int)(lo + idx),
            (cc_big_hi[region] & 255) +
            (lo > 65535 - idx ? 1 : 0), v & 255);
        return;
    }
    __cc_gram_put((int)(region_base[region] + idx),
                  v & 255);
}

void pf_con_putc(int c)
{
    __cc_conout(c & 255);
}

static void set_limits(int emm)
{
    if (emm) {
        pp_max = PP_MAX_EMM;
        code_max = CODE_MAX_EMM;
        data_max = DATA_MAX_EMM;
        pool_max = POOL_MAX_EMM;
        label_max = MAXLABEL_EMM;
        reloc_max = MAXRELOC_EMM;
    } else {
        pp_max = PP_MAX;
        code_max = CODE_MAX;
        data_max = DATA_MAX;
        pool_max = POOL_MAX;
        label_max = MAXLABEL;
        reloc_max = MAXRELOC;
    }
}

int pf_init(void)
{
    if (__cc_svc_check() != 0)
        return -1;
    if (cc_big_emm) {
        /* EMM buffers: GRAM stays with its owner
           (JCON etc.), no GRAMST token taken. */
        set_limits(1);
        return 0;
    }
    set_limits(0);
    if (gram_held)
        return 0;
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

/* ---- file reading (single input file) */
int rd_open;
int rd_drv[1];
int rd_rec[1];
unsigned int rd_left[1];
int rd_pos[1];
int rd_len[1];
char rd_buf[256];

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

/* ---- file writing (streaming ALLOC/COMMIT) ---- */
int wr_open;
int wr_drv;
int wr_rec;
int wr_sec_left;
int wr_reserved;
int wr_pos;
int wr_err;
unsigned int wr_total;
char wr_name10[10];
int wr_fs2;
char wr_name16[16];
char wr_buf[256];

void wr_flush(void)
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
