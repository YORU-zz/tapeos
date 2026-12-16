/* cgrep.c - GREP written in C for CC (see
 * docs/programs/c-tools.md).  Literal substring
 * match like WICS WGREP; the Z80 GREP has regex,
 * this one does not.  No -o output, no keyboard
 * input (WICS scope).  Missing file is silent
 * (exit code 2; no stderr channel exists). */
#include "stdio.h"
#include "string.h"

static int opt_n, opt_v, opt_c, opt_i;
static char *pattern;
static int patlen;

static int fold(int c)
{
    if (opt_i && c >= 'A' && c <= 'Z')
        return c + 32;
    return c;
}

static int match(char *line, int len)
{
    int s, j;
    if (patlen == 0)
        return 1;
    if (patlen > len)
        return 0;
    for (s = 0; s + patlen <= len; s++) {
        for (j = 0; j < patlen; j++) {
            if (fold(line[s + j] & 255) !=
                fold(pattern[j] & 255))
                break;
        }
        if (j == patlen)
            return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    int i, j, err, any, nfiles;
    i = 0;
    while (i < argc && argv[i][0] == '-' &&
           argv[i][1] != 0) {
        if (strcmp(argv[i], "--") == 0) {
            i++;
            break;
        }
        if (strcmp(argv[i], "--version") == 0) {
            printf("CGREP (C VERSION)\r\n");
            return 0;
        }
        for (j = 1; argv[i][j]; j++) {
            char c;
            c = argv[i][j];
            if (c == 'V') {
                printf("CGREP (C VERSION)\r\n");
                return 0;
            } else if (c == 'n')
                opt_n = 1;
            else if (c == 'v')
                opt_v = 1;
            else if (c == 'c')
                opt_c = 1;
            else if (c == 'i')
                opt_i = 1;
            else {
                fprintf(stderr,
                    "USAGE: CGREP [-nvciV] PATTERN FILE...\r\n");
                return 2;
            }
        }
        i++;
    }
    if (argc - i < 2) {
        fprintf(stderr,
            "USAGE: CGREP [-nvciV] PATTERN FILE...\r\n");
        return 2;
    }
    pattern = argv[i++];
    patlen = strlen(pattern);
    nfiles = argc - i;
    err = 0;
    any = 0;
    for (; i < argc; i++) {
        FILE *f;
        char line[256];
        long no, cnt;
        f = fopen(argv[i], "r");
        if (f == NULL) {
            err = 1;    /* silent: exit code 2 */
            continue;
        }
        no = 0;
        cnt = 0;
        for (;;) {
            int len, c, eof;
            len = 0;
            eof = 0;
            while ((c = fgetc(f)) != EOF) {
                if (c == '\n')
                    break;
                if (len < 255)
                    line[len++] = c;
            }
            if (c == EOF) {
                eof = 1;
                if (len == 0)
                    break;
            }
            no++;
            if (len > 0 && line[len - 1] == '\r')
                len--;
            line[len] = 0;
            if (match(line, len) != opt_v) {
                any = 1;
                cnt++;
                if (!opt_c) {
                    if (nfiles >= 2)
                        printf("%s:", argv[i]);
                    if (opt_n)
                        printf("%ld:", no);
                    printf("%s\r\n", line);
                }
            }
            if (eof)
                break;
        }
        fclose(f);
        if (opt_c) {
            if (nfiles >= 2)
                printf("%s:", argv[i]);
            printf("%ld\r\n", cnt);
        }
    }
    if (err)
        return 2;
    return any ? 0 : 1;
}
