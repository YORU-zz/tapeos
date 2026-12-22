/* scat.c - CAT written in SmallC for SCC
   (on-machine self-build stage 1, 2026-12-22;
   see docs/programs/c-tools.md).  The CC version
   src/ccat.c stays beside it unchanged; this is
   the same filter in the SmallC subset so SCC on
   smallc.d88 can rebuild it with no host CC.
   Filter silence: file bytes only, no multi-file
   heading, no added trailing newline.  "-" reads
   stdin line-cooked through gets (GETLIN, so
   GTLEDIT line editing applies); an empty line
   ends it.  Lines are at most 80 characters
   (the gets buffer), unlike CCAT's 129.
   Build on the machine:
     r scc / g 4000   SRC: scat.c  OUT: SCAT
     r SCAT 4000 / g 4000 FILE...
   Arguments follow roadmap 82: at most 8, no
   interactive input in argument form. */

char buf[81];

int seq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return a[i] == b[i];
}

int cat_stdin()
{
    gets(buf);
    while (buf[0]) {
        puts(buf);
        gets(buf);
    }
    return 0;
}

int cat_file(char *name)
{
    int h;
    int c;
    h = fopen(name, "r");
    if (!h)
        return 1;       /* silent: exit code only.
                           No stderr channel exists;
                           a message would corrupt
                           redirected output. */
    c = fgetc(h);
    while (c >= 0) {
        putchar(c);
        c = fgetc(h);
    }
    fclose(h);
    return 0;
}

main(argc, argv)
int argc;
int *argv;
{
    int i;
    int err;
    int files;
    char *a;
    err = 0;
    files = 0;
    i = 0;
    while (i < argc) {
        a = argv[i];
        if (!files && seq(a, "--")) {
            files = 1;
            i++;
            continue;
        }
        if (!files &&
            (seq(a, "-V") || seq(a, "--version"))) {
            puts("SCAT (SMALLC VERSION)");
            return 0;
        }
        files = 1;
        if (seq(a, "-"))
            err = err | cat_stdin();
        else
            err = err | cat_file(a);
        i++;
    }
    if (!files) {
        puts("USAGE: SCAT [-V] FILE...");
        return 1;
    }
    return err;
}
