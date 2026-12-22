/* cfiler3.c - CFILER file layer, write half:
 * copy / rename / delete (see cfiler2.c for the
 * format contract).  Split from cfiler2.c at the
 * CC per-TU relocation cap. */
#include "cfiler.h"
#include "rexec.h"

int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_poke16(int addr, int val);
int __cc_blk_read(int drv, int rec, char *buf);
int __cc_blk_write(int drv, int rec, char *buf);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_fs_alloc(int flags, int *out);
int __cc_fs_commit(void);

#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
#define K_FWLEN 0xE909
#define K_FWSEC 0xE90B
#define K_FWLOAD 0xE920
#define K_PB 0xE9C0

extern char cf_desc[256];
extern char cf_blkbuf[256];
void cf_pb_clear(int drv);
int cf_pb_path(int drv, char *path);
void cf_pb_save_name(char *dst);
void cf_pb_save_parent(int *dst);
void cf_pb_put_name(char *src);
void cf_pb_put_parent(int *src);
int cf_bare_name(char *path, char *name10);
int cf_find_bare(int drv, char *name10, int *blk,
                 int *off, int *start, int *size,
                 int *load);
int cf_dir_base(int drv);

static char rebuildbuf[1024];
static char name16a[16];
static char name16b[16];
static int parenta[2];
static int parentb[2];

/* ---- copy ---- */

static int stream_copy(int drv, int src, int dst,
                       int sectors)
{
    int s;
    for (s = 0; s < sectors; s++) {
        if (__cc_blk_read(drv, src + s,
                          cf_blkbuf) != 0)
            return -1;
        if (__cc_blk_write(drv, dst + s,
                           cf_blkbuf) != 0)
            return -1;
    }
    return 0;
}

static int copy_fs2(int drv, char *src, char *dst)
{
    int sstart;
    int ssize;
    int sload;
    int dstart;
    int r;
    if (cf_pb_path(drv, src) != 0)
        return -1;
    if (__cc_peek(K_PB + 1) & 2)
        return -1;             /* directory */
    if (__cc_peek16(K_PB + 24) != 0 ||
        __cc_peek16(K_PB + 28) != 0)
        return -1;             /* past 64K blocks */
    sstart = __cc_peek16(K_PB + 22);
    ssize = __cc_peek16(K_PB + 26);
    sload = __cc_peek16(K_PB + 30);
    r = cf_pb_path(drv, dst);
    if (r < 0)
        return -1;
    if (r == 0 && (__cc_peek(K_PB + 1) & 2))
        return -1;             /* dst is a directory */
    cf_pb_save_name(name16a);
    cf_pb_save_parent(parenta);
    cf_pb_clear(drv);
    __cc_poke(K_PB + 1, 1);     /* no-reuse */
    cf_pb_put_name(name16a);
    cf_pb_put_parent(parenta);
    __cc_poke16(K_PB + 26, ssize);
    __cc_poke16(K_PB + 28, 0);
    __cc_poke16(K_PB + 30, sload);
    if (rx_svc(0x54) >= 256)    /* ALLOC */
        return -1;
    dstart = __cc_peek16(K_PB + 22);
    if (stream_copy(drv, sstart, dstart,
                    (ssize + 255) >> 8) != 0) {
        /* reclaim the reservation when possible;
         * the old destination is still intact */
        cf_pb_clear(drv);
        __cc_poke16(K_PB + 36, (int)rebuildbuf);
        rx_svc(0x5e);           /* REBUILD */
        return -1;
    }
    cf_pb_put_name(name16a);
    __cc_poke16(K_PB + 26, ssize);
    __cc_poke16(K_PB + 28, 0);
    __cc_poke16(K_PB + 30, sload);
    if (rx_svc(0x55) >= 256)    /* COMMIT */
        return -1;
    return 0;
}

static int copy_flat(int drv, char *src, char *dst,
                     int kind)
{
    char sname[10];
    char dname[10];
    int blk;
    int off;
    int start;
    int size;
    int load;
    int old;
    int out[2];
    int i;
    if (kind == CF_RO)
        return -1;
    if (!cf_bare_name(src, sname) ||
        !cf_bare_name(dst, dname))
        return -1;
    if (cf_find_bare(drv, sname, &blk, &off,
                  &start, &size, &load) != 1)
        return -1;
    old = __cc_peek(K_CURDRV);
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, dname[i] & 255);
    __cc_poke(K_CURDRV, drv);
    __cc_fs_begin();
    __cc_fs_find();
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, dname[i] & 255);
    __cc_poke16(K_FWSEC, (size + 255) >> 8);
    __cc_poke16(K_FWLOAD, load);
    out[0] = 0;
    out[1] = 0;
    if (__cc_fs_alloc(1, out) != 0) {
        __cc_poke(K_CURDRV, old);
        return -1;
    }
    __cc_poke(K_CURDRV, old);
    if (stream_copy(drv, start, out[0],
                    (size + 255) >> 8) != 0)
        return -1;      /* reservation leaks; the
                         * old destination is intact
                         * (documented empty cell) */
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, dname[i] & 255);
    __cc_poke(K_CURDRV, drv);
    __cc_poke16(K_FWLEN, size);
    __cc_poke16(K_FWLOAD, load);
    i = __cc_fs_commit();
    __cc_poke(K_CURDRV, old);
    return i == 0 ? 0 : -1;
}

int cf_copy(int drv, char *src, char *dst)
{
    int kind;
    kind = cf_media(drv);
    if (kind == CF_FS2)
        return copy_fs2(drv, src, dst);
    if (kind == CF_NONE)
        return -1;
    return copy_flat(drv, src, dst, kind);
}

