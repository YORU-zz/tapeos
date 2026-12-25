/* cchello.c - CC-generated TOSR image for the
   DDMAP exec proof (shelf B9, 2026-12-25).

   Linked with TLINK -r (host tools/tlink.py
   --reloc for the shipped image; the same inputs
   link on-machine, see docs/programs/ddmap.md).
   printf is avoided on purpose: printf + the
   %f formatter pull the image past the 64-block
   (16 KB) SYS: run DDMAP can allocate from the
   released pool seat, while a puts-only image
   fits it.  The sample-grade CC image (SAMPLE,
   ~27 KB span) does not fit any contiguous MM0:
   run and stays a PATHRUN program; that empty
   cell is recorded in ddmap.md. */
#include "stdio.h"
#include "string.h"

static int fib(int n)
{
    if (n < 2) return n;
    return fib(n - 1) + fib(n - 2);
}

int main(int argc, char **argv)
{
    int i, sum, fails;
    fails = 0;
    sum = 0;
    for (i = 1; i <= 100; i++) sum += i;
    /* argc is 0 with no arguments (shell g form
       and DDMAP exec alike); an argument raises
       it, which the proof run exercises. */
    if (argc < 0) fails++;
    if (argc > 0 && argv[0] == 0) fails++;
    if (fib(15) != 610) fails++;
    if (sum != 5050) fails++;
    if (strlen("cchello") != 7) fails++;
    if (fails) {
        puts("CCHELLO FAIL");
        return 1;
    }
    puts("CCHELLO OK");
    return 0;
}
