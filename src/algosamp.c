/* algosamp.c -- algorithm samples 1: sort and
   search.  The library is ALGO.C (no main); this
   file is the sample main that includes the sections
   it needs, so the pair fits SCI's 16-function cap
   as well as SCC.  Companions: ALGOSAM2.C, ALGOSAM3.C.

   Run (smallc.d88):  SCC: compile ALGOSAMP.C, then
   r ALGOSAMP 4000 / g 4000   labelled demo, no input
   r ALGOSAMP 4000 / g 4000 q data only, one line
   SCI: g 4000 -s ALGOSAMP.C  (argv[0] is the source
   name there, so the q form is SCC-only.)
   Load at 4000, not the usual 8000: the compiled
   body crosses the 0x9000 pool seat (.HISTMOD /
   .CFIO / .SCMCORE live there), so an 8000 load
   gets its tail overwritten.  Reload before each
   run.  Argument form prints data only; the
   exit value is the number of failed self-checks.
   Signature "SCRS" at 0xE680: words [fails,
   binary index, sorted head, sorted tail]. */

#define ALGO_SELECT
#define ALGO_SORT
#define ALGO_SEARCH
#include "ALGO.C"

int quiet;
int ga[10];
int gb[10];
int gtmp[10];

int pr(char *label, int *a, int n)
{
    int i;
    if (!quiet) {
        printf("%s", label);
    }
    for (i = 0; i < n; i++)
        printf(" %d", a[i]);
    puts("");
    return 0;
}

main(argc, argv)
int argc;
int *argv;
{
    int i, fails, idx;
    int *sig;
    char *arg;

    quiet = 0;
    if (argc > 0) {
        arg = argv[0];
        if (arg[0] == 'q')
            quiet = 1;
    }
    fails = 0;

    /* One fixed shuffled array, sorted four ways.
       Each sort gets a fresh copy of the same input
       so the four results must agree exactly. */
    ga[0] = 42; ga[1] = 7; ga[2] = 19; ga[3] = 73;
    ga[4] = 3; ga[5] = 58; ga[6] = 26; ga[7] = 91;
    ga[8] = 35; ga[9] = 12;
    for (i = 0; i < 10; i++) gb[i] = ga[i];
    abubble(gb, 10);
    pr("BUBBLE", gb, 10);
    for (i = 0; i < 10; i++) gb[i] = ga[i];
    ainsert(gb, 10);
    pr("INSERT", gb, 10);
    for (i = 0; i < 10; i++) gb[i] = ga[i];
    aquick(gb, 0, 9);
    pr("QUICK ", gb, 10);
    for (i = 0; i < 10; i++) gb[i] = ga[i];
    amerge(gb, gtmp, 0, 9);
    pr("MERGE ", gb, 10);
    for (i = 1; i < 10; i++) {
        if (gb[i - 1] > gb[i])
            fails++;
    }
    if (gb[0] != 3 || gb[9] != 91)
        fails++;

    /* Search the sorted array both ways, plus a miss. */
    idx = abinary(gb, 10, 58);
    if (!quiet)
        printf("BINARY 58 AT");
    printf(" %d", idx);
    puts("");
    if (idx != 7)
        fails++;
    if (alinear(gb, 10, 58) != 7)
        fails++;
    if (abinary(gb, 10, 50) != -1)
        fails++;
    if (alinear(gb, 10, 50) != -1)
        fails++;

    if (!quiet)
        printf("FAIL");
    printf(" %d", fails);
    puts("");

    sig = (int *)0xE680;
    sig[0] = 0x4353;
    sig[1] = 0x5352;
    sig[2] = 1;
    sig[4] = fails;
    sig[5] = idx;
    sig[6] = gb[0];
    sig[7] = gb[9];
    return fails;
}
