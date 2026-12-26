/* rexec.c - returning exec for CC programs
 * (see rexec.h).  Adapted from the TASH external
 * execution shape (src/tash20.c) with the extent
 * allocated per call and freed on return, the
 * TSCM exec-program shape, instead of TASH's
 * startup reservation: a library caller has no
 * startup hook, and per-call allocation keeps the
 * EMM pages free between children.  The assembly
 * half is src/rexec.z80 (position-independent;
 * the module base is passed explicitly). */
#include "rexec.h"

int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_poke16(int addr, int val);
int __cc_blk_read(int drv, int rec, char *buf);
int __argbuf(void);
extern char __rexec_base[];
int __rexec_probe(void);
int __rexec_alloc2(char *key, int pages, int base);
int __rexec_free2(int base);
int __rexec_put(int lo, int hi, int v);
int __rexec_get(int lo, int hi);
int __rexec_snapshot2(int lo, int hi, int size,
                      int base);
int __rx_svc2(int num, int base);
int __rx_minfo(int drv, char *buf);
int __rx_locate(int x, int y);
int __rx_clrscr(void);
int __rx_cols(void);
int __rx_rows(void);
int __rx_pm(int pb);
int __rx_gfx(int num, int fn, char *pb, int base);
int __rx_load(char *name);

#define K_CURDRV 0xE904
static char frontcells[33];
static int frontsaved;
static int childran;
static int topslot;
void rexec_front_save(void)
{
    int i;
    if (frontsaved)
        return;
    for (i = 0; i < 32; i++)
        frontcells[i] = __cc_peek(0xE2E0 + i);
    frontcells[32] = __cc_peek(0xEA08);
    frontsaved = 1;
}
void rexec_front_restore(void)
{
    int i;
    if (!frontsaved)
        return;
    for (i = 0; i < 32; i++)
        __cc_poke(0xE2E0 + i, frontcells[i]);
    __cc_poke(0xEA08, frontcells[32]);
    if (childran && __cc_peek(0xEC3D)) {
        /* Disarm a DBG breakpoint still armed at
         * the shell return address (monitor G
         * launch): after a child run the return
         * otherwise stops in the debug stub
         * instead of reaching the shell (xmil
         * 2026-12-22).  Cells per src/dbgdef.inc:
         * BPA 0xEC3A, BPB 0xEC3C, BPS 0xEC3D. */
        __cc_poke(__cc_peek16(0xEC3A),
                  __cc_peek(0xEC3C));
        __cc_poke(0xEC3D, 0);
    }
}
#define DIRBUF 0xE500

int rexec_available(void)
{
    return __rexec_probe() == 0;
}

int rx_svc(int num)
{
    return __rx_svc2(num, (int)__rexec_base);
}

int rx_gfx(int num, int fn, char *pb)
{
    return __rx_gfx(num, fn, pb, (int)__rexec_base);
}

int rx_load(char *name)
{
    return __rx_load(name);
}

int rx_minfo(int drv, char *buf)
{
    return __rx_minfo(drv, buf);
}

void rx_locate(int x, int y)
{
    __rx_locate(x, y);
}

void rx_clrscr(void)
{
    __rx_clrscr();
}

int rx_cols(void)
{
    return __rx_cols();
}

int rx_rows(void)
{
    return __rx_rows();
}

/* PM exec (SYS_PM_EXEC): swap the caller seat
 * range out, launch the child at child_addr with
 * the argument text, restore the seat and return
 * the exit code; -1 when PM refused before launch
 * (absent resident, no backing, bad range).  The
 * seat range (at most 6528 bytes) must cover the
 * caller code, data and stack that the child may
 * overwrite; tramp_save is a 176-byte area inside
 * the seat for the nested form (or NULL at depth
 * 0, where a nested call then refuses).  This is
 * the small-seat form beside rexec_run's whole-
 * image snapshot: no EMM pool or PATHRUN needed,
 * GRAM fallback included, but the child is an
 * already-loaded entry, not a name. */
