/* args.c -- Small-C sample: command-line arguments
   (roadmap 123). Prints argc and each argv, and writes
   a signature at 0xE680. Words under "SCRS" (tag 1):
   [argc, len(argv[0]), len(argv[1]), ...].
   Run: r ARGS / g 8000 hello world   (SCC, argc=2)
        r ARGS / g 8000               (SCC, argc=0)
        sci ARGS.C                    (SCI, argc=0)
   With no arguments argc is 0 and the program still
   runs to completion with no input. main takes its
   arguments positionally: argc is an int, argv is an
   int * to the pointer table, so argv[i] is the i-th
   argument's address (pass it straight to puts or
   printf %s).

   Newline note: on this console a bare LF -- what
   printf's \n produces -- moves down without homing
   the cursor, so this sample prints ARGC with printf
   (no \n) and takes its newline from puts (which
   ends with CR+LF). printf's \n is a known quirk,
   recorded in lang-smallc-spec.md. */

int mylen(s)
char *s;
{
    int n;
    n = 0;
    while (*s) {
        n++;
        s++;
    }
    return n;
}

main(argc, argv)
int argc;
int *argv;
{
    int *sig;
    int i;

    sig = (int *)0xE680;
    sig[0] = 0x4353;
    sig[1] = 0x5352;
    sig[2] = 1;
    sig[4] = argc;
    printf("ARGC=%d", argc);
    puts("");
    i = 0;
    while (i < argc) {
        puts(argv[i]);
        sig[5 + i] = mylen(argv[i]);
        i = i + 1;
    }
    return 0;
}
