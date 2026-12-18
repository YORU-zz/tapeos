/* stdio.c - CC library stdio (see stdio.h).
 * Up to FOPEN_MAX CFIO files at a time with CFIO
 * version 3 (one with an older CFIO); the console
 * streams are separate.  CFIO keeps one handle
 * current, so the library selects the target handle
 * before each operation and caches the selection. */
#include "stdio.h"

int __cc_conout(int c);
int __cc_keyin(void);
int __cc_getlin(char *buf, int max);
int __cc_cfio_open(char *name, int mode);
int __cc_cfio_close(void);
int __cc_cfio_getc(void);
int __cc_cfio_putc(int c);
int __cc_cfio_setup(int cap, char *ws);
int __cc_cfio_select(int handle);
int __cc_cfio_flush(void);

int errno;

static FILE stdin_file = {3, 0, 0, 0};
static FILE stdout_file = {4, 0, 0, 0};
static FILE stderr_file = {4, 0, 0, 0};
static FILE file_slots[FOPEN_MAX];
/* CFIO context workspace: (FOPEN_MAX - 1) slots of
 * 2756 bytes (interface-spec 11.2). */
static char cfio_ws[(FOPEN_MAX - 1) * 2756];
static int cfio_cap;    /* 0 = not set up yet */
static int cfio_cur;    /* selected handle, 0 = none */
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

static int cfio_setup(void)
{
    if (cfio_cap == 0) {
        if (__cc_cfio_setup(FOPEN_MAX, cfio_ws))
            cfio_cap = FOPEN_MAX;
        else
            cfio_cap = 1;       /* older CFIO */
        cfio_cur = 0;
    }
    return cfio_cap;
}

static int cfio_select(FILE *f)
{
    if (cfio_cap <= 1)
        return 0;
    if (cfio_cur == f->handle)
        return 0;
    if (__cc_cfio_select(f->handle) < 0)
        return -1;
    cfio_cur = f->handle;
    return 0;
}

FILE *fopen(char *name, char *mode)
{
    int m;
    int i;
    int h;
    FILE *slot;
    cfio_setup();
    slot = NULL;
    for (i = 0; i < cfio_cap; i++) {
        if (file_slots[i].mode == 0) {
            slot = &file_slots[i];
            break;
        }
    }
    if (slot == NULL) {
        errno = 6;      /* open cap reached */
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
    h = __cc_cfio_open(name, m);
    if (h == 0) {
        errno = 3;
        return NULL;
    }
    slot->mode = m == 'r' ? 1 : 2;
    slot->eof = 0;
    slot->err = 0;
    slot->handle = h;
    cfio_cur = h;       /* open makes it current */
    errno = 0;
    return slot;
}

int fclose(FILE *f)
{
    int r;
    if (f == NULL || f->mode == 0)
        return EOF;
    if (f->mode >= 3)
        return 0;       /* console: nothing to do */
    if (cfio_select(f) < 0) {
        errno = 1;
        return EOF;
    }
    r = __cc_cfio_close();
    f->mode = 0;
    cfio_cur = 0;
    if (r != 0) {
        errno = 1;
        return EOF;
    }
    return 0;
}

/* for exit(): close every open CFIO file */
int _libc_close_all(void)
{
    int i;
    int r;
    r = 0;
    for (i = 0; i < FOPEN_MAX; i++) {
        if (file_slots[i].mode == 1 ||
            file_slots[i].mode == 2) {
            if (fclose(&file_slots[i]) != 0)
                r = EOF;
        }
    }
    return r;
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
    if (cfio_select(f) < 0) {
        f->err = 1;
        return EOF;
    }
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
    if (cfio_select(f) < 0) {
        f->err = 1;
        errno = 1;
        return EOF;
    }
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

/* fflush: write out buffered output without closing.
 * NULL flushes every open write stream (and the
 * console streams, which are unbuffered); it returns
 * EOF if any of them fails, after trying them all.
 * stdout/stderr are unbuffered (CONOUT per byte), so
 * they always succeed.  stdin discards the unread
 * remainder of the cooked line buffer (the POSIX
 * reading of fflush on an input stream; ISO C leaves
 * it undefined, we define it harmlessly).  A read
 * file has no library pushback buffer, so it succeeds
 * as a no-op and the read position does not move.
 * A write file goes through CFIO ctl flush (version
 * 5): TOSD/FS1 commits a snapshot and keeps staging,
 * foreign media refuse a partial record (see
 * stdio.h), devices act as at close.  An older CFIO
 * has no flush path and the call fails with EOF. */
int fflush(FILE *f)
{
    int i;
    int r;
    if (f == NULL) {
        r = 0;
        for (i = 0; i < FOPEN_MAX; i++) {
            if (file_slots[i].mode == 2) {
                if (fflush(&file_slots[i]) != 0)
                    r = EOF;
            }
        }
        return r;
    }
    if (f->mode == 4)
        return 0;       /* stdout/stderr: unbuffered */
    if (f->mode == 3) {
        in_pos = in_len;        /* discard line rest */
        return 0;
    }
    if (f->mode == 1)
        return 0;       /* read file: no-op */
    if (f->mode != 2)
        return EOF;     /* closed stream */
    if (cfio_select(f) < 0) {
        f->err = 1;
        errno = 1;
        return EOF;
    }
    if (__cc_cfio_flush() != 0) {
        f->err = 1;
        errno = 1;
        return EOF;
    }
    return 0;
}

int feof(FILE *f)
{
    return f != NULL && f->eof;
}

int ferror(FILE *f)
{
    return f != NULL && f->err;
}

