/* string.c - CC library string/memory functions. */
#include "string.h"

size_t strlen(char *s)
{
    size_t n;
    n = 0;
    while (s[n])
        n++;
    return n;
}

char *strcpy(char *dst, char *src)
{
    size_t i;
    i = 0;
    while (src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
    return dst;
}

char *strncpy(char *dst, char *src, size_t n)
{
    size_t i;
    i = 0;
    while (i < n && src[i]) {
        dst[i] = src[i];
        i++;
    }
    while (i < n)
        dst[i++] = 0;
    return dst;
}

char *strcat(char *dst, char *src)
{
    size_t i;
    size_t j;
    i = strlen(dst);
    j = 0;
    while (src[j])
        dst[i++] = src[j++];
    dst[i] = 0;
    return dst;
}

int strcmp(char *a, char *b)
{
    size_t i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return (a[i] & 255) - (b[i] & 255);
}

int strncmp(char *a, char *b, size_t n)
{
    size_t i;
    i = 0;
    while (i < n && a[i] && a[i] == b[i])
        i++;
    if (i >= n)
        return 0;
    return (a[i] & 255) - (b[i] & 255);
}

void *memcpy(void *dst, void *src, size_t n)
{
    char *d;
    char *s;
    size_t i;
    d = dst;
    s = src;
    for (i = 0; i < n; i++)
        d[i] = s[i];
    return dst;
}

void *memset(void *dst, int c, size_t n)
{
    char *d;
    size_t i;
    d = dst;
    for (i = 0; i < n; i++)
        d[i] = c & 255;
    return dst;
}

int memcmp(void *a, void *b, size_t n)
{
    char *x;
    char *y;
    size_t i;
    x = a;
    y = b;
    for (i = 0; i < n; i++) {
        if (x[i] != y[i])
            return (x[i] & 255) - (y[i] & 255);
    }
    return 0;
}
