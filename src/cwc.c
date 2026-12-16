/* cwc.c - WC written in C for CC (see
 * docs/programs/c-tools.md).  Same counts as Z80 WC
 * / WICS WWC: lines, words, characters (Shift_JIS
 * double-byte = 1), bytes.  No -o output, no
 * keyboard input (WICS scope).  Missing file is
 * silent (exit code 1; no stderr channel). */
#include "stdio.h"
#include "string.h"

static int show_l, show_w, show_m, show_c;

static void print_counts(long l, long w, long m,
                         long b, char *name)
{
    int first;
    first = 1;
    if (show_l) {
        printf("%ld", l);
        first = 0;
    }
    if (show_w) {
        printf(first ? "%ld" : " %ld", w);
        first = 0;
    }
    if (show_m) {
        printf(first ? "%ld" : " %ld", m);
        first = 0;
    }
    if (show_c)
        printf(first ? "%ld" : " %ld", b);
    printf(" %s\r\n", name);
}

int main(int argc, char **argv)
{
    int i, j, files, err, n;
    long tl, tw, tm, tb;
    tl = tw = tm = tb = 0;
    err = 0;
    n = 0;
    i = 0;
    while (i < argc && argv[i][0] == '-' &&
           argv[i][1] != 0) {
        if (strcmp(argv[i], "--") == 0) {
            i++;
            break;
        }
        if (strcmp(argv[i], "--version") == 0) {
            printf("CWC (C VERSION)\r\n");
            return 0;
        }
        for (j = 1; argv[i][j]; j++) {
            char c;
            c = argv[i][j];
            if (c == 'V') {
                printf("CWC (C VERSION)\r\n");
                return 0;
            } else if (c == 'l' || c == 'L')
                show_l = 1;
            else if (c == 'w' || c == 'W')
                show_w = 1;
            else if (c == 'm' || c == 'M')
                show_m = 1;
            else if (c == 'c' || c == 'C')
                show_c = 1;
            else {
                fprintf(stderr,
                        "USAGE: CWC [-lwmcV] FILE...\r\n");
                return 1;
            }
        }
        i++;
    }
    if (!show_l && !show_w && !show_m && !show_c) {
        show_l = 1;
        show_m = 1;
        show_c = 1;
    }
    files = argc - i;
    if (files <= 0) {
        fprintf(stderr, "USAGE: CWC [-lwmcV] FILE...\r\n");
        return 1;
    }
    for (; i < argc; i++) {
        FILE *f;
        long l, w, m, b;
        int c, inw, skip, last;
        f = fopen(argv[i], "r");
        if (f == NULL) {
            err = 1;    /* silent: exit code only */
            continue;
        }
        l = w = m = b = 0;
        inw = 0;
        skip = 0;
        last = '\n';
        while ((c = fgetc(f)) != EOF) {
            b++;
            if (skip)
                skip = 0;
            else {
                m++;
                if ((c >= 0x81 && c <= 0x9f) ||
                    (c >= 0xe0 && c <= 0xfc))
                    skip = 1;
            }
            if (c == '\n')
                l++;
            if (c == ' ' || c == '\t' ||
                c == '\r' || c == '\n')
                inw = 0;
            else if (!inw) {
                w++;
                inw = 1;
            }
            last = c;
        }
        fclose(f);
        if (b > 0 && last != '\n')
            l++;
        tl += l; tw += w; tm += m; tb += b;
        n++;
        print_counts(l, w, m, b, argv[i]);
    }
    if (files >= 2)
        print_counts(tl, tw, tm, tb, "total");
    return err;
}
