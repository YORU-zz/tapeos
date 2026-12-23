/* fem.c - FEM (File Extended Memory) for CC
 * programs (see fem.h).  The EMM half is a
 * client of the pool services (EPADR, spec
 * 2.4) through the position-independent helpers
 * in src/fem.z80; the shrink half is malloc().
 * One owner key ("FEM1") and one user slot are
 * shared by every handle in the program: the
 * slot is claimed on the first EMM allocation
 * and released when the last EMM handle is
 * freed, so a program that frees what it took
 * leaves the pool as it found it. */
#include "fem.h"
#include "stdlib.h"

extern char __fem_base[];
int __fem_probe2(int base);
int __fem_svc2(int idx, int aval, int hlval,
               int base);

struct femh {
    int kind;           /* FEM_BACKEND_* */
    long size;
    int head;           /* EMM: head page */
    char *mem;          /* MEM: malloc block */
};
static struct femh handles[FEM_MAXHANDLE];
static int lasterr;
static int userslot;    /* slot + 1, 0 = none */
static char key[4] = { 'F', 'E', 'M', '1' };
static char desc[16];   /* transfer descriptor */

static int base(void)
{
    return (int)__fem_base;
}
static int poolerr(void)
{
    return __fem_base[7] & 255;
}
static int svc(int idx, int aval, int hlval)
{
    return __fem_svc2(idx, aval, hlval, base());
}

int fem_error(void)
{
    return lasterr;
}

int fem_available(void)
{
    if (__fem_probe2(base()) == 0) {
        lasterr = 0;
        return 1;
    }
    lasterr = FEM_ENOEMM;
    return 0;
}

long fem_capacity(void)
{
    int free_pages;
    free_pages = svc(2, 0, 0);  /* report */
    if (poolerr() != 0) {
        lasterr = poolerr();
        return -1L;
    }
    lasterr = 0;
    return (long)free_pages * 4096L;
}

static struct femh *lookup(int h)
{
    if (h < 1 || h > FEM_MAXHANDLE)
        return NULL;
    if (handles[h - 1].kind == FEM_BACKEND_NONE)
        return NULL;
    return &handles[h - 1];
}

int fem_alloc(long size)
{
    int i;
    int pages;
    int head;
    struct femh *e;
    e = NULL;
    for (i = 0; i < FEM_MAXHANDLE; i++)
        if (handles[i].kind == FEM_BACKEND_NONE) {
            e = &handles[i];
            break;
        }
    if (e == NULL) {
        lasterr = FEM_ETABLE;
        return 0;
    }
    if (size <= 0 || size > FEM_MAXSIZE) {
        lasterr = FEM_EINVAL;
        return 0;
    }
    /* EMM first: payload is pages*4096 - 16. */
    pages = (int)((size + 16L + 4095L) / 4096L);
    if (__fem_probe2(base()) == 0) {
        if (userslot == 0) {
            int slot;
            slot = svc(4, 0, (int)key);
            /* user start returns the slot in A,
             * which the helper does not surface;
             * DE carries the slot too (spec 2.4
             * service 4), stashed at base+8. */
            if (poolerr() == 0)
                userslot = (__fem_base[8] & 255) + 1;
        }
        if (userslot != 0) {
            head = svc(6, userslot, pages);
            if (poolerr() == 0) {
                e->kind = FEM_BACKEND_EMM;
                e->size = size;
                e->head = head;
                e->mem = NULL;
                lasterr = 0;
                return i + 1;
            }
            lasterr = poolerr();
        } else
            lasterr = poolerr();
    } else
        lasterr = FEM_ENOEMM;
    /* Shrink: main memory.  malloc takes an int,
     * so a region past the signed range cannot
     * fall back (the heap could not hold it
     * either); that is FEM_EMEM, not a wrap. */
    if (size <= 32767L) {
        char *p;
        p = (char *)malloc((int)size);
        if (p != NULL) {
            e->kind = FEM_BACKEND_MEM;
            e->size = size;
            e->head = 0;
            e->mem = p;
            lasterr = 0;
            return i + 1;
        }
    }
    if (size <= 32767L)
        lasterr = FEM_EMEM;
    return 0;
}

