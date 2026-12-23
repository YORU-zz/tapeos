/* util2.c - CC library stdlib, third part
 * (see stdlib.h).  CLIB3.A member UTIL2.OBJ,
 * split from util.c so a program that only needs
 * itoa/strtol/rand does not pull qsort, the
 * environment table, strtod and the rest. */
#include "stdlib.h"
#include "string.h"
#include "ctype.h"
#include "stdio.h"
#include "errno.h"

extern int errno;

/* ---- qsort / bsearch ---- */
static void swap_bytes(char *a, char *b, size_t size)
{
    size_t i;
    char t;
    for (i = 0; i < size; i++) {
        t = a[i];
        a[i] = b[i];
        b[i] = t;
    }
}

/* K&R definition: an ANSI definition with a
 * function-pointer parameter makes CC reject the
 * subscripts below (measured 2026-12-18). */
static void qs(base, lo, hi, size, cmp)
char *base;
int lo;
int hi;
size_t size;
int (*cmp)(void *a, void *b);
{
    int i;
    int j;
    char pivot_buf[64];
    char *pivot;
    int k;
    while (lo < hi) {
        pivot = pivot_buf;
        for (k = 0; k < (int)size; k++)
            pivot[k] = base[((lo + hi) / 2) * size + k];
        i = lo;
        j = hi;
        for (;;) {
            while (cmp(base + (size_t)i * size,
                       pivot) < 0)
                i++;
            while (cmp(base + (size_t)j * size,
                       pivot) > 0)
                j--;
            if (i > j)
                break;
            if (i < j)
                swap_bytes(base + (size_t)i * size,
                           base + (size_t)j * size,
                           size);
            i++;
            j--;
        }
        /* recurse on the smaller side */
        if (j - lo < hi - i) {
            qs(base, lo, j, size, cmp);
            lo = i;
        } else {
            qs(base, i, hi, size, cmp);
            hi = j;
        }
    }
}

/* ANSI definition; CC corrupted the earlier parameters
   of a definition with a function-pointer parameter
   until the 2026-12-23 declarator fix (B40), when this
   was written in K&R form. */
void qsort(void *base, size_t n, size_t size,
           int (*cmp)(void *a, void *b))
{
    size_t i;
    size_t j;
    if (n <= 1)
        return;
    if (size > 64) {
        /* insertion sort: no pivot copy needed */
        for (i = 1; i < n; i++) {
            j = i;
            while (j > 0 &&
                   cmp((char *)base + (j - 1) * size,
                       (char *)base + j * size) > 0) {
                swap_bytes((char *)base +
                           (j - 1) * size,
                           (char *)base + j * size,
                           size);
                j--;
            }
        }
        return;
    }
    qs((char *)base, 0, (int)n - 1, size, cmp);
}

void *bsearch(void *key, void *base, size_t n,
              size_t size, int (*cmp)(void *a, void *b))
{
    int lo;
    int hi;
    int mid;
    int c;
    lo = 0;
    hi = (int)n - 1;
    while (lo <= hi) {
        mid = (lo + hi) / 2;
        c = cmp(key, (char *)base +
                (size_t)mid * size);
        if (c == 0)
            return (char *)base + (size_t)mid * size;
        if (c < 0)
            hi = mid - 1;
        else
            lo = mid + 1;
    }
    return NULL;
}

/* ---- environment ---- */
static char *env_table[8];

static int env_match(char *entry, char *name,
                     int nlen)
{
    int i;
    for (i = 0; i < nlen; i++) {
        if (entry[i] != name[i])
            return 0;
    }
    return entry[nlen] == '=';
}

char *getenv(char *name)
{
    int i;
    int nlen;
    nlen = strlen(name);
    for (i = 0; i < 8; i++) {
        if (env_table[i] &&
            env_match(env_table[i], name, nlen))
            return env_table[i] + nlen + 1;
    }
    return NULL;
}

int putenv(char *string)
{
    int i;
    int nlen;
    char *eq;
    eq = strchr(string, '=');
    if (eq == NULL)
        return -1;
    nlen = eq - string;
    for (i = 0; i < 8; i++) {
        if (env_table[i] &&
            env_match(env_table[i], string, nlen)) {
            env_table[i] = string;
            return 0;
        }
    }
    for (i = 0; i < 8; i++) {
        if (env_table[i] == NULL) {
            env_table[i] = string;
            return 0;
        }
    }
    errno = 5;                  /* ENOMEM */
    return -1;
}

int setenv(char *name, char *value, int overwrite)
{
    char *buf;
    if (!overwrite && getenv(name) != NULL)
        return 0;
    buf = (char *)malloc(strlen(name) +
                         strlen(value) + 2);
    if (buf == NULL)
        return -1;
    strcpy(buf, name);
    strcat(buf, "=");
    strcat(buf, value);
    if (putenv(buf) != 0) {
        free(buf);
        return -1;
    }
    /* the copy stays allocated: putenv keeps the
       pointer (a replaced entry leaks, by design) */
    return 0;
}

int unsetenv(char *name)
{
    int i;
    int nlen;
    nlen = strlen(name);
    for (i = 0; i < 8; i++) {
        if (env_table[i] &&
            env_match(env_table[i], name, nlen))
            env_table[i] = NULL;
    }
    return 0;
}

/* ---- assert / locale ---- */
void __assert_fail(char *expr)
{
    /* putchar, not fputs: an assert-only program
       should not pull the stdio file half */
    char *p;
    p = "assert failed: ";
    while (*p)
        putchar(*p++);
    while (*expr)
        putchar(*expr++);
    putchar('\r');
    putchar('\n');
    abort();
}

#include "locale.h"

static struct lconv c_lconv = {
    ".", "", "", "", "", ".", "", "", "", "",
    127, 127, 127, 127, 127, 127, 127, 127
};

char *setlocale(int category, char *locale)
{
    if (locale == NULL)
        return "C";
    if (locale[0] == 0 ||
        (locale[0] == 'C' && locale[1] == 0))
        return "C";
    return NULL;
}

struct lconv *localeconv(void)
{
    return &c_lconv;
}

void perror(char *msg)
{
    /* fputc loop, not fputs: perror should not
       pull STDIOX.OBJ (scanf) */
    char *p;
    if (msg && msg[0]) {
        for (p = msg; *p; p++)
            fputc(*p & 255, stderr);
        fputc(':', stderr);
        fputc(' ', stderr);
    }
    for (p = strerror(errno); *p; p++)
        fputc(*p & 255, stderr);
    fputc(13, stderr);
    fputc(10, stderr);
}

