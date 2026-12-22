/* swc.c - WC written in SmallC for SCC
   (on-machine self-build stage 1, 2026-12-22;
   see docs/programs/c-tools.md).  The CC version
   src/cwc.c stays beside it unchanged; this is
   the same counter in the SmallC subset so SCC
   on smallc.d88 can rebuild it with no host CC.
   Counts lines, words, characters (Shift_JIS
   double-byte = 1) and bytes, in that order in
   the cc/tc arrays below.  No -o output, no
   keyboard input (WICS scope).  Missing file is
   silent (exit code 1; no stderr channel).
   Counter note: SmallC has no long, so every
   counter is int, printed as unsigned by pnum
   below; counts wrap to 0 past 65535 (CWC's
   long counters do not).  Totals wrap the same
   way.  Size note: with .CFIO loaded at 0x9000
   the body plus heap must stay under 4096
   bytes; this program measures about 4.5KB, so
   it does not use fopen/fgetc at all.  Instead
   fread reads the whole file into buf (at most
   8192 bytes; a larger file is a silent error,
   exit code 1).  fread takes a 10-character
   TOSD name on the FD drive only, so FS2 paths
   and foreign disks are out of scope here (CWC
   handles them through .CFIO), and SCI cannot
   run this source (fread is SCC-only).  printf
   is not used either.  Build on the machine:
     r scc / g 4000   SRC: swc.c  OUT: SWC
     r SWC 4000 / g 4000 [-lwmcV] FILE...
   Arguments follow roadmap 82: at most 8, no
   interactive input in argument form. */

int sh[4];              /* show l/w/m/c */
int tc[4];              /* totals */
int cc[4];              /* per-file counts */
char buf[8192];

/* Print n as unsigned decimal (the int bit
   pattern read as 0..65535). */
void pnum(int n)
{
    int h;
    if (n >= 0 && n < 10) {
        putchar('0' + n);
        return;
    }
    h = (n >> 1) & 0x7fff;
    pnum(h / 5);
    putchar('0' + 2 * (h % 5) + (n & 1));
}

void print_counts(int *v, char *name)
{
    int i, first;
    first = 1;
    i = 0;
    while (i < 4) {
        if (sh[i]) {
            if (!first)
                putchar(' ');
            pnum(v[i]);
            first = 0;
        }
        i++;
    }
    putchar(' ');
    puts(name);
}

int usage()
{
    puts("USAGE: SWC [-lwmcV] FILE...");
    return 1;
}

int version()
{
    puts("SWC (SMALLC VERSION)");
    return 0;
}

/* Returns 0 on success, 1 if the file could not
   be read whole.  Per-file counts land in cc
   and are added into the totals tc. */
int count_file(char *name)
{
    int n, i, c, inw, skip, last;
    n = fread(name, buf, 8192);
    if (n < 0)
        return 1;       /* silent: exit code only */
    cc[0] = cc[1] = cc[2] = 0;
    cc[3] = n;
    inw = skip = 0;
    last = '\n';
    i = 0;
    while (i < n) {
        c = buf[i];
        if (skip)
            skip = 0;
        else {
            cc[2]++;
            if ((c >= 0x81 && c <= 0x9f) ||
                (c >= 0xe0 && c <= 0xfc))
                skip = 1;
        }
        if (c == '\n')
            cc[0]++;
        if (c == ' ' || c == '\t' ||
            c == '\r' || c == '\n')
            inw = 0;
        else if (!inw) {
            cc[1]++;
            inw = 1;
        }
        last = c;
        i++;
    }
    if (n > 0 && last != '\n')
        cc[0]++;
    i = 0;
    while (i < 4) {
        tc[i] = tc[i] + cc[i];
        i++;
    }
    return 0;
}

main(argc, argv)
int argc;
int *argv;
{
    int i, j, k, files, err;
    char *a;
    char *letters;
    letters = "lwmc";
    sh[0] = sh[1] = sh[2] = sh[3] = 0;
    tc[0] = tc[1] = tc[2] = tc[3] = 0;
    err = i = 0;
    while (i < argc) {
        a = argv[i];
        if (a[0] != '-' || !a[1])
            break;
        if (a[1] == '-') {
            if (!a[2]) {        /* "--" */
                i++;
                break;
            }
            if (a[2] == 'v')    /* "--version" */
                return version();
            return usage();
        }
        j = 1;
        while (a[j]) {
            if (a[j] == 'V')
                return version();
            k = 0;
            while (letters[k] &&
                   letters[k] != (a[j] | 32))
                k++;
            if (k >= 4)
                return usage();
            sh[k] = 1;
            j++;
        }
        i++;
    }
    if (!sh[0] && !sh[1] && !sh[2] && !sh[3])
        sh[0] = sh[2] = sh[3] = 1;
    files = argc - i;
    if (files <= 0)
        return usage();
    while (i < argc) {
        a = argv[i];
        if (count_file(a))
            err = 1;
        else
            print_counts(cc, a);
        i++;
    }
    if (files >= 2)
        print_counts(tc, "total");
    return err;
}
