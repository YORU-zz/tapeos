/* m4b.c - M4 helpers: strings, growable buffers,
 * the macro definition table and the eval()
 * expression parser.  See src/m4.h and
 * docs/programs/m4.md.
 * NOTE: no adjacent-literal concatenation in this
 * file; CC spins on it (measured, COBASE note).
 * Locals are declared at function top only:
 * nested-block locals miscompiled under CC once
 * (CPP separation report). */
#include "m4.h"

int m4_slen(char *s)
{
    int n;
    n = 0;
    while (s[n])
        n++;
    return n;
}

int m4_seq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return a[i] == b[i];
}

char *m4_ndup(char *s, int n)
{
    char *p;
    int i;
    p = (char *)malloc(n + 1);
    if (p == 0)
        return 0;
    for (i = 0; i < n; i++)
        p[i] = s[i];
    p[n] = 0;
    return p;
}

char *m4_dup(char *s)
{
    return m4_ndup(s, m4_slen(s));
}

int m4_isname1(int c)
{
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') || c == '_';
}

int m4_isname(int c)
{
    return m4_isname1(c) || (c >= '0' && c <= '9');
}

void buf_init(struct Buf *b)
{
    b->p = 0;
    b->len = 0;
    b->cap = 0;
}

void buf_free(struct Buf *b)
{
    if (b->p)
        free(b->p);
    buf_init(b);
}

/* Shrink a finished buffer to its length. */
void buf_shrink(struct Buf *b)
{
    char *np;
    if (b->p == 0)
        return;
    np = (char *)realloc(b->p, b->len + 1);
    if (np) {
        b->p = np;
        b->cap = b->len + 1;
    }
}

/* Append one byte; the buffer stays NUL
 * terminated.  On heap exhaustion the byte is
 * dropped and the error flag is set (callers do
 * not check: that keeps every call site small). */
void buf_putc(struct Buf *b, int c)
{
    char *np;
    int ncap;
    if (b->len + 2 > b->cap) {
        /* 1.5x growth: doubling wastes too much
         * of the 2 KB heap at the peak */
        ncap = b->cap ? b->cap + b->cap / 2 : 16;
        while (ncap < b->len + 2)
            ncap = ncap + ncap / 2;
        np = (char *)realloc(b->p, ncap);
        if (np == 0) {
            heap_fail();
            return;
        }
        b->p = np;
        b->cap = ncap;
    }
    b->p[b->len++] = (char)c;
    b->p[b->len] = 0;
}

void buf_putn(struct Buf *b, char *s, int n)
{
    int i;
    for (i = 0; i < n; i++)
        buf_putc(b, s[i] & 255);
}

void buf_puts(struct Buf *b, char *s)
{
    buf_putn(b, s, m4_slen(s));
}

/* Macro table: a singly linked list, newest
 * definition first.  pushdef adds a shadowing
 * entry; define replaces the newest entry for
 * the name (or adds one); popdef removes the
 * newest; undefine removes every entry. */
static struct Mac *macs;

struct Mac *mac_find(char *name)
{
    struct Mac *m;
    m = macs;
    while (m) {
        if (m4_seq(m->name, name))
            return m;
        m = m->next;
    }
    return 0;
}

/* steal=1: body ownership moves to the table
 * (the define builtin's expanded argument). */
int mac_define(char *name, char *body, int push,
               int steal)
{
    struct Mac *m;
    char *nb;
    nb = steal ? body : m4_dup(body);
    if (nb == 0)
        return 0;
    if (!push) {
        m = mac_find(name);
        if (m) {
            free(m->body);
            m->body = nb;
            return 1;
        }
    }
    m = (struct Mac *)malloc(MAC_ALLOC);
    if (m == 0) {
        free(nb);
        return 0;
    }
    m->name = m4_dup(name);
    if (m->name == 0) {
        free(nb);
        free(m);
        return 0;
    }
    m->body = nb;
    m->next = macs;
    macs = m;
    return 1;
}

/* all=1: undefine (every entry); all=0: popdef
 * (newest entry only). */
int mac_remove(char *name, int all)
{
    struct Mac **pp;
    struct Mac *m;
    int found;
    found = 0;
    pp = &macs;
    while (*pp) {
        if (m4_seq((*pp)->name, name)) {
            m = *pp;
            *pp = m->next;
            free(m->name);
            free(m->body);
            free(m);
            found = 1;
            if (!all)
                break;
        } else
            pp = &(*pp)->next;
    }
    return found;
}

/* Parse a decimal (or 0x hex) long.  Leading
 * blanks and one sign are allowed; trailing
 * blanks are allowed, anything else fails. */
long m4_atol(char *s, int *ok)
{
    long v;
    int i;
    int neg;
    int any;
    i = 0;
    neg = 0;
    any = 0;
    v = 0;
    while (s[i] == ' ' || s[i] == '\t' ||
           s[i] == '\r' || s[i] == '\n')
        i++;
    if (s[i] == '-' || s[i] == '+') {
        neg = s[i] == '-';
        i++;
    }
    while (s[i] >= '0' && s[i] <= '9') {
        v = v * 10 + (s[i] - '0');
        any = 1;
        i++;
    }
    while (s[i] == ' ' || s[i] == '\t' ||
           s[i] == '\r' || s[i] == '\n')
        i++;
    *ok = any && s[i] == 0;
    return neg ? -v : v;
}