/* ---- rename ---- */

static int rename_fs2(int drv, char *oldp,
                      char *newp)
{
    int r;
    if (cf_pb_path(drv, oldp) != 0)
        return -1;
    if (__cc_peek(K_PB + 1) & 4)
        return -1;              /* trailing slash */
    cf_pb_save_name(name16a);
    cf_pb_save_parent(parenta);
    r = cf_pb_path(drv, newp);
    if (r == 0)
        return -1;              /* new name exists */
    if (r < 0)
        return -1;
    if (__cc_peek(K_PB + 1) & 4)
        return -1;
    cf_pb_save_name(name16b);
    cf_pb_save_parent(parentb);
    cf_pb_clear(drv);
    cf_pb_put_name(name16a);
    cf_pb_put_parent(parenta);
    __cc_poke16(K_PB + 36, (int)name16b);
    __cc_poke16(K_PB + 38, parentb[0]);
    __cc_poke16(K_PB + 40, parentb[1]);
    if (rx_svc(0x5d) >= 256)    /* RENAME */
        return -1;
    return 0;
}

static int rename_flat(int drv, char *oldp,
                       char *newp, int kind)
{
    char oname[10];
    char nname[10];
    int blk;
    int off;
    int start;
    int size;
    int load;
    int i;
    if (kind == CF_RO)
        return -1;
    if (!cf_bare_name(oldp, oname) ||
        !cf_bare_name(newp, nname))
        return -1;
    if (cf_find_bare(drv, nname, &blk, &off,
                  &start, &size, &load) != 0)
        return -1;              /* new exists / error */
    if (cf_find_bare(drv, oname, &blk, &off,
                  &start, &size, &load) != 1)
        return -1;
    for (i = 0; i < 10; i++)
        cf_blkbuf[off + i] = nname[i];
    if (__cc_blk_write(drv, cf_dir_base(drv) + blk,
                       cf_blkbuf) != 0)
        return -1;
    return 0;
}

int cf_rename(int drv, char *oldp, char *newp)
{
    int kind;
    kind = cf_media(drv);
    if (kind == CF_FS2)
        return rename_fs2(drv, oldp, newp);
    if (kind == CF_NONE)
        return -1;
    return rename_flat(drv, oldp, newp, kind);
}

/* ---- delete ---- */

static int delete_fs2(int drv, char *path)
{
    if (cf_pb_path(drv, path) != 0)
        return -1;
    if (__cc_peek(K_PB + 1) & 6)
        return -1;      /* directory / trailing / */
    if (rx_svc(0x56) >= 256)    /* DELETE */
        return -1;
    return 0;
}

/* insert [start, start+sectors) into the FS1
 * free index (sorted, insert-only, cap 62; the
 * resident fs_free_extent shape).  Best effort:
 * a full or unreadable index leaks the extent,
 * as in the TSCM primitive. */
static void free_extent(int drv, int start,
                        int sectors)
{
    int idxrec;
    int cnt;
    int i;
    int pos;
    int estart;
    if (sectors <= 0)
        return;
    idxrec = (cf_desc[12] & 255) |
        ((cf_desc[13] & 255) << 8);
    if (idxrec == 0)
        return;
    if (__cc_blk_read(drv, idxrec, cf_blkbuf) != 0)
        return;
    cnt = cf_blkbuf[4] & 255;
    if (cnt >= 62)
        return;
    pos = cnt;
    for (i = 0; i < cnt; i++) {
        estart = (cf_blkbuf[8 + i * 4] & 255) |
            ((cf_blkbuf[9 + i * 4] & 255) << 8);
        if (estart > start) {
            pos = i;
            break;
        }
    }
    for (i = cnt; i > pos; i--) {
        cf_blkbuf[8 + i * 4] = cf_blkbuf[8 + (i - 1) * 4];
        cf_blkbuf[9 + i * 4] = cf_blkbuf[9 + (i - 1) * 4];
        cf_blkbuf[10 + i * 4] =
            cf_blkbuf[10 + (i - 1) * 4];
        cf_blkbuf[11 + i * 4] =
            cf_blkbuf[11 + (i - 1) * 4];
    }
    cf_blkbuf[8 + pos * 4] = start & 255;
    cf_blkbuf[9 + pos * 4] = (start >> 8) & 255;
    cf_blkbuf[10 + pos * 4] = sectors & 255;
    cf_blkbuf[11 + pos * 4] = (sectors >> 8) & 255;
    cf_blkbuf[4] = cnt + 1;
    __cc_blk_write(drv, idxrec, cf_blkbuf);
}

static int delete_flat(int drv, char *path,
                       int kind)
{
    char name10[10];
    int blk;
    int off;
    int start;
    int size;
    int load;
    if (kind == CF_RO)
        return -1;
    if (!cf_bare_name(path, name10))
        return -1;
    if (cf_find_bare(drv, name10, &blk, &off,
                  &start, &size, &load) != 1)
        return -1;
    cf_blkbuf[off] = 0;
    if (__cc_blk_write(drv, cf_dir_base(drv) + blk,
                       cf_blkbuf) != 0)
        return -1;
    if (kind == CF_FS1)
        free_extent(drv, start, (size + 255) >> 8);
    return 0;
}

int cf_delete(int drv, char *path)
{
    int kind;
    kind = cf_media(drv);
    if (kind == CF_FS2)
        return delete_fs2(drv, path);
    if (kind == CF_NONE)
        return -1;
    return delete_flat(drv, path, kind);
}
