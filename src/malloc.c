/* malloc.c - CC library heap (see stdlib.h).
 *
 * CLIB2.A member (MALLOC.OBJ; CLIB.A itself
 * is within 6.5 KB of the 64 KB archive limit) so programs
 * that never allocate do not pay for it, and so it
 * does not drag stdio in through errno: failures
 * return NULL and errno is not set.
 *
 * The heap is the free main memory after the program
 * image: from __end (the linker-defined image end,
 * tools/tlink.py and TLINK both provide it) up to
 * 0x9000 when the image ends below the 0x9000 pool
 * seat, so CFIO/SCMCORE/HOOKSV pool modules loaded
 * there survive; when the image already occupies
 * the pool seat, up to 0xC600 (the TISH resident
 * seat; EPOOL at 0xD000 and the shell stack below
 * 0xE000 are above that).  A program that knows it
 * will not use the pool seat may raise the limit
 * by setting __malloc_limit before the first
 * allocation; later changes are ignored.  This
 * assumes a normal 0x4000 program image, not an
 * overlay-resident one (CC itself does not use it).
 * When the image extends into the pool seat, a
 * later pool-module load (CFIO for fopen, SCMCORE)
 * overwrites the image tail, malloc code and heap
 * blocks included -- the standing pool-seat
 * limitation, same as printf %f in MATHLIB.A.
 *
 * First-fit free list in address order, split on
 * allocation, coalesced with both neighbours on
 * free.  Blocks are even-aligned with a 4-byte
 * header (size with the in-use flag in bit 0, free
 * list link).  free(NULL) is a no-op; freeing a
 * pointer outside the heap, not from malloc, or
 * already free is ignored rather than corrupting
 * the list.  realloc may move the block; on
 * failure the old block is untouched.
 */
#include "stdlib.h"

extern char __end[];  /* array form: &scalar
                         * would load its value */

int __malloc_limit;

struct blk {
    unsigned int size;  /* total bytes, bit0 = used */
    struct blk *next;
};

static struct blk *head;
static unsigned int base;
static unsigned int top;
static int ready;

static int init(void)
{
    struct blk *b;
    if (ready)
        return head != NULL;
    ready = 1;
    base = (unsigned int)__end;
    base = (base + 1) & ~1;
    top = (unsigned int)__malloc_limit;
    if (top == 0)
        top = base < 0x9000 ? 0x9000 : 0xC600;
    top &= ~1;
    if (top <= base + 8)
        return 0;
    b = (struct blk *)base;
    b->size = top - base;
    b->next = NULL;
    head = b;
    return 1;
}

/* block bytes needed for n payload bytes */
static unsigned int need(int n)
{
    unsigned int w;
    w = (unsigned int)n + 5;
    w &= ~1;
    return w < 8 ? 8 : w;
}

void *malloc(int n)
{
    unsigned int w;
    struct blk *b;
    struct blk *prev;
    struct blk *rest;
    if (n < 0 || !init())
        return NULL;
    w = need(n);
    prev = NULL;
    for (b = head; b != NULL; b = b->next) {
        if (b->size >= w) {
            if (b->size - w >= 8) {
                rest = (struct blk *)
                    ((unsigned int)b + w);
                rest->size = b->size - w;
                rest->next = b->next;
                b->size = w;
                if (prev)
                    prev->next = rest;
                else
                    head = rest;
            } else if (prev)
                prev->next = b->next;
            else
                head = b->next;
            b->size |= 1;
            return (void *)(b + 1);
        }
        prev = b;
    }
    return NULL;
}

void free(void *p)
{
    struct blk *b;
    struct blk *prev;
    struct blk *cur;
    if (p == NULL || !ready)
        return;
    b = (struct blk *)p - 1;
    if ((unsigned int)b < base ||
        (unsigned int)b >= top ||
        ((unsigned int)p & 1) || !(b->size & 1))
        return;
    b->size &= ~1;
    prev = NULL;
    cur = head;
    while (cur != NULL && cur < b) {
        prev = cur;
        cur = cur->next;
    }
    b->next = cur;
    if (prev)
        prev->next = b;
    else
        head = b;
    if (cur != NULL &&
        (unsigned int)b + b->size == (unsigned int)cur) {
        b->size += cur->size;
        b->next = cur->next;
    }
    if (prev != NULL &&
        (unsigned int)prev + prev->size ==
            (unsigned int)b) {
        prev->size += b->size;
        prev->next = b->next;
    }
}

void *calloc(int count, int size)
{
    unsigned char *p;
    int total;
    int i;
    if (count < 0 || size < 0 ||
        (count != 0 && size > 32767 / count))
        return NULL;
    total = count * size;
    p = (unsigned char *)malloc(total);
    if (p == NULL)
        return NULL;
    for (i = 0; i < total; i++)
        p[i] = 0;
    return (void *)p;
}

void *realloc(void *p, int n)
{
    struct blk *b;
    struct blk *rest;
    unsigned int w;
    unsigned int old;
    unsigned char *np;
    unsigned char *op;
    unsigned int i;
    if (p == NULL)
        return malloc(n);
    if (n <= 0) {
        free(p);
        return NULL;
    }
    if (!ready)
        return NULL;
    b = (struct blk *)p - 1;
    if (!(b->size & 1))
        return NULL;
    w = need(n);
    if (w <= (b->size & ~1)) {
        if ((b->size & ~1) - w >= 8) {
            rest = (struct blk *)
                ((unsigned int)b + w);
            rest->size = ((b->size & ~1) - w) | 1;
            b->size = w | 1;
            free((void *)(rest + 1));
        }
        return p;
    }
    old = (b->size & ~1) - 4;
    np = (unsigned char *)malloc(n);
    if (np == NULL)
        return NULL;
    op = (unsigned char *)p;
    for (i = 0; i < old; i++)
        np[i] = op[i];
    free(p);
    return (void *)np;
}
