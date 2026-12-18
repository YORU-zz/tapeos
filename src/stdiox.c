/* stdiox.c - CC library fprintf/fscanf/perror
 * (see stdio.h).  CLIB4.A member STDIOX.OBJ,
 * split from lowio.c so open/read/write programs
 * do not pull printf/scanf. */
#include "stdio.h"
#include "string.h"
#include "errno.h"
#include "fcntl.h"
#include "unistd.h"

int __scanf_core(char *fmt, int *ap, FILE *file,
                 char *str);
extern int (*__scanf_getc_fn)(FILE *f);

int vfscanf(FILE *f, char *fmt, va_list ap)
{
    __scanf_getc_fn = fgetc;
    return __scanf_core(fmt, ap, f, NULL);
}

int fscanf(FILE *f, char *fmt, ...)
{
    return vfscanf(f, fmt, (int *)(&fmt + 1));
}

int vscanf(char *fmt, va_list ap)
{
    return vfscanf(stdin, fmt, ap);
}

int scanf(char *fmt, ...)
{
    return vfscanf(stdin, fmt, (int *)(&fmt + 1));
}

/* ---- remove/tmpnam (see stdio.h) ---- */
int remove(char *name)
{
    errno = ENOSYS;
    return -1;
}

int rename(char *oldname, char *newname)
{
    errno = ENOSYS;
    return -1;
}

int unlink(char *name)
{
    return remove(name);
}

char *tmpnam(char *buf)
{
    static char tmpbuf[L_tmpnam];
    static int tmpseq;
    char *out;
    int i;
    int v;
    out = buf ? buf : tmpbuf;
    tmpseq = (tmpseq + 1) % TMP_MAX;
    strcpy(out, "TMP");
    v = tmpseq;
    for (i = 7; i >= 3; i--) {
        out[i] = '0' + v % 10;
        v /= 10;
    }
    out[8] = 0;
    return out;
}

FILE *tmpfile(void)
{
    errno = ENOSYS;
    return NULL;
}


int dup(int fd)
{
    errno = ENOSYS;
    return -1;
}

int dup2(int oldfd, int newfd)
{
    errno = ENOSYS;
    return -1;
}

int pipe(int fds[2])
{
    errno = ENOSYS;
    return -1;
}

int isatty(int fd)
{
    return fd >= 0 && fd <= 2;
}


