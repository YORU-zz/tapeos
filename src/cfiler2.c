/* cfiler2.c - CFILER file layer: directory
 * listing, copy, rename and delete on FD0:/RD0:
 * for FS2 (hierarchy), FS1 ver.0 (flat with free
 * index) and legacy flat volumes, mirroring the
 * TSCM primitives (dir-list) / (copy-file) /
 * (rename-file) / (delete-file) that FILER.SCM
 * rides, so the two filers behave the same on the
 * same disk.  FS2 goes through the common FSMOD
 * services (PATH/ENUM/ALLOC/COMMIT/DELETE/RENAME,
 * RST 08H 53h-5Dh); ver.0/legacy listing, rename
 * and delete work on the directory blocks
 * directly, and copy streams through the legacy
 * FS_ALLOC/FS_COMMIT services with no-reuse, so a
 * failure before COMMIT leaves the old destination
 * intact on every format.  Paths here are absolute
 * from the volume root ("/BIN/FOO", "/FOO"); on
 * ver.0/legacy only the root form is taken.
 * Foreign-format media (CP/M / FAT / Hu-BASIC)
 * are refused, as in FILER.SCM. */
#include "cfiler.h"
#include "rexec.h"

int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_poke16(int addr, int val);
int __cc_blk_read(int drv, int rec, char *buf);
int __cc_blk_write(int drv, int rec, char *buf);
int __cc_fs_find(void);
int __cc_fs_alloc(int flags, int *out);
int __cc_fs_commit(void);

#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
#define K_FWLEN 0xE909
#define K_FWSEC 0xE90B
#define K_FWLOAD 0xE920
#define K_PB 0xE9C0

char cf_names[CF_MAXENT][17];
int cf_recs[CF_MAXENT];
char cf_loadpg[CF_MAXENT];
char cf_isdir[CF_MAXENT];
int cf_nn;
int cf_trunc;

char cf_desc[256];
char cf_blkbuf[256];
static char enumbuf[384];

static int upcase(int c)
{
    if (c >= 'a' && c <= 'z')
        return c - 32;
    return c;
}

int cf_media(int drv)
{
    if (rx_minfo(drv, cf_desc) != 0)
        return CF_NONE;
    if ((cf_desc[4] & 255) >= 3 && (cf_desc[14] & 2))
        return CF_FS2;
    if (cf_desc[14] & ~3)
        return CF_RO;
    if (cf_desc[14] & 1)
        return CF_FS1;
    return CF_LEGACY;
}

/* ---- FS2 parameter block helpers ---- */

void cf_pb_clear(int drv)
{
    int i;
    for (i = 0; i < 64; i++)
        __cc_poke(K_PB + i, 0);
    __cc_poke(K_PB, drv);
}

/* PATH resolve with the root as base (paths here
 * are absolute).  Returns 0 exists, 1 absent,
 * -1 error; PB holds name/parent/flags and, when
 * present, start/size/load. */
int cf_pb_path(int drv, char *path)
{
    int r;
    /* No fs_begin here: the RST 08H veneer loads
     * the FS2 module on demand, and fs_begin after
     * a child run (rexec) crashes into the debug
     * stub on FS2 media (xmil, 2026-12-22). */
    cf_pb_clear(drv);
    __cc_poke16(K_PB + 36, (int)path);
    r = rx_svc(0x59);
    if (r < 256)
        return 0;       /* A = PB_FLAG on success */
    if (r == 256)
        return 1;
    return -1;
}

void cf_pb_save_name(char *dst)
{
    int i;
    for (i = 0; i < 16; i++)
        dst[i] = __cc_peek(K_PB + 2 + i) & 255;
}

void cf_pb_save_parent(int *dst)
{
    dst[0] = __cc_peek16(K_PB + 18);
    dst[1] = __cc_peek16(K_PB + 20);
}

void cf_pb_put_name(char *src)
{
    int i;
    for (i = 0; i < 16; i++)
        __cc_poke(K_PB + 2 + i, src[i] & 255);
}

void cf_pb_put_parent(int *src)
{
    __cc_poke16(K_PB + 18, src[0]);
    __cc_poke16(K_PB + 20, src[1]);
}

/* ---- ver.0 / legacy directory scan ---- */

int cf_dir_base(int drv)
{
    return drv ? 0 : 32;
}

static int dir_nblk(void)
{
    int n;
    n = cf_desc[5] & 255;
    if (n == 0)
        n = 1;
    if (n > 8)
        n = 8;
    return n;
}

/* bare root name of an absolute path, or 0 when
 * the path is not the root form / over 10 chars.
 * Fills name10 (space padded, upper case). */
int cf_bare_name(char *path, char *name10)
{
    int i;
    int c;
    if (path[0] != '/')
        return 0;
    path++;
    i = 0;
    while (path[i]) {
        c = path[i] & 255;
        if (i >= 10 || c <= 32 || c == 127 ||
            c == '/' || c == '\\' || c == ':')
            return 0;
        name10[i] = upcase(c);
        i++;
    }
    if (i == 0)
        return 0;
    while (i < 10)
        name10[i++] = ' ';
    return 1;
}

/* find a bare name in the directory blocks.
 * On success returns 1 and fills *blk/*off (the
 * block cf_blkbuf currently holds) and the entry
 * fields; 0 absent, -1 read error. */