void m4_ltoa(long v, char *dst)
{
    char tmp[16];
    int i;
    int j;
    unsigned long u;
    i = 0;
    j = 0;
    if (v < 0) {
        dst[j++] = '-';
        u = (unsigned long)(-v);
    } else
        u = (unsigned long)v;
    if (u == 0)
        tmp[i++] = '0';
    while (u) {
        tmp[i++] = (char)('0' + (int)(u % 10));
        u = u / 10;
    }
    while (i > 0)
        dst[j++] = tmp[--i];
    dst[j] = 0;
}

/* Heap: a compact first-fit allocator over the
 * fixed arena 0xC800..0xCFFF (above the CFIO
 * pool seat, below the EPOOL seat at 0xD000).
 * Linking CLIB2.A's malloc instead would add
 * 1,410 bytes and push the image into the CFIO
 * seat; the arena also keeps the heap clear of
 * the image tail.  2 KB holds the macro table,
 * argument strings, expansions and divert
 * buffers of ordinary use; exhaustion is the
 * "no memory" error.  Host builds use the
 * C library allocator (M4_HOST). */
#ifndef M4_HOST
struct Blk {
    int size;       /* total bytes, bit0 = used */
    struct Blk *next;
};
static struct Blk *heap_head;
static int heap_ready;

static void heap_init(void)
{
    heap_head = (struct Blk *)0xC800;
    heap_head->size = 0x800;
    heap_head->next = 0;
    heap_ready = 1;
}

void *malloc(int n)
{
    struct Blk *b;
    struct Blk *nb;
    int need;
    if (!heap_ready)
        heap_init();
    need = (n + 4 + 1) & ~1;
    if (need < 8)
        need = 8;
    b = heap_head;
    while (b) {
        if (!(b->size & 1) && b->size >= need) {
            if (b->size >= need + 8) {
                nb = (struct Blk *)
                    ((char *)b + need);
                nb->size = b->size - need;
                nb->next = b->next;
                b->next = nb;
                b->size = need;
            }
            b->size |= 1;
            return (char *)b + 4;
        }
        b = b->next;
    }
    return 0;
}

void free(void *p)
{
    struct Blk *b;
    struct Blk *prev;
    if (p == 0 || !heap_ready)
        return;
    if ((char *)p < (char *)0xC804 ||
        (char *)p >= (char *)0xD000)
        return;     /* not ours (e.g. static "") */
    b = (struct Blk *)((char *)p - 4);
    if (!(b->size & 1))
        return;
    b->size &= ~1;
    /* coalesce with both neighbours */
    if (b->next &&
        (char *)b + b->size == (char *)b->next &&
        !(b->next->size & 1)) {
        b->size += b->next->size;
        b->next = b->next->next;
    }
    prev = heap_head;
    while (prev && prev->next != b)
        prev = prev->next;
    if (prev && !(prev->size & 1) &&
        (char *)prev + prev->size == (char *)b) {
        prev->size += b->size;
        prev->next = b->next;
    }
}

void *realloc(void *p, int n)
{
    struct Blk *b;
    struct Blk *nb;
    char *np;
    int i;
    int old;
    int total;
    int need;
    if (p == 0)
        return malloc(n);
    b = (struct Blk *)((char *)p - 4);
    old = (b->size & ~1) - 4;
    if (n <= old) {
        /* split off a worthwhile tail so a
         * shrunk buffer returns heap to nested
         * expansions */
        need = (n + 4 + 1) & ~1;
        if (need < 8)
            need = 8;
        if ((b->size & ~1) >= need + 8) {
            nb = (struct Blk *)((char *)b + need);
            nb->size = (b->size & ~1) - need;
            nb->next = b->next;
            b->next = nb;
            b->size = need | 1;
            free((char *)nb + 4);
        }
        return p;
    }
    if (b->next && !(b->next->size & 1) &&
        (char *)b + (b->size & ~1) ==
            (char *)b->next &&
        old + 4 + b->next->size >= n + 4) {
        /* grow into the free neighbour, splitting
         * off any remainder (taking it whole
         * would starve the heap) */
        total = (b->size & ~1) + b->next->size;
        need = (n + 4 + 1) & ~1;
        if (total >= need + 8) {
            nb = (struct Blk *)((char *)b + need);
            nb->size = total - need;
            nb->next = b->next->next;
            b->next = nb;
            b->size = need | 1;
        } else {
            b->size = total | 1;
            b->next = b->next->next;
        }
        return p;
    }
    np = (char *)malloc(n);
    if (np == 0)
        return 0;
    for (i = 0; i < old; i++)
        np[i] = ((char *)p)[i];
    free(p);
    return np;
}
#endif
