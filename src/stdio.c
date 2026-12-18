/* stdio.c - CC library stdio console core (see
 * stdio.h).  CLIB.A member STDIO.OBJ: errno, the
 * console streams, getchar/putchar/puts/_getch.
 * The file half (fopen/fclose/fflush/fgetc/fputc/
 * fgets/fputs/feof/ferror and the CFIO context
 * workspace) is STDIOF.OBJ in the same archive,
 * pulled only when a file function is referenced,
 * so console-only programs stay small. */
#include "stdio.h"

int __cc_conout(int c);
int __cc_keyin(void);
int __cc_getlin(char *buf, int max);

int errno;

/* Set by STDIOF.OBJ at the first fopen; exit/abort
 * call it to close open files.  The pointers keep
 * console-only programs (fprintf(stderr), perror,
 * scanf on stdin) from pulling the file half and
 * its CFIO context workspace. */
int (*__stdio_close_fn)(void);
int (*__stdio_getc_fn)(FILE *f);
int (*__stdio_putc_fn)(int c, FILE *f);
int (*__stdio_fflush_fn)(FILE *f);
int (*__stdio_flush_all_fn)(void);

static FILE stdin_file = {3, 0, 0, 0, 0, -1, {0}};
static FILE stdout_file = {4, 0, 0, 0, 0, -1, {0}};
static FILE stderr_file = {4, 0, 0, 0, 0, -1, {0}};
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
    stdout_file.pos++;
    return c & 255;
}

int getchar(void)
{
    int n;
    if (stdin_file.push >= 0) {
        n = stdin_file.push;
        stdin_file.push = -1;
        stdin_file.pos++;
        return n;
    }
    if (in_pos >= in_len) {
        n = __cc_getlin(in_line, 127);
        if (n < 0)
            n = 0;
        in_line[n] = '\n';
        in_len = n + 1;
        in_pos = 0;
    }
    stdin_file.pos++;
    return in_line[in_pos++] & 255;
}

int puts(char *s)
{
    int n;
    n = 0;
    while (s[n])
        putchar(s[n++] & 255);
    return putchar('\n');
}

/* for fflush(stdin) in STDIOF.OBJ */
void __stdio_discard_line(void)
{
    in_pos = in_len;
}

int fgetc(FILE *f)
{
    if (f == NULL)
        return EOF;
    if (f->mode == 3)
        return getchar();
    if (f->mode != 1 || __stdio_getc_fn == NULL)
        return EOF;
    return __stdio_getc_fn(f);
}

int fputc(int c, FILE *f)
{
    if (f == NULL)
        return EOF;
    if (f->mode == 4)
        return putchar(c);
    if (f->mode != 2 || __stdio_putc_fn == NULL)
        return EOF;
    return __stdio_putc_fn(c, f);
}

int fflush(FILE *f)
{
    if (f == NULL) {
        if (__stdio_flush_all_fn == NULL)
            return 0;
        return __stdio_flush_all_fn();
    }
    if (f->mode == 4)
        return 0;       /* stdout/stderr: unbuffered */
    if (f->mode == 3) {
        __stdio_discard_line();
        f->push = -1;
        return 0;
    }
    if (f->mode == 1)
        return 0;       /* read file: no-op */
    if (f->mode != 2 || __stdio_fflush_fn == NULL)
        return EOF;
    return __stdio_fflush_fn(f);
}

int feof(FILE *f)
{
    return f != NULL && f->eof;
}

int ferror(FILE *f)
{
    return f != NULL && f->err;
}
