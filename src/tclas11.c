/* tclas11.c - classical-language script
 * loader for the FORTRAN and Pascal images
 * (B37).  COBOL links tclas7.c instead,
 * which carries the same loader plus the
 * shared text-file layer behind its file IO
 * and COPY; TFORT/TPASCAL have no seat room
 * for that layer, so they link this
 * loader-only TU (fs2spec_load, no write
 * side). */
#include "tclas.h"
#ifdef __CC__
static char secbuf[256];
#include "fs2spec.h"
int load_script(char *file)
{
    return fs2spec_load(file, srcbuf, SRCSZ,
                        secbuf);
}
#else
#include <stdio.h>
int __cc_conout(int c) { return putchar(c); }
int load_script(char *file)
{
    FILE *f;
    int n;
    f = fopen(file, "rb");
    if (!f)
        return -1;
    n = (int)fread(srcbuf, 1, SRCSZ - 1, f);
    fclose(f);
    srcbuf[n] = 0;
    return n;
}
#endif
