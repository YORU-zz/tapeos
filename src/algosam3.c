/* algosam3.c -- algorithm samples 3: numeric and
   codec.  The library is ALGO.C (no main); this file
   is the sample main that includes the sections it
   needs, so the pair fits SCI's 16-function cap as
   well as SCC.  Companions: ALGOSAMP.C, ALGOSAM2.C.
   Samples are split three ways because one program
   holding every section outgrows SCI (error 6).

   Run (smallc.d88):  SCC: compile ALGOSAM3.C, then
   r ALGOSAM3 4000 / g 4000   labelled demo, no input
   r ALGOSAM3 4000 / g 4000 q data only
   SCI: g 4000 -s ALGOSAM3.C  (argv[0] is the source
   name there, so the q form is SCC-only.)
   Load at 4000, not the usual 8000: the compiled
   body crosses the 0x9000 pool seat (.HISTMOD /
   .CFIO / .SCMCORE live there), so an 8000 load
   gets its tail overwritten.  Reload before each
   run.  Argument form prints data only; the
   exit value is the number of failed self-checks.
   The codec part is teaching material (RLE, XOR,
   Caesar) with exact encode/decode pairs; practical
   compression/cipher tools are separate later work.
   Signature "SCRS" at 0xE680: words [fails, gcd,
   prime count, 2^10, RLE lengths]. */

#define ALGO_SELECT
#define ALGO_NUM
#define ALGO_CODEC
#include "ALGO.C"

int quiet;
int primes[40];
char buf[40];
char enc[80];
char dec[40];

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
    int i, fails, g, pc, pw, elen, dlen;
    int *sig;
    char *arg;

    quiet = 0;
    if (argc > 0) {
        arg = argv[0];
        if (arg[0] == 'q')
            quiet = 1;
    }
    fails = 0;

    /* Numeric trio: Euclid, sieve, binary power. */
    g = agcd(1071, 462);
    pc = asieve(50, primes);
    pw = apow(2, 10);
    if (!quiet)
        printf("GCD/PRIMES/POW");
    printf(" %d %d %d", g, pc, pw);
    puts("");
    pr("PRIMES", primes, pc);
    if (g != 21 || pc != 15 || pw != 1024)
        fails++;
    if (primes[0] != 2 || primes[14] != 47)
        fails++;

    /* RLE round trip: encode, decode, compare. */
    buf[0] = 'A'; buf[1] = 'A'; buf[2] = 'A';
    buf[3] = 'A'; buf[4] = 'B'; buf[5] = 'B';
    buf[6] = 'C'; buf[7] = 'C'; buf[8] = 'C';
    buf[9] = 'C'; buf[10] = 'C'; buf[11] = 'D';
    elen = arle_enc(buf, 12, enc);
    dlen = arle_dec(enc, elen, dec);
    if (!quiet)
        printf("RLE");
    printf(" %d %d", elen, dlen);
    puts("");
    if (elen != 8 || dlen != 12)
        fails++;
    for (i = 0; i < 12; i++) {
        if (dec[i] != buf[i])
            fails++;
    }

    /* XOR and Caesar round trips on a word.  The
       encoded form is shown, then decoded back and
       compared with the original. */
    buf[0] = 'H'; buf[1] = 'E'; buf[2] = 'L';
    buf[3] = 'L'; buf[4] = 'O'; buf[5] = 0;
    acaesar(buf, 5, 3);
    if (!quiet)
        printf("CAESAR %s", buf);
    else
        printf("%s", buf);
    puts("");
    if (buf[0] != 'K' || buf[4] != 'R')
        fails++;
    acaesar(buf, 5, -3);
    if (buf[0] != 'H' || buf[4] != 'O')
        fails++;
    axor(buf, 5, 0x5A);
    axor(buf, 5, 0x5A);
    if (buf[0] != 'H' || buf[4] != 'O')
        fails++;
    if (!quiet)
        printf("BACK %s", buf);
    else
        printf("%s", buf);
    puts("");

    if (!quiet)
        printf("FAIL");
    printf(" %d", fails);
    puts("");

    sig = (int *)0xE680;
    sig[0] = 0x4353;
    sig[1] = 0x5352;
    sig[2] = 1;
    sig[4] = fails;
    sig[5] = g;
    sig[6] = pc;
    sig[7] = pw;
    sig[8] = elen;
    sig[9] = dlen;
    return fails;
}
