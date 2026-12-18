/* stdioy.c - CC library gets/fgets/fputs/setbuf
 * (see stdio.h).  CLIB4.A member STDIOY.OBJ,
 * split from stdiox.c so a plain fgets filter
 * does not pull scanf. */
#include "stdio.h"

char *gets(char *buf)
{
    int i;
    int c;
    i = 0;
    for (;;) {
        c = getchar();
        if (c == EOF) {
            if (i == 0)
                return NULL;
            break;
        }
        if (c == '\n')
            break;
        buf[i++] = c;
    }
    buf[i] = 0;
    return buf;
}


void setbuf(FILE *f, char *buf)
{
    /* accepted and ignored: CFIO buffers, we do not */
}


int setvbuf(FILE *f, char *buf, int mode, size_t n)
{
    return f == NULL ? -1 : 0;
}


char *fgets(char *buf, int n, FILE *f)
{
    int i;
    int c;
    if (n <= 1)
        return NULL;
    i = 0;
    while (i < n - 1) {
        c = fgetc(f);
        if (c == EOF)
            break;
        buf[i++] = c;
        if (c == '\n')
            break;
    }
    if (i == 0)
        return NULL;
    buf[i] = 0;
    return buf;
}


int fputs(char *s, FILE *f)
{
    int n;
    n = 0;
    while (s[n]) {
        if (fputc(s[n] & 255, f) == EOF)
            return EOF;
        n++;
    }
    return n;
}

