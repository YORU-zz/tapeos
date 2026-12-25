/* terl15.c - Tiny Erlang script loader.
 * Split from terl5.c: the common
 * file-specification layer (src/fs2spec.h,
 * B14) pushed overlay group 5 past the seat
 * cap.  Rides overlay group 1. */
#include "terl.h"
static char secbuf[256];
#ifndef TE_HOST
#include "fs2spec.h"
#endif
int load_file(char *file, char *buf, int cap)
{
#ifdef TE_HOST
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
