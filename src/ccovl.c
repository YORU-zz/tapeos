/* ccovl.c - CC overlay manager, resident part.
   ovl_init() runs before cc_main (tosplat main):
   it locates every .CCn.OVL file on the drive CC
   was launched from and caches start record/size
   in the asm manager's tables.  Later overlay
   loads are pure sector reads (DREAD/RREAD into
   the seat) that touch no kernel FS cells, so a
   switch is safe while the source read state or
   an ALLOC..COMMIT write is live.
   The call trampoline and loader are in the
   generated ccovl manager asm (tools/ccovl.z80.tmpl);
   its data cells are the __ovl_* arrays below.
   The 0xC000 seat is the dd-mmap .CCSEAT overlay
   seat (spec 3.7.8): the manager loader holds the
   OVLMGR generation/refcount discipline when a
   ledger is live and falls back to the plain
   fixed-seat loader without one. */
#include "cc.h"

extern int __ovl_rec[];
extern int __ovl_size[];
extern int __ovl_drv;
extern int __ovl_cur;
extern int __ovl_n;
extern int __ovl_emm;
extern char __ovl_emm_addr[];
extern int __ovl_loads;

int __ovl_emm_alloc(int pages);
int __ovl_load_c(int id);
int __ovl_emm_put(int id);

int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_conout(int c);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_blk_read(int drv, int rec, char *buf);

#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
int __ovl_try_ovla(int drv);

static void ovl_puts(char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        __cc_conout(s[i] & 255);
        i++;
    }
}

static void ovl_emm_preload(void);

int ovl_init(void)
{
    int drv;
    int old;
    int id;
    int i;
    int ent;
    char name10[10];
    drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    __ovl_drv = drv;
    __ovl_cur = 0;
    if (__ovl_try_ovla(drv) == 0)
        goto ovl_epool_gate;
    id = 1;
    while (id <= __ovl_n) {
        old = __cc_peek(K_CURDRV);
        {
            char *nm;
            nm = ".CC?.OVL  ";
            for (i = 0; i < 10; i++)
                __cc_poke(K_NAMEBUF + i,
                          nm[i] & 255);
            name10[3] = id < 10 ? '0' + id
                                : 'A' + id - 10;
            __cc_poke(K_NAMEBUF + 3, name10[3]);
        }
        __cc_poke(K_CURDRV, drv);
        ent = 0;
        if (__cc_fs_begin() == 0)
            ent = __cc_fs_find();
        __cc_poke(K_CURDRV, old);
        if (ent == 0) {
            ovl_puts("CC: NO .CC");
            __cc_conout(name10[3] & 255);
            ovl_puts(".OVL\r\n");
            return -1;
        }
        __ovl_rec[id - 1] = __cc_peek16(ent + 10);
        __ovl_size[id - 1] = __cc_peek16(ent + 12);
        id++;
    }
ovl_epool_gate:
    /* EMM preload gate: without a .EPOOL file on
       the launch drive, skip the preload (FD
       overlay loads and GRAM buffers remain
       correct, just slower).  The driver itself
       is NOT sector-reloaded here any more: the
       reload (added 2026-12-17 for a CPP run
       whose kilobyte-deep macro frames overwrote
       the 0xD000 seat tail) writes up to 0xDF7F,
       over the shell-stack frames below 0xDF80,
       and reboots on a plain shell launch
       (measured 2026-12-24, CC -V; the seat tail
       already differs from the file by then, and
       the sector-read service itself runs on a
       stack in that range, so an alternate stack
       does not save it).  CPP has run on its own
       0xC600 stack since 2026-12-23, so the
       wreckage the reload repaired no longer
       happens in the cpp -> cc flow; seat
       eviction by .FS2MOD is handled by EPADR
       reloading through the kernel module loader
       during the preload alloc.  A driver wrecked
       by some other deep-stack program remains
       an empty cell. */
    {
        char *nm;
        nm = ".EPOOL    ";
        for (i = 0; i < 10; i++)
            __cc_poke(K_NAMEBUF + i, nm[i] & 255);
        old = __cc_peek(K_CURDRV);
        __cc_poke(K_CURDRV, drv);
        ent = 0;
        if (__cc_fs_begin() == 0)
            ent = __cc_fs_find();
        __cc_poke(K_CURDRV, old);
        if (ent == 0)
            return 0;
    }
    ovl_emm_preload();
    return 0;
}

