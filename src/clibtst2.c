/* clibtst2.c - clib full-set self-test, file and
 * low-level I/O, first half (2026-12-18).
 * Descriptor/freopen/refusal checks are
 * CLIBTST4.C: one file program pulling every
 * member would cross the 0x9000 CFIO pool seat.  Link CCRT +
 * CLIBTST2 + CLIB4.A + CLIB3.A + CLIB2.A +
 * CLIB.A + MATHLIB.A.  The
 * live image must end below the 0x9000 CFIO pool
 * seat (ccbuild asserts it), so it uses puts, not
 * printf.  Prints "CLIBTST2 OK"
 * and leaves evidence at 0xE680. */
#include "stdio.h"
#include "unistd.h"
#include "fcntl.h"
#include "errno.h"

static int fails;

int main(int argc, char **argv)
{
    FILE *fp;
    int fd;
    char data[16];

    fails = 0;
    /* write via low-level open/write, read back via
       stdio: same slots, same CFIO stream */
    fd = open("CLIBT2.TXT", O_WRONLY | O_CREAT);
    if (fd < 3)
        fails++;
    else {
        if (write(fd, "0123456789", 10) != 10 ||
            lseek(fd, 0L, SEEK_CUR) != 10L)
            fails++;
        if (lseek(fd, 0L, SEEK_SET) != -1L ||
            close(fd) != 0)
            fails++;    /* write stream: ESPIPE */
    }
    fp = fopen("CLIBT2.TXT", "r");
    if (fp == NULL)
        fails++;
    else {
        if (fread(data, 1, 10, fp) != 10 ||
            data[0] != '0' || data[9] != '9')
            fails++;
        /* backward seek reopens by name */
        if (ftell(fp) != 10L ||
            fseek(fp, 3L, SEEK_SET) != 0)
            fails++;
        /* ungetc pushback */
        if (fgetc(fp) != '3' ||
            ungetc('3', fp) != '3' ||
            fgetc(fp) != '3')
            fails++;
        if (ungetc('x', fp) != 'x' ||
            ungetc('y', fp) != EOF ||
            fgetc(fp) != 'x')
            fails++;
        /* SEEK_END and forward skip */
        if (fseek(fp, -2L, SEEK_END) != 0 ||
            fgetc(fp) != '8' || fgetc(fp) != '9')
            fails++;
        if (fgetc(fp) != EOF || !feof(fp))
            fails++;
        clearerr(fp);
        rewind(fp);
        if (feof(fp) || fgetc(fp) != '0')
            fails++;
    }
    puts("\r\nCLIBTST2 fails=\r");
    putchar('0' + fails);
    puts("\r");
    if (fails == 0)
        puts("CLIBTST2 OK\r");
#ifdef __CC__
    {
        char *ev;
        ev = (char *)0xE680;
        ev[0] = 'C'; ev[1] = 'L'; ev[2] = '2';
        ev[3] = 'K'; ev[4] = fails;
    }
#endif
    return fails;
}
