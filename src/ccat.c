/* ccat.c - CAT written in C for CC (see
 * docs/programs/c-tools.md).  Z80 CAT and WICS WCAT
 * stay beside it; no byte identity is required.
 * Filter silence: file bytes only, no multi-file
 * heading, no added trailing newline.  "-" reads
 * stdin line-cooked through GETLIN (GTLEDIT line
 * editing applies); an empty line ends it. */
#include "stdio.h"
#include "string.h"

static int cat_stdin(void)
{
    char buf[130];
    while (fgets(buf, 130, stdin) != NULL) {
        if (buf[0] == '\n' && buf[1] == 0)
            break;
        fputs(buf, stdout);
    }
    return 0;
}

static int cat_file(char *name)
{
    FILE *f;
    int c;
    f = fopen(name, "r");
    if (f == NULL)
        return 1;       /* silent: exit code only.
                         * No stderr channel exists;
                         * a message would corrupt
                         * redirected output. */
    while ((c = fgetc(f)) != EOF)
        putchar(c);
    fclose(f);
    return 0;
}

int main(int argc, char **argv)
{
    int i;
    int err;
    int files;
    err = 0;
    files = 0;
    for (i = 0; i < argc; i++) {
        if (files == 0 && strcmp(argv[i], "--") == 0) {
            files = 1;
            continue;
        }
        if (files == 0 &&
            (strcmp(argv[i], "-V") == 0 ||
             strcmp(argv[i], "--version") == 0)) {
            printf("CCAT (C VERSION)\r\n");
            return 0;
        }
        files = 1;
        if (strcmp(argv[i], "-") == 0)
            err |= cat_stdin();
        else
            err |= cat_file(argv[i]);
    }
    if (files == 0) {
        fprintf(stderr, "USAGE: CCAT [-V] FILE...\r\n");
        return 1;
    }
    return err;
}
