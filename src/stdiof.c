/* stdiof.c - CC library stdio file half (see
 * stdio.h).  CLIB.A member STDIOF.OBJ, split from
 * stdio.c 2026-12-18 so a program that only uses
 * the console (printf/getchar/putchar) does not
 * pay for the CFIO context workspace (about
 * 8.3 KB) or the file code: TLINK pulls this
 * member only when a file function is referenced.
 * Up to FOPEN_MAX CFIO files at a time with CFIO
 * version 3 (one with an older CFIO).  CFIO keeps
 * one handle current, so the library selects the
 * target handle before each operation and caches
 * the selection. */
#include "stdio.h"

int __cc_cfio_open(char *name, int mode);
int __cc_cfio_close(void);
int __cc_cfio_getc(void);
int __cc_cfio_putc(int c);
int __cc_cfio_setup(int cap, char *ws);
int __cc_cfio_select(int handle);
int __cc_cfio_flush(void);
void __stdio_discard_line(void);
extern int (*__stdio_close_fn)(void);
extern int (*__stdio_getc_fn)(FILE *f);
extern int (*__stdio_putc_fn)(int c, FILE *f);
extern int (*__stdio_fflush_fn)(FILE *f);
extern int (*__stdio_flush_all_fn)(void);
int __file_getc(FILE *f);
int __file_putc(int c, FILE *f);
int __file_fflush(FILE *f);
int __file_flush_all(void);
int _libc_close_all(void);

FILE __stdio_slots[FOPEN_MAX];
/* CFIO context workspace: (FOPEN_MAX - 1) slots of
 * 2756 bytes (interface-spec 11.2). */
static char cfio_ws[(FOPEN_MAX - 1) * 2756];
static int cfio_cap;    /* 0 = not set up yet */
static int cfio_cur;    /* selected handle, 0 = none */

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
        if (__stdio_slots[i].mode == 0) {
            slot = &__stdio_slots[i];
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
    slot->pos = 0;
    slot->push = -1;
    slot->name[0] = 0;
    for (i = 0; name[i] && i < 15; i++)
        slot->name[i] = name[i];
    if (name[i] == 0)
        slot->name[i] = 0;
    else
        slot->name[0] = 0;      /* too long to keep */
    cfio_cur = h;       /* open makes it current */
    __stdio_close_fn = _libc_close_all;
    __stdio_getc_fn = __file_getc;
    __stdio_putc_fn = __file_putc;
    __stdio_fflush_fn = __file_fflush;
    __stdio_flush_all_fn = __file_flush_all;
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
    f->push = -1;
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
        if (__stdio_slots[i].mode == 1 ||
            __stdio_slots[i].mode == 2) {
            if (fclose(&__stdio_slots[i]) != 0)
                r = EOF;
        }
    }
    return r;
}

int __file_getc(FILE *f)
{
    int c;
    if (f == NULL)
        return EOF;
    if (f->mode == 3)
        return getchar();
    if (f->mode != 1)
        return EOF;
    if (f->push >= 0) {
        c = f->push;
        f->push = -1;
        f->pos++;
        return c;
    }
    if (cfio_select(f) < 0) {
        f->err = 1;
        return EOF;
    }
    c = __cc_cfio_getc();
    if (c < 0) {
        f->eof = 1;
        return EOF;
    }
    f->pos++;
    return c & 255;
}

int __file_putc(int c, FILE *f)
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
    f->pos++;
    return c & 255;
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
int __file_fflush(FILE *f)
{
    if (f->mode == 4)
        return 0;       /* stdout/stderr: unbuffered */
    if (f->mode == 3) {
        __stdio_discard_line();
        f->push = -1;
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




int __file_flush_all(void)
{
    int i;
    int r;
    r = 0;
    for (i = 0; i < FOPEN_MAX; i++) {
        if (__stdio_slots[i].mode == 2) {
            if (__file_fflush(&__stdio_slots[i]) != 0)
                r = EOF;
        }
    }
    return r;
}
