/* tgo20.c - Tiny Go script loader.  Split
 * from tgo.c: the common file-specification
 * layer (src/fs2spec.h, B14) pushed the
 * resident image past the 0xC000 overlay
 * seat.  Rides overlay group 11. */
#include "tgo.h"
static char secbuf[256];
#ifndef TG_HOST
#include "fs2spec.h"
#endif
int load_file(char *file, char *buf, int cap)
{
#ifdef TG_HOST
    FILE *f; int n;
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
