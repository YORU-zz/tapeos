/* algosam2.c -- algorithm samples 2: string and
   graph.  The library is ALGO.C (no main); this file
   is the sample main that includes the sections it
   needs, so the pair fits SCI's 16-function cap as
   well as SCC.  Companions: ALGOSAMP.C, ALGOSAM3.C.

   Run (smallc.d88):  SCC: compile ALGOSAM2.C, then
   r ALGOSAM2 4000 / g 4000   labelled demo, no input
   r ALGOSAM2 4000 / g 4000 q data only, one line
   SCI: g 4000 -s ALGOSAM2.C  (argv[0] is the source
   name there, so the q form is SCC-only.)
   Load at 4000, not the usual 8000: the compiled
   body crosses the 0x9000 pool seat (.HISTMOD /
   .CFIO / .SCMCORE live there), so an 8000 load
   gets its tail overwritten.  Reload before each
   run.  Argument form prints data only; the
   exit value is the number of failed self-checks.
   Signature "SCRS" at 0xE680: words [fails,
   KMP index, Dijkstra cost to node 5]. */

#define ALGO_SELECT
#define ALGO_STRING
#define ALGO_GRAPH
#include "ALGO.C"

int quiet;
int gg[36];
int gdist[6];
int gvis[6];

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

    /* KMP: find "pattern" inside a longer text, and
       confirm a miss returns -1. */
    idx = akmp("the quick brown pattern jumps", "pattern");
    if (!quiet)
        printf("KMP");
    printf(" %d", idx);
    puts("");
    if (idx != 16)
        fails++;
    if (akmp("aaaaab", "aaab") != 2)
        fails++;
    if (akmp("hello", "z") != -1)
        fails++;

    /* One 6-node weighted graph for BFS, DFS and
       Dijkstra.  Edges (undirected):
       0-1(2) 0-2(5) 1-2(1) 1-3(4) 2-4(3) 3-4(1)
       3-5(6) 4-5(2).  Cheapest 0->5 is 0-1-2-4-5
       costing 2+1+3+2 = 8, not the direct-looking
       0-2-4-5 = 10: that is Dijkstra's lesson. */
    for (i = 0; i < 36; i++)
        gg[i] = 0;
    gg[0 * 6 + 1] = 2; gg[1 * 6 + 0] = 2;
    gg[0 * 6 + 2] = 5; gg[2 * 6 + 0] = 5;
    gg[1 * 6 + 2] = 1; gg[2 * 6 + 1] = 1;
    gg[1 * 6 + 3] = 4; gg[3 * 6 + 1] = 4;
    gg[2 * 6 + 4] = 3; gg[4 * 6 + 2] = 3;
    gg[3 * 6 + 4] = 1; gg[4 * 6 + 3] = 1;
    gg[3 * 6 + 5] = 6; gg[5 * 6 + 3] = 6;
    gg[4 * 6 + 5] = 2; gg[5 * 6 + 4] = 2;

    abfs(gg, 6, 0, gdist);
    pr("BFS   ", gdist, 6);
    if (gdist[5] != 3 || gdist[3] != 2)
        fails++;
    for (i = 0; i < 6; i++)
        gvis[i] = 0;
    adfs(gg, 6, 0, gvis, 1);
    pr("DFS   ", gvis, 6);
    for (i = 0; i < 6; i++) {
        if (!gvis[i])
            fails++;
    }
    adijk(gg, 6, 0, gdist);
    pr("DIJK  ", gdist, 6);
    if (gdist[5] != 8 || gdist[2] != 3)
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
    sig[6] = gdist[5];
    return fails;
}