int fem_free(int h)
{
    struct femh *e;
    int i;
    int emmleft;
    e = lookup(h);
    if (e == NULL) {
        lasterr = FEM_EHANDLE;
        return -1;
    }
    if (e->kind == FEM_BACKEND_EMM) {
        svc(7, 0, e->head);
        if (poolerr() != 0) {
            lasterr = poolerr();
            return -1;
        }
    } else
        free(e->mem);
    e->kind = FEM_BACKEND_NONE;
    e->size = 0;
    e->head = 0;
    e->mem = NULL;
    lasterr = 0;
    /* Last EMM handle gone: end the user so the
     * slot does not stay claimed.  Failure here
     * (extents we do not know about) keeps the
     * slot; the next alloc reuses it. */
    emmleft = 0;
    for (i = 0; i < FEM_MAXHANDLE; i++)
        if (handles[i].kind == FEM_BACKEND_EMM)
            emmleft = 1;
    if (!emmleft && userslot != 0) {
        svc(5, userslot - 1, 0);
        if (poolerr() == 0)
            userslot = 0;
    }
    return 0;
}

int fem_free_all(void)
{
    int i;
    int n;
    n = 0;
    for (i = 1; i <= FEM_MAXHANDLE; i++)
        if (lookup(i) != NULL && fem_free(i) == 0)
            n++;
    return n;
}

long fem_size(int h)
{
    struct femh *e;
    e = lookup(h);
    if (e == NULL) {
        lasterr = FEM_EHANDLE;
        return -1L;
    }
    lasterr = 0;
    return e->size;
}

int fem_backend(int h)
{
    struct femh *e;
    e = lookup(h);
    if (e == NULL) {
        lasterr = FEM_EHANDLE;
        return FEM_BACKEND_NONE;
    }
    lasterr = 0;
    return e->kind;
}

static int fem_xfer(int h, long off, void *buf,
                    int len, int write)
{
    struct femh *e;
    long avail;
    int n;
    int done;
    e = lookup(h);
    if (e == NULL) {
        lasterr = FEM_EHANDLE;
        return -1;
    }
    if (buf == NULL || len <= 0 || off < 0 ||
        off >= e->size) {
        lasterr = FEM_EINVAL;
        return -1;
    }
    avail = e->size - off;
    n = len;
    if ((long)n > avail)
        n = (int)avail;
    if (e->kind == FEM_BACKEND_MEM) {
        char *p;
        char *q;
        int i;
        p = e->mem + (int)off;
        q = (char *)buf;
        for (i = 0; i < n; i++)
            if (write)
                p[i] = q[i];
            else
                q[i] = p[i];
        lasterr = 0;
        return n;
    }
    done = 0;
    while (done < n) {
        int chunk;
        int moved;
        int i;
        chunk = n - done;
        desc[0] = e->head & 255;
        desc[1] = (e->head >> 8) & 255;
        desc[2] = chunk & 255;
        desc[3] = (chunk >> 8) & 255;
        desc[4] = ((int)buf + done) & 255;
        desc[5] = (((int)buf + done) >> 8) & 255;
        desc[6] = (int)(off + done) & 255;
        desc[7] = (int)((off + done) >> 8) & 255;
        for (i = 8; i < 16; i++)
            desc[i] = 0;
        moved = svc(write ? 9 : 8, 0, (int)desc);
        if (poolerr() != 0) {
            lasterr = poolerr();
            return done > 0 ? done : -1;
        }
        if (moved == 0)
            break;      /* extent end (clamped) */
        done += moved;
    }
    lasterr = 0;
    return done;
}

int fem_read(int h, long off, void *buf, int len)
{
    return fem_xfer(h, off, buf, len, 0);
}

int fem_write(int h, long off, void *buf, int len)
{
    return fem_xfer(h, off, buf, len, 1);
}
