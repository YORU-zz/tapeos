/* femtst.c - FEM self-test (2026-12-24).
 * With the EMM pool it allocates 40000 bytes
 * (past the main-memory heap and past the
 * signed-int line); without it, 2000 bytes so
 * the malloc fallback is exercised instead.
 * Prints one FEM OK / FEM NG line; argument
 * form is silent apart from that verdict line
 * (this is a test program, not a filter). */
#include "stdio.h"
#include "fem.h"

static char buf[64];
static int fails;

static void expect(int cond, char *what)
{
    if (!cond) {
        printf("FEM NG %s err=%d\r\n", what,
               fem_error());
        fails++;
    }
}

static void roundtrip(int h, long off, int seed)
{
    int i;
    for (i = 0; i < 64; i++)
        buf[i] = (char)(seed + i);
    expect(fem_write(h, off, buf, 64) == 64,
           "write");
    for (i = 0; i < 64; i++)
        buf[i] = 0;
    expect(fem_read(h, off, buf, 64) == 64,
           "read");
    for (i = 0; i < 64; i++)
        if (buf[i] != (char)(seed + i)) {
            expect(0, "data");
            return;
        }
}

int main(void)
{
    int h;
    int h2;
    long size;
    int avail;
    avail = fem_available();
    size = avail ? 40000L : 2000L;
    h = fem_alloc(size);
    expect(h != 0, "alloc");
    if (h == 0)
        return 1;
    expect(fem_size(h) == size, "size");
    expect(fem_backend(h) ==
           (avail ? FEM_BACKEND_EMM
                  : FEM_BACKEND_MEM),
           "backend");
    roundtrip(h, 0L, 1);
    roundtrip(h, size / 2, 40);
    roundtrip(h, size - 64L, 90);
    /* clamp at the region end */
    expect(fem_read(h, size - 10L, buf, 64) == 10,
           "clamp");
    expect(fem_read(h, size, buf, 1) == -1,
           "past-end");
    expect(fem_error() == FEM_EINVAL, "errno");
    h2 = fem_alloc(100L);
    expect(h2 != 0 && h2 != h, "alloc2");
    roundtrip(h2, 36L, 7);
    expect(fem_free(h2) == 0, "free2");
    expect(fem_free(h2) == -1, "double-free");
    expect(fem_error() == FEM_EHANDLE, "herr");
    expect(fem_free_all() == 1, "free-all");
    expect(fem_alloc(0L) == 0, "alloc0");
    if (fails == 0)
        printf("FEM OK avail=%d size=%ld\r\n",
               avail, size);
    return fails != 0;
}
