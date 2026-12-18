/* fprintf.c - CC library fprintf/vfprintf
 * (see stdio.h).  CLIB4.A member FPRINTF.OBJ,
 * split from stdiox.c so an fprintf(stderr,...)
 * error path does not pull scanf. */
#include "stdio.h"

int pf_core(char *fmt, int *ap);
void pf_begin(FILE *f);
extern int (*pf_putc_fn)(int c, FILE *f);

int vfprintf(FILE *f, char *fmt, va_list ap)
{
    pf_putc_fn = fputc;
    pf_begin(f);
    return pf_core(fmt, ap);
}

int fprintf(FILE *f, char *fmt, ...)
{
    return vfprintf(f, fmt, (int *)(&fmt + 1));
}

