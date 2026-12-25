/* tclas7.c - classical-language script
 * loader (COBOL/FORTRAN/Pascal share it).
 * Split from tclas6.c for CC's per-file
 * relocation cap once the common
 * file-specification layer (src/fs2spec.h,
 * B14) landed. */
#include "tclas.h"
static char secbuf[256];
#include "fs2spec.h"
int load_script(char *file)
{
    return fs2spec_load(file, srcbuf, SRCSZ, secbuf);
}
