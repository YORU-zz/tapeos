/* tjulia67.c - Tiny Julia script loader.
 * Split from tjulia26.c: the common
 * file-specification layer (src/fs2spec.h,
 * B14) pushed that TU past the 3072-byte
 * overlay group cap. */
#include "tjulia.h"
static char secbuf[256];
#ifndef TJ_HOST
#include "fs2spec.h"
#endif
int load_file(char *file, char *buf, int cap)
{
#ifdef TJ_HOST
    FILE *f;
    int n;
    f = fopen(file, "rb");
    if (!f) return -1;
    n = (int)fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;
    return n;
#else
    return fs2spec_load(file, buf, cap, secbuf);
#endif
}
