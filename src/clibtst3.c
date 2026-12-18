/* clibtst3.c - clib full-set self-test, scanf /
 * float half (2026-12-18).  time/locale/perror
 * checks are in CLIBTST.C.  Link CCRT +
 * CLIBTST3 + CLIB4.A + CLIB3.A + CLIB2.A +
 * CLIB.A + MATHLIB.A.  Prints "CLIBTST3 OK" and
 * leaves evidence at 0xE680. */
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

static int fails;

int main(int argc, char **argv)
{
    char buf[64];
    char *end;
    float fv;
    int iv;
    int key;
    long lv;
    char sv[16];

    fails = 0;
    /* strtod */
    fv = (float)strtod("2.5e2x", &end);
    if (fv != 250.0 || *end != 'x')
        fails++;
    /* sscanf */
    if (sscanf("  -42 123456 hello 2.5",
               "%d %ld %s %f", &iv, &lv, sv, &fv) != 4)
        fails++;
    if (iv != -42 || lv != 123456L ||
        strcmp(sv, "hello") != 0 || fv != 2.5)
        fails++;
    if (sscanf("ff 17", "%x %o", &iv, &key) != 2 ||
        iv != 255 || key != 15)
        fails++;
    if (sscanf("abc123", "%3s%d", sv, &iv) != 2 ||
        strcmp(sv, "abc") != 0 || iv != 123)
        fails++;
    if (sscanf("skip 9", "%*s %d", &iv) != 1 ||
        iv != 9)
        fails++;
    if (sscanf("a1b2", "%[a-z]%d", sv, &iv) != 2 ||
        strcmp(sv, "a") != 0 || iv != 1)
        fails++;
    if (sscanf("  % 7", " %% %d", &iv) != 1 ||
        iv != 7)
        fails++;
    /* malloc-backed: strdup/setenv (CLIBTST image
       is too large for a heap) */
    {
        char *dup;
        dup = strdup("dupme");
        if (dup == NULL || strcmp(dup, "dupme") != 0)
            fails++;
        free(dup);
    }
    if (setenv("CLIBTST_X", "7", 1) != 0 ||
        strcmp(getenv("CLIBTST_X"), "7") != 0)
        fails++;
    unsetenv("CLIBTST_X");
    if (getenv("CLIBTST_X") != NULL)
        fails++;
    printf("CLIBTST3 fails=%d\r\n", fails);
    if (fails == 0)
        printf("CLIBTST3 OK\r\n");
#ifdef __CC__
    {
        char *ev;
        ev = (char *)0xE680;
        ev[0] = 'C'; ev[1] = 'L'; ev[2] = '3';
        ev[3] = 'K'; ev[4] = fails;
    }
#endif
    return fails;
}
