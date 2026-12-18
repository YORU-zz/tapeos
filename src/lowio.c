/* lowio.c - CC library stdio second half and
 * low-level I/O (see stdio.h / unistd.h).
 * CLIB4.A member LOWIO.OBJ over the CLIB.A stdio
 * core; descriptors and FILE streams are two views
 * of the same slots.  fprintf/fscanf/perror are
 * STDIOX.OBJ so a plain open/read/write program
 * does not pull printf/scanf. */
#include "stdio.h"
#include "unistd.h"
#include "fcntl.h"
#include "errno.h"

extern FILE __stdio_slots[];
int getc(FILE *f) { return fgetc(f); }
int putc(int c, FILE *f) { return fputc(c, f); }

size_t fread(void *buf, size_t size, size_t n,
             FILE *f)
{
    size_t total;
    size_t i;
    int c;
    char *p;
    if (size == 0 || n == 0)
        return 0;
    total = size * n;
    p = buf;
    for (i = 0; i < total; i++) {
        c = fgetc(f);
        if (c == EOF)
            break;
        p[i] = c;
    }
    return i / size;
}

size_t fwrite(void *buf, size_t size, size_t n,
              FILE *f)
{
    size_t total;
    size_t i;
    char *p;
    if (size == 0 || n == 0)
        return 0;
    total = size * n;
    p = buf;
    for (i = 0; i < total; i++) {
        if (fputc(p[i] & 255, f) == EOF)
            break;
    }
    return i / size;
}

int ungetc(int c, FILE *f)
{
    if (f == NULL || c == EOF)
        return EOF;
    if (f->mode != 1 && f->mode != 3)
        return EOF;
    if (f->push >= 0)
        return EOF;             /* one pushback only */
    f->push = c & 255;
    f->eof = 0;
    if (f->pos > 0)
        f->pos--;
    return c & 255;
}

void clearerr(FILE *f)
{
    if (f) {
        f->eof = 0;
        f->err = 0;
    }
}

/* Reopen a read stream by its kept name, in place:
 * the slot identity (and descriptor) survives. */
static int reopen_read(FILE *f)
{
    char name[16];
    FILE *nf;
    int i;
    for (i = 0; i < 16; i++)
        name[i] = f->name[i];
    if (name[0] == 0)
        return -1;
    fclose(f);
    nf = fopen(name, "r");
    if (nf == NULL)
        return -1;
    if (nf != f) {
        *f = *nf;
        nf->mode = 0;
        nf->push = -1;
    }
    return 0;
}

int fseek(FILE *f, long offset, int whence)
{
    long target;
    if (f == NULL || f->mode == 0) {
        errno = EBADF;
        return -1;
    }
    if (f->mode >= 3) {
        errno = ESPIPE;
        return -1;
    }
    if (f->mode == 2) {
        /* write stream: current position only */
        if ((whence == SEEK_CUR && offset == 0) ||
            (whence == SEEK_SET && offset == f->pos)) {
            f->eof = 0;
            return 0;
        }
        errno = ESPIPE;
        return -1;
    }
    /* read stream */
    if (whence == SEEK_SET)
        target = offset;
    else if (whence == SEEK_CUR)
        target = f->pos + offset;
    else if (whence == SEEK_END) {
        while (fgetc(f) != EOF)
            ;
        target = f->pos + offset;
    } else {
        errno = EINVAL;
        return -1;
    }
    if (target < 0) {
        errno = EINVAL;
        return -1;
    }
    f->eof = 0;
    if (target == f->pos) {
        if (f->push >= 0) {
            f->push = -1;       /* discard pushback */
            f->pos++;
        }
        return 0;
    }
    if (target < f->pos) {
        if (reopen_read(f) != 0) {
            errno = EIO;
            return -1;
        }
    }
    while (f->pos < target) {
        if (fgetc(f) == EOF) {
            f->eof = 0;         /* stop at the end */
            break;
        }
    }
    return 0;
}

long ftell(FILE *f)
{
    if (f == NULL || f->mode == 0 || f->mode == 3) {
        errno = ESPIPE;
        return -1;
    }
    return f->pos;
}

void rewind(FILE *f)
{
    fseek(f, 0L, SEEK_SET);
    clearerr(f);
}

FILE *freopen(char *name, char *mode, FILE *f)
{
    FILE *nf;
    if (f == NULL || f->mode >= 3) {
        errno = EINVAL;
        return NULL;
    }
    if (f->mode != 0)
        fclose(f);
    nf = fopen(name, mode);
    if (nf == NULL)
        return NULL;
    if (nf != f) {
        *f = *nf;
        nf->mode = 0;
        nf->push = -1;
    }
    return f;
}

