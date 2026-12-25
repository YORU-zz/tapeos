/* trust21.c - Tiny Rust script loader.
 * Split from trust4.c for CC's per-file
 * relocation cap once the common
 * file-specification layer (src/fs2spec.h,
 * B14) landed.  Rides overlay group 11.
 * No trust.h: the loader needs nothing from
 * it, and the header's declarations alone
 * pushed this TU over the cap. */
#ifdef TRUST_HOST
#include <stdio.h>
#else
static char secbuf[256];
#include "fs2spec.h"
#endif
int load_file(char *file, char *buf, int cap)
{
#ifdef TRUST_HOST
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
