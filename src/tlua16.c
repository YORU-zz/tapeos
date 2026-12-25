/* tlua16.c - Tiny Lua script loader.  Split
 * from tlua5.c for CC's per-file relocation
 * cap once the common file-specification
 * layer (src/fs2spec.h, B14) landed.  Rides
 * overlay group 8 with tlua12. */
#include "tlua.h"
static char secbuf[256];
#ifndef TL_HOST
#include "fs2spec.h"
#endif
int load_script(char *file)
{
#ifdef TL_HOST
    FILE *f;
    int len;
    f = fopen(file, "rb");
    if (!f)
        return -1;
    len = (int)fread(srcbuf, 1, SRCSZ - 1, f);
    fclose(f);
    srcbuf[len] = 0;
    return len;
#else
    return fs2spec_load(file, srcbuf, SRCSZ, secbuf);
#endif
}