/* Big-buffer placement shared with tosplat.c:
   cc_big_emm != 0 means the buffers live in the
   EMM extent after the cached overlays, at the
   per-region 24-bit addresses below, and GRAM is
   left alone (JCON can stay resident). */
int cc_big_emm;
unsigned int cc_big_lo[6];
char cc_big_hi[6];

/* EMM big-buffer region sizes, RG_PP..RG_POOL
   order; total 89,088 bytes (cc.h *_EMM limits). */
static int big_size[6] =
    {31744, 24576, 8192, 12288, 4096, 8192};
#define BIG_TOTAL 89088

/* Cache every overlay in an EMM pool extent when
   one is available: a cross-overlay call then
   copies from EMM instead of re-reading ~25 FD
   sectors (measured ~250 frames per FD load in
   the emulator, thousands of loads per compile).
   The extent is reserved through EPOOL here,
   before any overlay load overwrites the driver
   at 0xD000; afterwards the manager reaches the
   cache by direct EMM port access.  Without EMM
   the FD/RAMDISK sector loader remains.
   The big buffers ride the same extent when it
   fits overlays + buffers (tried first, since
   __ovl_emm_alloc reaps the previous extent on
   every call); if only the overlays fit, the
   buffers stay in GRAM as before. */
static void ovl_emm_preload(void)
{
    unsigned int total;
    unsigned int cum;
    unsigned int low;
    unsigned int lo;
    int pages;
    int head;
    int id;
    int eff;
    int hi;
    int r;
    /* Overlay total in pages + remainder: the
       overlay total (69,039 bytes over 13 files
       since the CPP split; 77,377 over 15 before)
       overflows a 16-bit byte count, so never
       materialise it.  pages ends as total>>12,
       total as total&4095. */
    total = 0;
    pages = 0;
    id = 1;
    while (id <= __ovl_n) {
        total += __ovl_size[id - 1];
        pages += total >> 12;
        total &= 4095;
        id++;
    }
    /* extent pages for 16 + total, plus the buffer
       pages (BIG_TOTAL = 21 pages + 3072 bytes,
       rounded up with slack) when they fit */
    r = pages + ((total + 4111) >> 12);
    head = __ovl_emm_alloc(r + 22);
    if (head >= 0)
        cc_big_emm = 1;
    else {
        head = __ovl_emm_alloc(r);
        if (head < 0)
            return;
    }
    cum = 0;
    hi = 0;                     /* cum carry (x65536) */
    id = 1;
    while (id <= __ovl_n) {
        low = 16 + cum;
        eff = head + hi * 16 + (low >> 12);
        if (low < 16)
            eff += 16;
        __ovl_emm_addr[(id - 1) * 3] =
            low & 255;
        __ovl_emm_addr[(id - 1) * 3 + 1] =
            ((eff & 15) << 4) | ((low >> 8) & 15);
        __ovl_emm_addr[(id - 1) * 3 + 2] =
            eff >> 4;
        __ovl_load_c(id);
        __ovl_emm_put(id);
        cum += __ovl_size[id - 1];
        if (cum < __ovl_size[id - 1])
            hi++;
        id++;
    }
    if (cc_big_emm) {
        /* buffers start right after the overlays;
           walk the regions accumulating the 24-bit
           address with explicit carry */
        eff = head + pages + ((total + 16) >> 12);
        lo = ((eff & 15) << 12) |
             ((total + 16) & 4095);
        hi = eff >> 4;
        r = 0;
        while (r < 6) {
            cc_big_lo[r] = lo;
            cc_big_hi[r] = hi;
            if (lo > 65535 - big_size[r])
                hi++;
            lo += big_size[r];
            r++;
        }
    }
    __ovl_emm = 1;
    __ovl_loads = 0;
    /* The seat physically holds the last preloaded
       overlay, but no module is executing: report
       resident so the first cross-overlay call
       reloads from the EMM cache and takes the
       .CCSEAT refcount hold (spec 3.7.8) instead
       of jumping in unheld. */
    __ovl_cur = 0;
}
