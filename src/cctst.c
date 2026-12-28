/* cctst.c - CC codegen regression self-test
 * (2026-12-19): the three measured CC defects
 * from the Tiny Python report -- local arrays
 * over 127 bytes (far frame offsets), pointer
 * arithmetic on a local array (b + i loaded the
 * array contents instead of its address), and
 * post-increment subscript crossing 256
 * (__ixincv returned the new high byte with the
 * old low byte).  Link CCRT + CCTST + CLIB4.A +
 * CLIB3.A + CLIB2.A + CLIB.A + MATHLIB.A.
 * Prints "CCTST OK" and leaves evidence at
 * 0xE680.  Also builds with host gcc. */
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

static int fails;
static char gbuf[1024];

static void ck(int cond, char *name)
{
    if (!cond) {
        printf("FAIL %s\r\n", name);
        fails++;
    }
}

/* frameless chain: at -Os these prologues become
 * call __enter0.  The first __enter0 returned to
 * the saved IX value instead of the body, so any
 * frameless call crashed (THSP mes, 2026-12-21).
 * CCTST is built -Os so this stays covered. */
static int fl_add(int a, int b)
{
    return a + b;
}
static int fl_wrap(int v)
{
    return fl_add(v, 1);
}

/* b + i and i + b on a local array (the TIAD
 * out_i shape), plus b[--i] */
static int fmt275(char *dst)
{
    char b[16];
    int i;
    int v;
    v = 275;
    i = 15;
    b[i] = 0;
    while (v > 0) {
        b[--i] = 48 + v % 10;
        v = v / 10;
    }
    strcpy(dst, b + i);
    return i;
}

static int far_local(int x)
{
    char b[200];
    int y;
    int i;
    y = 7;
    b[0] = 65;
    b[199] = 66;
    i = 100;
    b[i] = 67;
    if (b[0] + b[199] + b[i] != 65 + 66 + 67)
        return 0;
    if (x + y != x + 7 || y + x != x + 7)
        return 0;
    y++;
    ++y;
    y += 3;
    if (y != 12)
        return 0;
    while (y < 300)
        y++;
    if (y != 300)
        return 0;
    strcpy(b, "far");
    if (strcmp(b, "far") != 0)
        return 0;
    if (strcmp(i - 100 + b, "far") != 0)
        return 0;
    return 1;
}

struct Big {
    char b[200];
    int x;
};

/* struct by value (B35): argument, return, odd
   size, and a struct between scalar arguments */
struct Pt {
    int x;
    int y;
    char tag;
};
static int pt_sum(int a, struct Pt p, int b)
{
    return a + p.x + p.y + p.tag + b;
}
static struct Pt pt_make(int x, int y)
{
    struct Pt p;
    p.x = x;
    p.y = y;
    p.tag = 3;
    return p;
}

int main(void)
{
    char dst[16];
    char b[64];
    char *p;
    int i;
    int len;
    int old;
    struct Big s;
    char grid[20][20];

    fails = 0;
    /* frameless __enter0 chain (-Os) */
    ck(fl_wrap(41) == 42, "enter0-wrap");
    ck(fl_add(20, 22) == 42, "enter0-add");
    /* local array pointer arithmetic */
    ck(fmt275(dst) == 12, "fmt-i");
    ck(strcmp(dst, "275") == 0, "fmt275");
    strcpy(b, "hello");
    ck(strcmp(b + 1, "ello") == 0, "b+i");
    ck(strcmp(1 + b, "ello") == 0, "i+b");
    ck(strcmp(gbuf + 0, "") == 0, "gb+i");
    strcpy(gbuf, "global");
    ck(strcmp(2 + gbuf, "obal") == 0, "i+gb");
    ck(b == b, "b==b");
    ck(b != gbuf, "b!=gb");
    ck(gbuf == gbuf, "gb==gb");
    p = b;
    p += 2;
    ck(strcmp(p, "llo") == 0, "p+=2");
    ck((b + 5) - b == 5, "ptrdiff");
    i = 12345;
    ck(*&i == 12345, "addr-deref");
    ck((&i + 1) - &i == 1, "addr-diff");

    /* post-inc/dec subscript crossing 256 */
    len = 254;
    gbuf[len++] = 65;
    gbuf[len++] = 66;
    gbuf[len++] = 67;
    gbuf[len++] = 68;
    ck(len == 258, "len-inc");
    ck(gbuf[254] == 65 && gbuf[255] == 66 &&
        gbuf[256] == 67 && gbuf[257] == 68,
        "buf-lenpp");
    len = 256;
    old = len--;
    ck(old == 256 && len == 255, "len-dec-old");
    gbuf[len--] = 69;
    ck(gbuf[255] == 69 && len == 254, "buf-lenmm");
    len = 255;
    old = len++;
    ck(old == 255 && len == 256, "len-inc-old");

    /* far locals past a >127-byte array */
    ck(far_local(10), "far-local");
    s.x = 9;
    s.b[0] = 68;
    s.b[199] = 69;
    ck(s.x + s.b[0] + s.b[199] == 9 + 68 + 69,
        "struct-big");
    grid[3][4] = 70;
    grid[19][19] = 71;
    ck(grid[3][4] + grid[19][19] == 70 + 71,
        "grid-sum");
    gbuf[0] = 65;
    ck(gbuf[0] + grid[3][4] == 65 + 70,
        "gchar-sum");
    ck(grid[3][4] + grid[19][19] == 70 + 71,
        "grid");

    /* struct by value (B35) */
    {
        struct Pt p;
        struct Pt q;
        p = pt_make(10, 20);
        ck(p.x == 10 && p.y == 20 && p.tag == 3,
            "struct-ret");
        ck(pt_sum(1, p, 2) == 1 + 10 + 20 + 3 + 2,
            "struct-arg");
        q = pt_make(5, 6);
        ck(pt_sum(0, q, 0) == 5 + 6 + 3,
            "struct-arg2");
        ck(p.x == 10, "struct-copy");
    }

    printf("CCTST fails=%d\r\n", fails);
    if (fails == 0)
        printf("CCTST OK\r\n");
#ifdef __CC__
    {
        char *ev;
        ev = (char *)0xE680;
        ev[0] = 'C'; ev[1] = 'C'; ev[2] = 'T';
        ev[3] = 'K'; ev[4] = fails;
    }
#endif
    exit(fails);
    return fails;
}
