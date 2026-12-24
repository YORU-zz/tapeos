/* sgrep.c - GREP written in SmallC for SCC
   (on-machine self-build stage 1, 2026-12-22;
   see docs/programs/c-tools.md).  The CC version
   src/cgrep.c stays beside it unchanged; this is
   the same literal-substring filter in the
   SmallC subset so SCC on smallc.d88 can rebuild
   it with no host CC.  No -o output, no keyboard
   input (WICS scope).  Missing file is silent
   (exit code 2; no stderr channel exists).
   Counter note: SmallC has no long, so the line
   number and match count are int, printed as
   unsigned by pnum below; they wrap to 0 past
   65535 (CGREP's long counters do not).
   Size note: with .CFIO loaded at 0x9000 the
   body plus heap must stay under 4096 bytes;
   this program measures about 4.8KB, so it does
   not use fopen/fgets at all.  Instead fload
   reads the whole file into buf (at most 8192
   bytes; a larger file is a silent error, exit
   code 2).  fload takes a 10-character TOSD
   name on the FD drive only, so FS2 paths and
   foreign disks are out of scope here (CGREP
   handles them through .CFIO), and SCI cannot
   run this source (fload is SCC-only).  In
   exchange a line may be as long as the file.
   printf is not used either.  Build on the
   machine:
     r scc / g 4000   SRC: sgrep.c  OUT: SGREP
     r SGREP 4000 / g 4000 [-nvciV] PATTERN FILE...
   Arguments follow roadmap 82: at most 8
   (options, pattern and files together), no
   interactive input in argument form. */

int opt[4];             /* n, v, c, i */
char *pattern;
int patlen;
char buf[8192];
int lineno, cnt;

void pstr(char *s)
{
    while (*s)
        putchar(*s++);
}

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

int match(int start, int len)
{
    int s, j, x;
    if (!patlen)
        return 1;
    s = 0;
    while (s + patlen <= len) {
        j = 0;
        while (j < patlen) {
            x = buf[start + s + j];
            if (opt[3] && x >= 'A' && x <= 'Z')
                x = x + 32;
            if (x != pattern[j])
                break;
            j++;
        }
        if (j == patlen)
            return 1;
        s++;
    }
    return 0;
}

int usage()
{
    puts("USAGE: SGREP [-nvciV] PATTERN FILE...");
    return 2;
}

int version()
{
    puts("SGREP (SMALLC VERSION)");
    return 0;
}

void prefix(char *name, int nfiles)
{
    if (nfiles >= 2) {
        pstr(name);
        putchar(':');
    }
}

/* Returns 1 if any line matched, 0 if none,
   -1 if the file could not be read whole. */
int grep_file(char *name, int nfiles)
{
    int n, i, start, len, any;
    n = fload(name, buf, 8192);
    if (n < 0)
        return -1;      /* silent: exit code 2 */
    lineno = cnt = any = 0;
    i = 0;
    while (i < n) {
        start = i;
        while (i < n && buf[i] != '\n')
            i++;
        len = i - start;
        if (len > 0 && buf[start + len - 1] == '\r')
            len--;
        lineno++;
        if (match(start, len) != opt[1]) {
            any = 1;
            cnt++;
            if (!opt[2]) {
                prefix(name, nfiles);
                if (opt[0]) {
                    pnum(lineno);
                    putchar(':');
                }
                buf[start + len] = 0;
                puts(buf + start);
            }
        }
        i++;
    }
    if (opt[2]) {
        prefix(name, nfiles);
        pnum(cnt);
        puts("");
    }
    return any;
}

main(argc, argv)
int argc;
int *argv;
{
    int i, j, k, err, any, nfiles, r;
    char *a;
    char *letters;
    letters = "nvci";
    opt[0] = opt[1] = opt[2] = opt[3] = 0;
    i = 0;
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
            while (letters[k] && letters[k] != a[j])
                k++;
            if (k >= 4)
                return usage();
            opt[k] = 1;
            j++;
        }
        i++;
    }
    if (argc - i < 2)
        return usage();
    pattern = argv[i];
    i++;
    patlen = 0;
    while (pattern[patlen]) {
        if (opt[3] && pattern[patlen] >= 'A' &&
            pattern[patlen] <= 'Z')
            pattern[patlen] = pattern[patlen] + 32;
        patlen++;
    }
    nfiles = argc - i;
    err = any = 0;
    while (i < argc) {
        a = argv[i];
        r = grep_file(a, nfiles);
        if (r < 0)
            err = 1;
        else if (r)
            any = 1;
        i++;
    }
    if (err)
        return 2;
    return any ? 0 : 1;
}
