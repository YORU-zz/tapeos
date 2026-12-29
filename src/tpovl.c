/* tpovl.c - TPERL overlay manager, resident part.
   ovl_init() locates every .TPn.OVL file on the
   drive TPERL was launched from and caches start
   record/size in the asm manager tables; later
   loads are pure sector reads (or EMM cache
   copies).  Adapted from src/ccovl.c.
   B37: the overlay-cache extent also carries
   the system/exec snapshot area (12 extra EMM
   pages after the cache, same shape and same
   one-extent rule as TASH in src/tashovl.c);
   without it system/exec refuse with -1 and
   TPERL itself is unaffected. */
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
int tp_main(int argc, char **argv);
#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
int __ovl_try_ovla(int drv);
extern int tp_exec_ok;
extern char tp_exec_base[3];
static void ovl_puts(char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        __cc_conout(s[i] & 255);
        i++;
    }
}
static void ovl_emm_preload(void)
{
    int pages;
    int head;
    int id;
    int page;
    unsigned int off;
    /* pages needed, 16-bit arithmetic only:
       accumulate per-overlay page spans */
    pages = 1;
    off = 16;
    id = 1;
    while (id <= __ovl_n) {
        off += __ovl_size[id - 1];
        pages += off >> 12;
        off &= 4095;
        id++;
    }
    head = __ovl_emm_alloc(pages + 12);
    if (head >= 0) {
        int ehead;
        ehead = head + pages;
        tp_exec_base[0] = 16;
        tp_exec_base[1] = (ehead & 15) << 4;
        tp_exec_base[2] = ehead >> 4;
        tp_exec_ok = 1;
    } else {
        head = __ovl_emm_alloc(pages);
        if (head < 0)
            return;
    }
    page = head;
    off = 16;
    id = 1;
    while (id <= __ovl_n) {
        __ovl_emm_addr[(id - 1) * 3] = off & 255;
        __ovl_emm_addr[(id - 1) * 3 + 1] =
            ((page & 15) << 4) | ((off >> 8) & 15);
        __ovl_emm_addr[(id - 1) * 3 + 2] =
            page >> 4;
        __ovl_load_c(id);
        __ovl_emm_put(id);
        off += __ovl_size[id - 1];
        page += off >> 12;
        off &= 4095;
        id++;
    }
    __ovl_emm = 1;
    __ovl_loads = 0;
}
static int ovl_init(void)
{
    int drv;
    int old;
    int id;
    int ent;
    char name10[10];
    drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    __ovl_drv = drv;
    __ovl_cur = 0;
    if (__ovl_try_ovla(drv) == 0) {
        ovl_emm_preload();
        return 0;
    }
    id = 1;
    while (id <= __ovl_n) {
        name10[0] = '.';
        name10[1] = 'T';
        name10[2] = 'P';
        name10[3] = id < 10 ? '0' + id
                            : 'A' + id - 10;
        name10[4] = '.';
        name10[5] = 'O';
        name10[6] = 'V';
        name10[7] = 'L';
        name10[8] = ' ';
        name10[9] = ' ';
        old = __cc_peek(K_CURDRV);
        {
            int i;
            for (i = 0; i < 10; i++)
                __cc_poke(K_NAMEBUF + i,
                          name10[i] & 255);
        }
        __cc_poke(K_CURDRV, drv);
        ent = 0;
        if (__cc_fs_begin() == 0)
            ent = __cc_fs_find();
        __cc_poke(K_CURDRV, old);
        if (ent == 0) {
            ovl_puts("TPERL: NO .TP");
            __cc_conout(name10[3] & 255);
            ovl_puts(".OVL\r\n");
            return -1;
        }
        __ovl_rec[id - 1] = __cc_peek16(ent + 10);
        __ovl_size[id - 1] = __cc_peek16(ent + 12);
        id++;
    }
    ovl_emm_preload();
    return 0;
}
int main(int argc, char **argv)
{
    if (ovl_init() != 0)
        return 1;
    return tp_main(argc, argv);
}
