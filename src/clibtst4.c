/* clibtst4.c - clib full-set self-test, file and
 * low-level I/O, second half (2026-12-18).
 * Link CCRT + CLIBTST4 + CLIB4.A + CLIB3.A +
 * CLIB2.A + CLIB.A + MATHLIB.A; live image must
 * end below the 0x9000 CFIO pool seat (ccbuild
 * asserts it).  Prints "CLIBTST4 OK" and leaves
 * evidence at 0xE680. */
#include "stdio.h"
#include "unistd.h"
#include "fcntl.h"
#include "errno.h"

static int fails;

int main(int argc, char **argv)
{
    FILE *fp;
    int fd;
    int i;
    char *nm;
    char data[16];

    fails = 0;
    nm = "CLIBT4.TXT";
    fp = fopen(nm, "w");
    if (fp == NULL ||
        fwrite("0123456789", 1, 10, fp) != 10 ||
        fclose(fp) != 0)
        fails++;
    fp = fopen(nm, "r");
    if (fp == NULL)
        fails++;
    else {
        /* descriptor view of the same stream */
        fd = fileno(fp);
        if (fgetc(fp) != '0' || fd < 3)
            fails++;
        if (read(fd, data, 3) != 3 ||
            data[0] != '1' || data[2] != '3')
            fails++;
        if (lseek(fd, 0L, SEEK_SET) != 0L ||
            fdopen(fd, "r") != fp ||
            close(fd) != 0)
            fails++;
    }
    /* fwrite/fread round trip + freopen */
    fp = fopen(nm, "w");
    if (fp == NULL)
        fails++;
    else {
        if (fwrite("abcdef", 1, 6, fp) != 6 ||
            fflush(fp) != 0)
            fails++;
        fp = freopen(nm, "r", fp);
        if (fp == NULL)
            fails++;
        else {
            if (fgetc(fp) != 'a' ||
                fseek(fp, 5L, SEEK_SET) != 0 ||
                fgetc(fp) != 'f' ||
                fgetc(fp) != EOF)
                fails++;
            fclose(fp);
        }
    }
    /* O_RDWR and O_APPEND are refused honestly */
    if (open(nm, O_RDWR) != -1 ||
        access(nm, F_OK) != 0)
        fails++;
    puts("\r\nCLIBTST4 fails=\r");
    putchar('0' + fails);
    puts("\r");
    if (fails == 0)
        puts("CLIBTST4 OK\r");
#ifdef __CC__
    {
        char *ev;
        ev = (char *)0xE680;
        ev[0] = 'C'; ev[1] = 'L'; ev[2] = '4';
        ev[3] = 'K'; ev[4] = fails;
    }
#endif
    return fails;
}