static int stdio_fileno(FILE *f)
{
    int i;
    if (f == stdin)
        return 0;
    if (f == stdout)
        return 1;
    if (f == stderr)
        return 2;
    for (i = 0; i < FOPEN_MAX; i++) {
        if (f == &__stdio_slots[i])
            return 3 + i;
    }
    return -1;
}

static FILE *stdio_file(int fd)
{
    if (fd == 0)
        return stdin;
    if (fd == 1)
        return stdout;
    if (fd == 2)
        return stderr;
    if (fd >= 3 && fd < 3 + FOPEN_MAX)
        return &__stdio_slots[fd - 3];
    return NULL;
}

int fileno(FILE *f)
{
    return stdio_fileno(f);
}

FILE *fdopen(int fd, char *mode)
{
    FILE *f;
    f = stdio_file(fd);
    if (f == NULL || f->mode == 0) {
        errno = EBADF;
        return NULL;
    }
    if (mode[0] == 'r' &&
        (f->mode == 1 || f->mode == 3))
        return f;
    if (mode[0] == 'w' &&
        (f->mode == 2 || f->mode == 4))
        return f;
    errno = EINVAL;
    return NULL;
}

/* ---- low-level I/O ---- */
int open(char *name, int flags, ...)
{
    FILE *f;
    int acc;
    acc = flags & O_ACCMODE;
    if (acc == O_RDWR || (flags & O_APPEND)) {
        errno = EINVAL;
        return -1;
    }
    if (acc == O_WRONLY && (flags & O_CREAT) &&
        (flags & O_EXCL)) {
        FILE *probe;
        probe = fopen(name, "r");
        if (probe != NULL) {
            fclose(probe);
            errno = EEXIST;
            return -1;
        }
    }
    f = fopen(name, acc == O_RDONLY ? "r" : "w");
    if (f == NULL)
        return -1;
    return stdio_fileno(f);
}

int close(int fd)
{
    FILE *f;
    f = stdio_file(fd);
    if (f == NULL || f->mode == 0) {
        errno = EBADF;
        return -1;
    }
    if (f->mode >= 3)
        return 0;       /* console: no-op */
    return fclose(f) == 0 ? 0 : -1;
}

int read(int fd, void *buf, int n)
{
    FILE *f;
    char *p;
    int i;
    int c;
    f = stdio_file(fd);
    if (f == NULL || n < 0 ||
        (f->mode != 1 && f->mode != 3)) {
        errno = EBADF;
        return -1;
    }
    p = buf;
    i = 0;
    while (i < n) {
        c = fgetc(f);
        if (c == EOF)
            break;
        p[i++] = c;
        if (f->mode == 3 && c == '\n')
            break;              /* terminal: one line */
    }
    if (i == 0 && f->err) {
        errno = EIO;
        return -1;
    }
    return i;
}

int write(int fd, void *buf, int n)
{
    FILE *f;
    char *p;
    int i;
    f = stdio_file(fd);
    if (f == NULL || n < 0 ||
        (f->mode != 2 && f->mode != 4)) {
        errno = EBADF;
        return -1;
    }
    p = buf;
    i = 0;
    while (i < n) {
        if (fputc(p[i] & 255, f) == EOF)
            break;
        i++;
    }
    if (i == 0 && n > 0) {
        errno = EIO;
        return -1;
    }
    return i;
}

long lseek(int fd, long offset, int whence)
{
    FILE *f;
    f = stdio_file(fd);
    if (f == NULL || f->mode == 0) {
        errno = EBADF;
        return -1;
    }
    if (fseek(f, offset, whence) != 0)
        return -1;
    return f->pos;
}

int access(char *name, int mode)
{
    FILE *f;
    if (mode & W_OK) {
        errno = ENOSYS;
        return -1;
    }
    f = fopen(name, "r");
    if (f == NULL)
        return -1;
    fclose(f);
    return 0;
}

int fgetpos(FILE *f, fpos_t *pos)
{
    long p;
    p = ftell(f);
    if (p < 0)
        return -1;
    *pos = p;
    return 0;
}

int fsetpos(FILE *f, fpos_t *pos)
{
    return fseek(f, *pos, SEEK_SET);
}

int creat(char *name, int mode)
{
    return open(name, O_WRONLY | O_CREAT | O_TRUNC);
}