static char pm_pb[13];
int pm_exec(int seat_start, int seat_end,
            int child_addr, char *args,
            char *tramp_save)
{
    int r;
    *(int *)(pm_pb + 0) = seat_start;
    *(int *)(pm_pb + 2) = seat_end;
    *(int *)(pm_pb + 4) = child_addr;
    *(int *)(pm_pb + 6) = (int)args;
    pm_pb[8] = 1;       /* flags: allow no-swap */
    *(int *)(pm_pb + 9) = (int)tramp_save;
    *(int *)(pm_pb + 11) = 0;
    r = __rx_pm((int)pm_pb);
    if (r >= 256)
        return -1;
    return r;
}

int pm_info(void)
{
    int r;
    r = rx_svc(0xa1);
    if (r >= 256)
        return -1;
    return r;
}

static int s_len(char *s)
{
    int i;
    i = 0;
    while (s[i])
        i++;
    return i;
}

/* Locate PATHRUN in the root directory of the
 * current drive, then the FD root.  On a flat
 * (FS0 / legacy) volume the directory blocks
 * are scanned directly (the tash20.c shape).  On
 * an FS2 volume the root directory lives in its
 * own TDIR blocks (descriptor at the flat
 * directory base, superblock root head), and
 * that chain is scanned directly too, so no FS
 * service is needed before the snapshot.  On
 * success returns the drive and fills
 * *rec/*size; the recorded load address must be
 * 0x4000 and the size at most 4KB (the staging
 * slot in the extent).  -1 if absent or
 * unusable. */
