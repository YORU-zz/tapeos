/* string2.c - CC library string, second half
 * (see string.h).  CLIB2.A member STR2.OBJ. */
#include "string.h"
#include "stdlib.h"

char *strchr(char *s, int c)
{
    while (*s) {
        if ((*s & 255) == (c & 255))
            return s;
        s++;
    }
    return c == 0 ? s : NULL;
}

char *strrchr(char *s, int c)
{
    char *last;
    last = NULL;
    while (*s) {
        if ((*s & 255) == (c & 255))
            last = s;
        s++;
    }
    if (c == 0)
        return s;
    return last;
}

char *index(char *s, int c) { return strchr(s, c); }
char *rindex(char *s, int c) { return strrchr(s, c); }

char *strstr(char *hay, char *needle)
{
    size_t n;
    size_t i;
    n = strlen(needle);
    if (n == 0)
        return hay;
    for (; *hay; hay++) {
        for (i = 0; i < n; i++) {
            if (hay[i] != needle[i])
                break;
        }
        if (i == n)
            return hay;
    }
    return NULL;
}

char *strncat(char *dst, char *src, size_t n)
{
    size_t i;
    size_t j;
    i = strlen(dst);
    j = 0;
    while (j < n && src[j])
        dst[i++] = src[j++];
    dst[i] = 0;
    return dst;
}

size_t strspn(char *s, char *accept)
{
    size_t n;
    n = 0;
    while (s[n] && strchr(accept, s[n] & 255))
        n++;
    return n;
}

size_t strcspn(char *s, char *reject)
{
    size_t n;
    n = 0;
    while (s[n] && !strchr(reject, s[n] & 255))
        n++;
    return n;
}

char *strpbrk(char *s, char *accept)
{
    while (*s) {
        if (strchr(accept, *s & 255))
            return s;
        s++;
    }
    return NULL;
}

char *strtok(char *s, char *delim)
{
    static char *save;
    char *tok;
    if (s == NULL)
        s = save;
    if (s == NULL)
        return NULL;
    s += strspn(s, delim);
    if (*s == 0) {
        save = NULL;
        return NULL;
    }
    tok = s;
    s += strcspn(s, delim);
    if (*s) {
        *s = 0;
        save = s + 1;
    } else
        save = NULL;
    return tok;
}

void *memmove(void *dst, void *src, size_t n)
{
    char *d;
    char *s;
    size_t i;
    d = dst;
    s = src;
    if (d < s) {
        for (i = 0; i < n; i++)
            d[i] = s[i];
    } else {
        i = n;
        while (i > 0) {
            i--;
            d[i] = s[i];
        }
    }
    return dst;
}

void *memchr(void *s, int c, size_t n)
{
    char *p;
    size_t i;
    p = s;
    for (i = 0; i < n; i++) {
        if ((p[i] & 255) == (c & 255))
            return p + i;
    }
    return NULL;
}

char *strdup(char *s)
{
    char *p;
    p = (char *)malloc(strlen(s) + 1);
    if (p == NULL)
        return NULL;
    strcpy(p, s);
    return p;
}

int strcoll(char *a, char *b)
{
    return strcmp(a, b);
}

size_t strxfrm(char *dst, char *src, size_t n)
{
    size_t len;
    size_t i;
    len = strlen(src);
    if (n > 0) {
        i = 0;
        while (i < n - 1 && src[i]) {
            dst[i] = src[i];
            i++;
        }
        dst[i] = 0;
    }
    return len;
}

static int fold(int c)
{
    c &= 255;
    if (c >= 'A' && c <= 'Z')
        c += 32;
    return c;
}

int strcasecmp(char *a, char *b)
{
    size_t i;
    i = 0;
    while (a[i] && fold(a[i]) == fold(b[i]))
        i++;
    return fold(a[i]) - fold(b[i]);
}

int strncasecmp(char *a, char *b, size_t n)
{
    size_t i;
    i = 0;
    while (i < n && a[i] && fold(a[i]) == fold(b[i]))
        i++;
    if (i >= n)
        return 0;
    return fold(a[i]) - fold(b[i]);
}

char *strerror(int errnum)
{
    switch (errnum) {
    case 0: return "success";
    case 1: return "I/O error";
    case 3: return "file not found";
    case 4: return "invalid argument";
    case 5: return "out of memory";
    case 6: return "too many open files";
    case 7: return "bad file descriptor";
    case 8: return "illegal seek";
    case 9: return "result out of range";
    case 10: return "function not implemented";
    case 11: return "file exists";
    default: return "unknown error";
    }
}
