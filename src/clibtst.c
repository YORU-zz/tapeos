/* clibtst.c - clib full-set self-test, core
 * non-file half (2026-12-18), including time/
 * locale/perror.  scanf/float checks are
 * CLIBTST3.C, file checks CLIBTST2.C/CLIBTST4.C:
 * one program pulling every member would exceed
 * the program seat.  Link CCRT + CLIBTST +
 * CLIB4.A + CLIB3.A + CLIB2.A + CLIB.A +
 * MATHLIB.A.  Prints
 * "CLIBTST OK" and leaves evidence at 0xE680. */
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "ctype.h"
#include "setjmp.h"
#include "assert.h"
#include "limits.h"
#include "stdarg.h"
#include "time.h"
#include "locale.h"
#include "errno.h"
#include "unistd.h"

static int fails;
static jmp_buf jb;
static int atexit_ran;

static void on_exit(void)
{
    atexit_ran = 1;
}

static int cmp_int(void *a, void *b)
{
    return *(int *)a - *(int *)b;
}

static int vsum(int n, ...)
{
    va_list ap;
    int i;
    int sum;
    va_start(ap, n);
    sum = 0;
    for (i = 0; i < n; i++)
        sum += va_arg(ap, int);
    va_end(ap);
    return sum;
}

int main(int argc, char **argv)
{
    char buf[64];
    time_t t;
    struct tm *tm;
    char *end;
    int i;
    int arr[8];
    int key;
    int *found;
    div_t dv;
    ldiv_t ldv;
    int iv;
    long lv;
    char sv[16];

    fails = 0;
    /* ctype */
    if (!isalpha('a') || !isalpha('Z') || isalpha('0'))
        fails++;
    if (!isdigit('5') || !isalnum('x') ||
        !isspace('\t') || !islower('q') ||
        !isupper('Q') || !ispunct('!') ||
        !isprint(' ') || isgraph(' ') ||
        !iscntrl(1) || !isxdigit('f') ||
        isxdigit('g') || isspace('f') ||
        isspace('v') || !isspace(11))
        fails++;
    if (toupper('a') != 'A' || tolower('Z') != 'z' ||
        toupper('0') != '0' || tolower(-1) != -1)
        fails++;
    /* itoa family */
    if (strcmp(itoa(-12345, buf, 10), "-12345") != 0)
        fails++;
    if (strcmp(itoa(255, buf, 16), "ff") != 0)
        fails++;
    if (strcmp(utoa(65535U, buf, 10), "65535") != 0)
        fails++;
    if (strcmp(ltoa(-123456789L, buf, 10),
               "-123456789") != 0)
        fails++;
    if (strcmp(itoa(0, buf, 2), "0") != 0)
        fails++;
    /* strtol family */
    if (atol("  -123456") != -123456L)
        fails++;
    if (strtol("0x1f!", &end, 0) != 31L ||
        *end != '!')
        fails++;
    if (strtol("777", NULL, 8) != 511L)
        fails++;
    if (strtoul("4294967295", NULL, 10) !=
        4294967295UL)
        fails++;
    if (strtol("99999999999999999", NULL, 10) !=
        LONG_MAX)
        fails++;
    /* div */
    dv = div(-17, 5);
    if (dv.quot != -3 || dv.rem != -2)
        fails++;
    ldv = ldiv(100000L, 7L);
    if (ldv.quot != 14285L || ldv.rem != 5L)
        fails++;
    if (labs(-5L) != 5L)
        fails++;
    /* rand: deterministic after srand */
    srand(1);
    i = rand();
    srand(1);
    if (rand() != i || i < 0 || i > RAND_MAX)
        fails++;
    /* qsort/bsearch */
    arr[0] = 9; arr[1] = 3; arr[2] = 7; arr[3] = 1;
    arr[4] = 8; arr[5] = 2; arr[6] = 6; arr[7] = 4;
    qsort(arr, 8, sizeof(int), cmp_int);
    for (i = 1; i < 8; i++) {
        if (arr[i] <= arr[i - 1])
            fails++;
    }
    if (arr[0] != 1 || arr[7] != 9)
        fails++;
    key = 6;
    found = (int *)bsearch(&key, arr, 8,
                           sizeof(int), cmp_int);
    if (found == NULL || *found != 6)
        fails++;
    key = 5;
    if (bsearch(&key, arr, 8, sizeof(int),
                cmp_int) != NULL)
        fails++;
    /* string second half */
    strcpy(buf, "hello world hello");
    if (strchr(buf, 'w') != buf + 6)
        fails++;
    if (strrchr(buf, 'l') != buf + 15)
        fails++;
    if (strstr(buf, "world") != buf + 6)
        fails++;
    if (strstr(buf, "xyz") != NULL)
        fails++;
    if (strspn("aabc", "ab") != 3)
        fails++;
    if (strcspn("aabc", "c") != 3)
        fails++;
    if (strpbrk(buf, "w") != buf + 6)
        fails++;
    strcpy(buf, "one,two;three");
    if (strcmp(strtok(buf, ",;"), "one") != 0)
        fails++;
    if (strcmp(strtok(NULL, ",;"), "two") != 0)
        fails++;
    if (strcmp(strtok(NULL, ",;"), "three") != 0)
        fails++;
    if (strtok(NULL, ",;") != NULL)
        fails++;
    strcpy(buf, "abcdef");
    memmove(buf + 2, buf, 4);
    if (strcmp(buf, "ababcd") != 0)
        fails++;
    if (memchr(buf, 'c', 6) != buf + 4)
        fails++;
    if (strcasecmp("AbC", "aBc") != 0)
        fails++;
    if (strncasecmp("Abx", "aBy", 2) != 0)
        fails++;
    if (strerror(3) == NULL || strerror(99) == NULL)
        fails++;
    /* getenv/putenv/setenv */
    if (getenv("CLIBTST_NOPE") != NULL)
        fails++;
    if (putenv("CLIBTST_X=42") != 0 ||
        strcmp(getenv("CLIBTST_X"), "42") != 0)
        fails++;
    /* setenv/strdup need malloc: this image ends
       past the heap top, so they are checked in
       CLIBTST3.C instead */
    unsetenv("CLIBTST_X");
    if (getenv("CLIBTST_X") != NULL)
        fails++;
    /* setjmp/longjmp */
    i = setjmp(jb);
    if (i == 0)
        longjmp(jb, 7);
    else if (i != 7)
        fails++;
    /* stdarg */
    if (vsum(3, 10, 20, 12) != 42)
        fails++;
    /* assert (passing) */
    assert(1 + 1 == 2);
    /* time: round-trip a known date */
    t = 0;
    tm = gmtime(&t);
    if (tm->tm_year != 70 || tm->tm_mon != 0 ||
        tm->tm_mday != 1 || tm->tm_wday != 4)
        fails++;
    if (mktime(tm) != 0)
        fails++;
    t = 1767225600L;            /* 2026-01-01 UTC */
    tm = gmtime(&t);
    if (tm->tm_year != 126 || tm->tm_mon != 0 ||
        tm->tm_mday != 1)
        fails++;
    if (strftime(buf, 64, "%Y-%m-%d %a", tm) == 0 ||
        strcmp(buf, "2026-01-01 Thu") != 0)
        fails++;
    if (difftime(10L, 3L) != 7.0)
        fails++;
    if (asctime(tm) == NULL)
        fails++;
    /* locale: "C" only */
    if (strcmp(setlocale(LC_ALL, "C"), "C") != 0)
        fails++;
    if (setlocale(LC_ALL, "ja_JP") != NULL)
        fails++;
    if (strcmp(localeconv()->decimal_point, ".") != 0)
        fails++;
    /* ENOSYS family + tmpnam + perror smoke */
    if (remove("NOPE.TXT") != -1 || errno != ENOSYS)
        fails++;
    if (rename("A", "B") != -1 || errno != ENOSYS)
        fails++;
    if (tmpfile() != NULL)
        fails++;
    if (tmpnam(buf) == NULL || buf[0] != 'T')
        fails++;
    errno = ENOENT;
    perror("clibtst perror");
    if (isatty(0) != 1 || isatty(5) != 0)
        fails++;
    /* atexit runs at exit(); check registration */
    if (atexit(on_exit) != 0)
        fails++;
    printf("CLIBTST fails=%d\r\n", fails);
    if (fails == 0)
        printf("CLIBTST OK\r\n");
#ifdef __CC__
    {
        char *ev;
        ev = (char *)0xE680;
        ev[0] = 'C'; ev[1] = 'L'; ev[2] = '1';
        ev[3] = 'K'; ev[4] = fails;
    }
#endif
    exit(fails);
    return fails;
}
