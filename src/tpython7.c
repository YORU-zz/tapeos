/* tpython7.c - Tiny Python script loader
 * and B37 file-object layer.  Split from
 * tpython6.c for CC's per-file relocation
 * cap once the common file-specification
 * layer (src/fs2spec.h, B14) landed:
 * descriptor + hierarchical paths on FS2,
 * root names on FS0.
 *
 * open() buffers the whole file (at most
 * PYFILE_CAP bytes, PYFILE_MAX handles)
 * through fs2spec_load / fs2spec_write;
 * reads are sequential, writes flush on
 * close.  Modes r/w/a with optional b/+;
 * r+ and w+ read back what was buffered. */
#include "tpython.h"
char pyf_buf[PYFILE_MAX][PYFILE_CAP];
char pyf_name[PYFILE_MAX][64];
int pyf_len[PYFILE_MAX];
int pyf_pos[PYFILE_MAX];
int pyf_mode[PYFILE_MAX]; /* 0 closed
                                    1 read 2 write
                                    3 read/write */
#ifdef __CC__
static char secbuf[256];
#define FS2SPEC_WRITE 1
#include "fs2spec.h"
int load_script(char *file)
{
    return fs2spec_load(file, srcbuf, SRCSZ,
                        secbuf);
}
static int pyf_load(int idx, char *name)
{
    return fs2spec_load(name, pyf_buf[idx],
                        PYFILE_CAP, secbuf);
}
int pyf_flush(int idx)
{
    return fs2spec_write(pyf_name[idx],
                         pyf_buf[idx],
                         pyf_len[idx], secbuf);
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
static int pyf_load(int idx, char *name)
{
    FILE *f;
    int n;
    f = fopen(name, "rb");
    if (!f)
        return -1;
    n = (int)fread(pyf_buf[idx], 1,
                   PYFILE_CAP - 1, f);
    fclose(f);
    pyf_buf[idx][n] = 0;
    return n;
}
int pyf_flush(int idx)
{
    FILE *f;
    f = fopen(pyf_name[idx], "wb");
    if (!f)
        return -1;
    fwrite(pyf_buf[idx], 1, pyf_len[idx], f);
    fclose(f);
    return 0;
}
#endif
int pyf_open(char *name, char *mode)
{
    int idx;
    int i;
    int write;
    int append;
    int plus;
    int n;
    idx = -1;
    for (i = 0; i < PYFILE_MAX; i++)
        if (pyf_mode[i] == 0) {
            idx = i;
            break;
        }
    if (idx < 0)
        return -1;
    write = 0;
    append = 0;
    plus = 0;
    for (i = 0; mode[i]; i++) {
        if (mode[i] == 'w')
            write = 1;
        else if (mode[i] == 'a') {
            write = 1;
            append = 1;
        } else if (mode[i] == '+')
            plus = 1;
    }
    s_ncpy(pyf_name[idx], name, 64);
    pyf_pos[idx] = 0;
    if (write && !append && !plus) {
        pyf_len[idx] = 0;
        pyf_buf[idx][0] = 0;
        pyf_mode[idx] = 2;
        return idx;
    }
    n = pyf_load(idx, name);
    if (n < 0) {
        if (write) {
            pyf_len[idx] = 0;
            pyf_buf[idx][0] = 0;
            pyf_mode[idx] = plus ? 3 : 2;
            return idx;
        }
        return -1;
    }
    pyf_len[idx] = n;
    if (write && !append) {
        /* w+ truncates */
        pyf_len[idx] = 0;
        pyf_buf[idx][0] = 0;
    }
    pyf_mode[idx] = write ? (plus ? 3 : 2) : 1;
    if (append)
        pyf_pos[idx] = pyf_len[idx];
    return idx;
}