int cf_find_bare(int drv, char *name10,
                     int *blk, int *off,
                     int *start, int *size,
                     int *load)
{
    int nblk;
    int b;
    int o;
    int i;
    nblk = dir_nblk();
    for (b = 0; b < nblk; b++) {
        if (__cc_blk_read(drv, cf_dir_base(drv) + b,
                          cf_blkbuf) != 0)
            return -1;
        o = b == 0 ? 16 : 0;
        for (; o + 16 <= 256; o += 16) {
            if (cf_blkbuf[o] == 0)
                continue;
            for (i = 0; i < 10; i++)
                if ((cf_blkbuf[o + i] & 255) !=
                    (name10[i] & 255))
                    break;
            if (i < 10)
                continue;
            *blk = b;
            *off = o;
            *start = (cf_blkbuf[o + 10] & 255) |
                ((cf_blkbuf[o + 11] & 255) << 8);
            *size = (cf_blkbuf[o + 12] & 255) |
                ((cf_blkbuf[o + 13] & 255) << 8);
            *load = (cf_blkbuf[o + 14] & 255) |
                ((cf_blkbuf[o + 15] & 255) << 8);
            return 1;
        }
    }
    return 0;
}

static int list_flat(int drv)
{
    int nblk;
    int b;
    int o;
    int i;
    int len;
    int size;
    nblk = dir_nblk();
    for (b = 0; b < nblk; b++) {
        if (__cc_blk_read(drv, cf_dir_base(drv) + b,
                          cf_blkbuf) != 0)
            return cf_nn > 0 ? 0 : -1;
        o = b == 0 ? 16 : 0;
        for (; o + 16 <= 256; o += 16) {
            if (cf_blkbuf[o] == 0)
                continue;
            if (cf_nn >= CF_MAXENT) {
                cf_trunc = 1;
                return 0;
            }
            len = 10;
            while (len > 0 &&
                   (cf_blkbuf[o + len - 1] == ' ' ||
                    cf_blkbuf[o + len - 1] == 0))
                len--;
            for (i = 0; i < len; i++)
                cf_names[cf_nn][i] = cf_blkbuf[o + i];
            cf_names[cf_nn][len] = 0;
            size = (cf_blkbuf[o + 12] & 255) |
                ((cf_blkbuf[o + 13] & 255) << 8);
            cf_recs[cf_nn] = (size + 255) >> 8;
            cf_loadpg[cf_nn] = cf_blkbuf[o + 15];
            cf_isdir[cf_nn] = 0;
            cf_nn++;
        }
    }
    return 0;
}

/* ---- listing ---- */

static int list_fs2(int drv, char *path)
{
    int head[2];
    int idx;
    int r;
    int cnt;
    int i;
    int j;
    int len;
    int sizehi;
    int recs;
    if (path[0] == '/' && path[1] == 0) {
        /* Resolve the root through PATH too: ENUM
         * straight after a child run crashed in the
         * veneer when the seat held another module
         * (xmil 2026-12-22, v on a root file). */
        if (cf_pb_path(drv, path) != 0)
            return -1;
        head[0] = 0;
        head[1] = 0;
    } else {
        if (cf_pb_path(drv, path) != 0)
            return -1;
        if (!(__cc_peek(K_PB + 1) & 2))
            return -1;          /* not a directory */
        /* FIND the entry for its head block */
        r = rx_svc(0x53);
        if (r >= 256)
            return -1;
        head[0] = __cc_peek16(K_PB + 22);
        head[1] = __cc_peek16(K_PB + 24);
    }
    idx = 0;
    for (;;) {
        cf_pb_clear(drv);
        cf_pb_put_parent(head);
        __cc_poke16(K_PB + 36, (int)enumbuf);
        __cc_poke16(K_PB + 26, 12);
        __cc_poke16(K_PB + 28, 0);
        __cc_poke16(K_PB + 22, idx);
        __cc_poke16(K_PB + 24, 0);
        r = rx_svc(0x5c);       /* ENUM */
        if (r >= 256)
            return cf_nn > 0 ? 0 : -1;
        cnt = __cc_peek(K_PB + 26) & 255;
        idx = __cc_peek16(K_PB + 22);
        for (i = 0; i < cnt; i++) {
            char *e;
            e = enumbuf + i * 32;
            if (cf_nn >= CF_MAXENT) {
                cf_trunc = 1;
                return 0;
            }
            len = 16;
            while (len > 0 &&
                   (e[len - 1] == ' ' ||
                    e[len - 1] == 0))
                len--;
            for (j = 0; j < len; j++)
                cf_names[cf_nn][j] = e[j];
            cf_names[cf_nn][len] = 0;
            recs = (e[25] & 255) |
                ((e[26] & 255) << 8);
            if (e[24] & 255)
                recs++;
            sizehi = e[27] & 255;
            if (sizehi != 0 || recs > 16383)
                recs = 16383;
            cf_recs[cf_nn] = recs;
            cf_loadpg[cf_nn] = e[19];
            cf_isdir[cf_nn] = e[16] & 1;
            cf_nn++;
        }
        if (cnt == 0 || idx == 0xFFFF ||
            idx == -1)
            return 0;
    }
}

int cf_list(int drv, char *path)
{
    int kind;
    cf_nn = 0;
    cf_trunc = 0;
    kind = cf_media(drv);
    if (kind == CF_NONE)
        return -1;
    if (kind == CF_FS2)
        return list_fs2(drv, path);
    if (!(path[0] == '/' && path[1] == 0))
        return -1;              /* no hierarchy */
    return list_flat(drv);
}

