/* tpython7.c - Tiny Python script loader.
 * Split from tpython6.c for CC's per-file
 * relocation cap once the common
 * file-specification layer (src/fs2spec.h,
 * B14) landed: descriptor + hierarchical
 * paths on FS2, root names on ver.0. */
#include "tpython.h"
static char secbuf[256];
#include "fs2spec.h"
int load_script(char *file)
{
    return fs2spec_load(file, srcbuf, SRCSZ, secbuf);
}
