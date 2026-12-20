/* scheme.c - CC library: embedded Tiny Scheme calls
 * through the SCMCORE gate (roadmap 249).  See
 * scheme.h for the contract.  The loader mirrors the
 * SmallC pool loader and this library's CFIO loader:
 * FD root, then RAMDISK root, sequential records to
 * 0x9000, gate_init after a fresh load.  The code is
 * kept compact: CLIB.A must stay under the 64 KB file
 * limit with SCHEME.OBJ added. */
#include "scheme.h"

int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_blk_read(int drv, int rec, char *buf);
int __cc_scm_gate(int offset, int hl, int de, int bc);

#define SCM 0x9000
#define K_CURDRV 0xE904
#define K_NAMEBUF 0xE358

static int scm_err;   /* library-side 251/254 latch */
static int scm_rev[8];

/* Find SCMCORE on drive drv; load it at 0x9000.
   Returns 1 when loaded. */
static int load_from(int drv)
{
    int old;
    int ent;
    int size;
    char *dst;
    char *nm;
    old = __cc_peek(K_CURDRV);
    nm = ".SCMCORE  ";
    dst = (char *)K_NAMEBUF;
    while (*nm)
        *dst++ = *nm++;
    __cc_poke(K_CURDRV, drv);
    ent = 0;
    if (__cc_fs_begin() == 0)
        ent = __cc_fs_find();
    __cc_poke(K_CURDRV, old);
    if (ent == 0)
        return 0;
    size = __cc_peek16(ent + 12);
    if (__cc_peek16(ent + 14) != SCM || size == 0 ||
        size > 0x3800)
        return 0;
    ent = __cc_peek16(ent + 10);    /* start record */
    dst = (char *)SCM;
    while (size > 0) {
        if (__cc_blk_read(drv, ent++, dst) != 0)
            return 0;
        dst += 256;
        size -= 256;
    }
    return 1;
}

/* Make SCMCORE resident and initialised.
   Returns its gate version, or 0 when unavailable. */
static int ensure(void)
{
    int was;
    was = __cc_peek16(SCM);
    if (was == 0x4353)                  /* "SC" */
        return __cc_peek(SCM + 2);
    /* Never load over CFIO (file I/O would break) or
       the TMEM pool image. */
    if (was == 0x4643 || was == 0x4d54) /* CF/TM */
        return 0;
    was = __cc_peek(SCM + 28) != 0;
    if (!load_from(0) && !load_from(1))
        return 0;
    __cc_poke(SCM + 28, was);
    __cc_scm_gate(4, 0, 0, 0);      /* gate_init */
    return __cc_peek(SCM + 3) != 0 ? 0 :
           __cc_peek(SCM + 2);
}

int scmerr(void)
{
    if (scm_err != 0)
        return scm_err;
    return __cc_peek16(SCM) != 0x4353 ? 251 :
           __cc_peek(SCM + 3);
}

static int intcall(int off, int hl, int de, int bc)
{
    int r;
    scm_err = 0;
    if (ensure() == 0) {
        scm_err = 251;
        return 0;
    }
    r = __cc_scm_gate(off, hl, de, bc);
    return __cc_peek(SCM + 3) != 0 ? 0 : r;
}

int scmeval(char *text)
{
    return intcall(7, (int)text, 0, 0);
}

int scmcall(char *name, int argc, ...)
{
    int *ap;
    int i;
    if ((unsigned int)argc > 8) {
        scm_err = 3;                /* E_ARITY */
        return 0;
    }
    ap = &argc + 1;
    for (i = 0; i < argc; i++)
        scm_rev[argc - 1 - i] = ap[i];
    return intcall(10, (int)name, (int)scm_rev, argc);
}

/* Register/unregister a host service (gate v4).
   Descriptor {addr, sig} must outlive the call only;
   gate_bind copies both fields. */
static int scm_desc[2];

int scmbind(char *name, int addr, int sig)
{
    int r;
    scm_err = 0;
    if (ensure() < 4) {
        scm_err = 251;
        return -1;
    }
    if (addr == 0) {
        __cc_scm_gate(56, (int)name, 0, 0);
        return __cc_peek(SCM + 3) != 0 ? -1 : 0;
    }
    scm_desc[0] = addr;
    scm_desc[1] = sig;
    r = __cc_scm_gate(53, (int)name, (int)scm_desc, 0);
    return __cc_peek(SCM + 3) != 0 ? -1 : r;
}

/* Copy the gate result descriptor into buf. */
static int copy_result(char *buf, int cap)
{
    char *src;
    int len;
    int n;
    if (__cc_peek(SCM + 3) != 0)
        return -1;
    src = (char *)__cc_peek16(SCM + 18);
    len = __cc_peek16(SCM + 20);
    if (len >= cap) {
        scm_err = 254;
        return -1;
    }
    n = len;
    while (n-- > 0)
        *buf++ = *src++;
    *buf = 0;
    return len;
}

int scmeval_sexpr(char *text, char *buf, int cap)
{
    scm_err = 0;
    if (ensure() < 7) {
        scm_err = 251;
        return -1;
    }
    __cc_scm_gate(71, (int)text, 0, 0);
    return copy_result(buf, cap);
}

int scmcall_argv(char *name, int argc, char **argv,
                 char *buf, int cap)
{
    scm_err = 0;
    if (ensure() < 7) {
        scm_err = 251;
        return -1;
    }
    __cc_scm_gate(74, (int)name, (int)argv, argc);
    return copy_result(buf, cap);
}
