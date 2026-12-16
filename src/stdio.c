/* stdio.c - CC library stdio (see stdio.h).
 * One CFIO file at a time; console is separate. */
#include "stdio.h"

int __cc_conout(int c);
int __cc_keyin(void);
int __cc_getlin(char *buf, int max);
int __cc_cfio_open(char *name, int mode);
int __cc_cfio_close(void);
int __cc_cfio_getc(void);
int __cc_cfio_putc(int c);

int errno;

static FILE stdin_file = {3, 0, 0};
static FILE stdout_file = {4, 0, 0};
static FILE stderr_file = {4, 0, 0};
static FILE file_slot;
FILE *stdin = &stdin_file;
FILE *stdout = &stdout_file;
FILE *stderr = &stderr_file;

/* line-cooked stdin state */
static char in_line[130];
static int in_pos;
static int in_len;

int _getch(void)
{
    return __cc_keyin() & 255;
}

int putchar(int c)
{
    __cc_conout(c & 255);
    return c & 255;
}

int getchar(void)
{
    int n;
    if (in_pos >= in_len) {
        n = __cc_getlin(in_line, 127);
        if (n < 0)
            n = 0;
        in_line[n] = '\n';
        in_len = n + 1;
        in_pos = 0;
    }
    return in_line[in_pos++] & 255;
}

FILE *fopen(char *name, char *mode)
{
    int m;
    if (file_slot.mode != 0) {
        errno = 6;      /* CFIO single-open */
        return NULL;
    }
    if (mode[0] == 'r')
        m = 'r';
    else if (mode[0] == 'w')
        m = 'w';
    else {
        errno = 4;
        return NULL;
    }
    if (mode[1] != 0 && mode[1] != 'b') {
        errno = 4;      /* no append/update */
        return NULL;
    }
    if (mode[1] == 'b' && mode[2] != 0) {
        errno = 4;
        return NULL;
    }
    if (__cc_cfio_open(name, m) == 0) {
        errno = 3;
        return NULL;
    }
    file_slot.mode = m == 'r' ? 1 : 2;
    file_slot.eof = 0;
    file_slot.err = 0;
    errno = 0;
    return &file_slot;
}

int fclose(FILE *f)
{
    int r;
    if (f == NULL || f->mode == 0)
        return EOF;
    if (f->mode >= 3)
        return 0;       /* console: nothing to do */
    r = __cc_cfio_close();
    f->mode = 0;
    if (r != 0) {
        errno = 1;
        return EOF;
    }
    return 0;
}

/* for exit(): close the CFIO file if one is open */
int _libc_close_all(void)
{
    if (file_slot.mode == 1 || file_slot.mode == 2)
        return fclose(&file_slot);
    return 0;
}

int fgetc(FILE *f)
{
    int c;
    if (f == NULL)
        return EOF;
    if (f->mode == 3)
        return getchar();
    if (f->mode != 1)
        return EOF;
    c = __cc_cfio_getc();
    if (c < 0) {
        f->eof = 1;
        return EOF;
    }
    return c & 255;
}

int fputc(int c, FILE *f)
{
    if (f == NULL)
        return EOF;
    if (f->mode == 4)
        return putchar(c);
    if (f->mode != 2)
        return EOF;
    if (__cc_cfio_putc(c & 255) < 0) {
        f->err = 1;
        errno = 1;
        return EOF;
    }
    return c & 255;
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

int puts(char *s)
{
    if (fputs(s, stdout) == EOF)
        return EOF;
    return putchar('\n');
}

int feof(FILE *f)
{
    return f != NULL && f->eof;
}

int ferror(FILE *f)
{
    return f != NULL && f->err;
}