static int find_pathrun_fs2(int drv, int *rec,
                            int *size)
{
    int base;
    int idx;
    int blk;
    int next;
    int slot;
    int ent;
    int i;
    int guard;
    char *name;
    name = "PATHRUN         ";
    base = drv ? 0 : 32;
    if (__cc_blk_read(drv, base,
                      (char *)DIRBUF) != 0)
        return -1;
    if (__cc_peek(DIRBUF) != 'T' ||
        __cc_peek(DIRBUF + 1) != 'O' ||
        __cc_peek(DIRBUF + 2) != 'S' ||
        __cc_peek(DIRBUF + 3) != 'D')
        return -1;
    if ((__cc_peek(DIRBUF + 4) & 255) < 3 ||
        !(__cc_peek(DIRBUF + 14) & 2))
        return -1;              /* not FS2 */
    idx = __cc_peek16(DIRBUF + 12);
    if (__cc_blk_read(drv, idx + 1,
                      (char *)DIRBUF) != 0)
        return -1;
    if (__cc_peek(DIRBUF) != 'T' ||
        __cc_peek(DIRBUF + 1) != 'O' ||
        __cc_peek(DIRBUF + 2) != 'S' ||
        __cc_peek(DIRBUF + 3) != '1')
        return -1;
    if (__cc_peek16(DIRBUF + 14) != 0)
        return -1;
    blk = __cc_peek16(DIRBUF + 12);     /* root head */
    for (guard = 0; guard < 64 && blk != 0;
         guard++) {
        if (__cc_blk_read(drv, blk,
                          (char *)DIRBUF) != 0)
            return -1;
        if (__cc_peek(DIRBUF) != 'T' ||
            __cc_peek(DIRBUF + 1) != 'D' ||
            __cc_peek(DIRBUF + 2) != 'I' ||
            __cc_peek(DIRBUF + 3) != 'R')
            return -1;
        next = __cc_peek16(DIRBUF + 6) != 0 ? 0 :
            __cc_peek16(DIRBUF + 4);
        for (slot = 0; slot < 7; slot++) {
            ent = DIRBUF + 32 + slot * 32;
            if (__cc_peek(ent) == 0)
                continue;
            for (i = 0; i < 16; i++)
                if (__cc_peek(ent + i) !=
                    (name[i] & 255))
                    break;
            if (i < 16)
                continue;
            if (__cc_peek(ent + 16) & 1)
                continue;       /* directory */
            if (__cc_peek16(ent + 18) != 0x4000)
                continue;
            if (__cc_peek16(ent + 22) != 0 ||
                __cc_peek16(ent + 26) != 0)
                continue;
            *size = __cc_peek16(ent + 24);
            if (*size <= 0 || *size > 4096)
                continue;
            *rec = __cc_peek16(ent + 20);
            return drv;
        }
        blk = next;
    }
    return -1;
}
static int find_pathrun(int *rec, int *size)
{
    int cur;
    int tries[2];
    int t;
    int drv;
    int base;
    int nblk;
    int blk;
    int off;
    int ent;
    int i;
    char *name;
    name = "PATHRUN   ";
    cur = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    tries[0] = cur;
    tries[1] = 0;
    for (t = 0; t < 2; t++) {
        drv = tries[t];
        if (t == 1 && drv == cur)
            break;
        if (find_pathrun_fs2(drv, rec, size) >= 0)
            return drv;
        base = drv ? 0 : 32;
        if (__cc_blk_read(drv, base,
                          (char *)DIRBUF) != 0)
            continue;
        if (__cc_peek(DIRBUF) != 'T' ||
            __cc_peek(DIRBUF + 1) != 'O' ||
            __cc_peek(DIRBUF + 2) != 'S' ||
            __cc_peek(DIRBUF + 3) != 'D')
            continue;
        nblk = __cc_peek(DIRBUF + 5) & 255;
        if (nblk == 0)
            nblk = 1;
        if (nblk > 8)
            nblk = 8;
        for (blk = 0; blk < nblk; blk++) {
            if (blk > 0 &&
                __cc_blk_read(drv, base + blk,
                              (char *)DIRBUF) != 0)
                break;
            off = blk == 0 ? 16 : 0;
            for (; off + 16 <= 256; off += 16) {
                ent = DIRBUF + off;
                if (__cc_peek(ent) == 0)
                    continue;
                for (i = 0; i < 10; i++)
                    if (__cc_peek(ent + i) !=
                        (name[i] & 255))
                        break;
                if (i < 10)
                    continue;
                if (__cc_peek16(ent + 14) != 0x4000)
                    continue;
                *size = __cc_peek16(ent + 12);
                if (*size <= 0 || *size > 4096)
                    continue;
                *rec = __cc_peek16(ent + 10);
                return drv;
            }
        }
    }
    return -1;
}

