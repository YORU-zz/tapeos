/* sample.c - CC generated-program sample */
#include "stdio.h"
#include "string.h"
#include "stdlib.h"

struct point { int x; int y; };
struct flags {
    unsigned int a : 3;
    unsigned int b : 5;
    unsigned int c : 8;
};
union u { int i; char c[2]; };
enum color { RED, GREEN = 5, BLUE };

static int fib(int n)
{
    if (n < 2) return n;
    return fib(n - 1) + fib(n - 2);
}

int main(int argc, char **argv)
{
    struct point p;
    struct flags f;
    union u un;
    FILE *fp;
    FILE *fa;
    FILE *fb;
    char buf[64];
    int i, sum, fails;
    long big;
    char *ev;
    fails = 0;
    p.x = 17; p.y = 25;
    f.a = 5; f.b = 17; f.c = 200;
    un.i = 0x1234;
    sum = 0;
    for (i = 1; i <= 100; i++) sum += i;
    big = 123456L * 100L + 78L;
    /* Keep this sample compact: the live modules
       (ccrt+sample+stdio+printf+string, including
       the 8 KB CFIO context workspace in stdio)
       must end below the 0x9000 pool seat, or
       loading .CFIO at the first fopen overwrites
       the tail (the pool-seat limitation).  The
       malloc/float modules linked after them may
       cross the seat: they run before fopen. */
    printf("CC SAMPLE argc=%d fib=%d sum=%d\r\n",
           argc, fib(15), sum);
    if (fib(15) != 610) fails++;
    if (sum != 5050) fails++;
    if (p.x * p.y != 425) fails++;
    if (f.a != 5 || f.b != 17 || f.c != 200) fails++;
    if (BLUE != 6 || un.i != 0x1234) fails++;
    if (big != 12345678L || strlen("hello") != 5)
        fails++;
    /* malloc/calloc/realloc/free (CLIB2.A): heap is
       the memory after the image (__end..0x9000 or
       ..0xC600).  Allocate, write, free, reuse,
       coalesce back to one big block, and check
       the over-limit failure.  This runs before the
       file tests: this sample image extends into
       the 0x9000 pool seat, so loading CFIO for
       fopen would overwrite the malloc code (the
       documented pool-seat limitation). */
    {
        char *ma;
        char *mb;
        int *mz;
        ma = (char *)malloc(100);
        mb = (char *)malloc(200);
        if (ma == NULL || mb == NULL)
            fails++;
        else {
            memset(ma, 'A', 100);
            memset(mb, 'B', 200);
            free(mb);
            mb = (char *)malloc(50);
            if (mb == NULL || ma[99] != 'A')
                fails++;
            mz = (int *)calloc(10, sizeof(int));
            if (mz == NULL || mz[9] != 0)
                fails++;
            else {
                mz[0] = 12345;
                mz = (int *)realloc(mz, 400);
                if (mz == NULL || mz[0] != 12345)
                    fails++;
                free(mz);
            }
            free(ma);
            free(mb);
            free(NULL);
            ma = (char *)malloc(3000);
            if (ma == NULL) fails++;
            free(ma);
            if (malloc(30000) != NULL) fails++;
        }
        printf("malloc %s\r\n",
               ma != NULL ? "ok" : "FAIL");
    }
    fp = fopen("OUT.TXT", "w");
    if (fp == NULL) { printf("FW FAIL\r\n"); fails++; }
    else {
        fprintf(fp, "file %d %s\r\n", 42, "data");
        /* fflush (CFIO version 5): commit a snapshot
           and keep the stream open; a parallel reader
           must already see the flushed bytes, and
           later writes append to the staged file. */
        if (fflush(fp) != 0) { printf("FFLUSH FAIL\r\n"); fails++; }
        if (fflush(stdout) != 0) fails++;
        fa = fopen("OUT.TXT", "r");
        if (fa == NULL) { printf("FFR FAIL\r\n"); fails++; }
        else {
            if (fflush(fa) != 0) fails++;   /* read: no-op */
            if (fgets(buf, 64, fa) == NULL) fails++;
            else if (strcmp(buf, "file 42 data\r\n") != 0)
                fails++;
            fclose(fa);
        }
        fprintf(fp, "more\r\n");
        if (fflush(NULL) != 0) fails++;     /* all streams */
        if (fclose(fp) != 0) { printf("FC FAIL\r\n"); fails++; }
    }
    fp = fopen("OUT.TXT", "r");
    if (fp == NULL) { printf("FR FAIL\r\n"); fails++; }
    else {
        if (fgets(buf, 64, fp) == NULL) fails++;
        if (strcmp(buf, "file 42 data\r\n") != 0) fails++;
        if (fgets(buf, 64, fp) == NULL) fails++;
        else if (strcmp(buf, "more\r\n") != 0) fails++;
        fclose(fp);
    }
    /* parallel open (CFIO version 3): two writes and
       the readback file open at once, interleaved */
    fa = fopen("OUTA.TXT", "w");
    fb = fopen("OUTB.TXT", "w");
    fp = fopen("OUT.TXT", "r");
    if (fa == NULL || fb == NULL || fp == NULL) {
        printf("PAR FAIL\r\n");
        fails++;
    } else {
        for (i = 0; i < 100; i++) {
            fputc('A' + (i % 26), fa);
            fputc('a' + (i % 26), fb);
        }
        if (fgets(buf, 64, fp) == NULL) fails++;
        else if (strcmp(buf, "file 42 data\r\n") != 0)
            fails++;
        if (fclose(fa) != 0) fails++;
        if (fclose(fb) != 0) fails++;
        fclose(fp);
        fa = fopen("OUTA.TXT", "r");
        fb = fopen("OUTB.TXT", "r");
        if (fa == NULL || fb == NULL) fails++;
        else {
            for (i = 0; i < 100; i++) {
                if (fgetc(fa) != 'A' + (i % 26)) fails++;
                if (fgetc(fb) != 'a' + (i % 26)) fails++;
            }
            fclose(fa);
            fclose(fb);
        }
    }
    printf("fails=%d\r\n", fails);
    if (fails == 0) printf("CC SAMPLE OK\r\n");
#ifdef __CC__
    {
        ev = (char *)0xE680;
        ev[0] = 'C'; ev[1] = 'C'; ev[2] = 'O'; ev[3] = 'K';
        ev[4] = fails;
        ev[5] = fib(15) & 255;
        ev[6] = (fib(15) >> 8) & 255;
    }
#endif
    return fails;
}