int rexec_run(char *key, char *name, char *args)
{
    int drv;
    int rec;
    int size;
    int head;
    int nsec;
    int s;
    int j;
    int n;
    int argbuf;
    int dst;
    int ntok;
    int total;
    int i;
    int cur;
    unsigned int blo;
    unsigned int lo;
    int hi;
    /* ARGBUF (82 convention): argc byte, argv
     * pointers, strings from +17, exit code at
     * +63, so at most 8 tokens and 46 string
     * bytes including NULs.  Count "-x", name and
     * the args tokens before anything is touched. */
    /* Save the nucleus front cells (0xE2E0-0xE2FF
     * GTLEDIT tail hole + fe_tier1 at 0xEA08) at
     * entry: the EPOOL load inside alloc (EPADR)
     * and the PATHRUN child run zero them, and an
     * overlap-launched caller (fe_prog=1) then
     * crashes in kern_return's front restore on
     * exit instead of returning to the monitor
     * (xmil 2026-12-22).  They sit outside the
     * snapshot span, so save/restore them here,
     * on every exit path. */
    rexec_front_save();
    topslot = __cc_peek16(0xDFFE);
    if (args == 0)
        args = "";
    ntok = 2;
    total = 3 + s_len(name) + 1;
    i = 0;
    while (args[i]) {
        while (args[i] == ' ')
            i++;
        if (!args[i])
            break;
        ntok++;
        while (args[i] && args[i] != ' ') {
            total++;
            i++;
        }
        total++;
    }
    if (ntok > 8 || total > 46) {
        rexec_front_restore();
        return -1;
    }
    cur = __cc_peek(K_CURDRV);
    drv = find_pathrun(&rec, &size);
    if (drv < 0) {
        rexec_front_restore();
        return -1;
    }
    head = __rexec_alloc2(key, 12,
                          (int)__rexec_base);
    if (head < 0) {
        rexec_front_restore();
        return -1;
    }
    /* extent payload base = head * 4096 + 16 */
    blo = ((head & 15) << 12) | 16;
    hi = head >> 4;
    /* stage PATHRUN at extent+0xA000, sector by
     * sector through DIRBUF (the kernel directory
     * buffer, dead once the entry is extracted) */
    lo = blo + 0xA000;
    hi = hi + (lo < blo ? 1 : 0);
    nsec = (size + 255) >> 8;
    for (s = 0; s < nsec; s++) {
        if (__cc_blk_read(drv, rec + s,
                          (char *)DIRBUF) != 0) {
    __rexec_free2((int)__rexec_base);
            rexec_front_restore();
            return -1;
        }
        n = size - s * 256;
        if (n > 256)
            n = 256;
        for (j = 0; j < n; j++) {
            __rexec_put((int)lo, hi,
                        __cc_peek(DIRBUF + j) & 255);
            lo++;
            if (lo == 0)
                hi++;
        }
    }
    /* build ARGBUF: "-x" name args... */
    argbuf = __argbuf();
    for (i = 0; i < 64; i++)
        __cc_poke(argbuf + i, 0);
    __cc_poke(argbuf, ntok);
    dst = argbuf + 17;
    __cc_poke16(argbuf + 1, dst);
    __cc_poke(dst, '-');
    __cc_poke(dst + 1, 'x');
    __cc_poke(dst + 2, 0);
    dst += 3;
    __cc_poke16(argbuf + 3, dst);
    j = 0;
    while (name[j]) {
        __cc_poke(dst, name[j] & 255);
        dst++;
        j++;
    }
    __cc_poke(dst, 0);
    dst++;
    i = 0;
    ntok = 2;
    while (args[i]) {
        while (args[i] == ' ')
            i++;
        if (!args[i])
            break;
        __cc_poke16(argbuf + 1 + ntok * 2, dst);
        ntok++;
        while (args[i] && args[i] != ' ') {
            __cc_poke(dst, args[i] & 255);
            dst++;
            i++;
        }
        __cc_poke(dst, 0);
        dst++;
    }
    childran = 1;
    __rexec_snapshot2((int)blo, head >> 4, size,
                      (int)__rexec_base);
    /* the child may have selected another drive;
     * the caller resumes on the drive it left */
    __cc_poke(K_CURDRV, cur);
    i = __cc_peek(argbuf + 63) & 255;
    __rexec_free2((int)__rexec_base);
    /* The trampoline pushes its restore address
     * at 0xDFFE, the caller's shell return slot,
     * and the snapshot restore does not bring the
     * original two bytes back (xmil 2026-12-22:
     * exit after a child re-entered the restore
     * path and crashed in the debug stub). */
    __cc_poke16(0xDFFE, topslot);
    rexec_front_restore();
    return i;
}

int exec2(char *name, char *args)
{
    return rexec_run("REXE", name, args);
}

int system2(char *cmd)
{
    char name[48];
    int i;
    i = 0;
    while (cmd[i] == ' ')
        i++;
    cmd += i;
    i = 0;
    while (cmd[i] && cmd[i] != ' ') {
        if (i >= 47)
            return -1;
        name[i] = cmd[i];
        i++;
    }
    if (i == 0)
        return -1;
    name[i] = 0;
    while (cmd[i] == ' ')
        i++;
    return rexec_run("REXE", name, cmd + i);
}
