/* tclas7.c - COBOL script loader plus the
 * shared text-file layer behind COBOL file
 * IO / COPY (B37).  Split from tclas6.c for
 * CC's per-file relocation cap once the
 * common file-specification layer
 * (src/fs2spec.h, B14) landed.  FORTRAN and
 * Pascal link the loader-only tclas11.c:
 * their images have no seat room for this
 * layer.  One file at a time; the whole
 * file (at most TFILE_CAP bytes) is
 * buffered through fs2spec_load /
 * fs2spec_write, reads are sequential lines
 * and writes flush on close.  That is the
 * honest tiny shape: no random access, no
 * second handle. */
#include "tclas.h"
static char tf_buf[TFILE_CAP];
static char tf_name[64];
static int tf_len;
static int tf_pos;
static int tf_mode; /* 0 closed 1 read 2 write */
#ifdef __CC__
static char secbuf[256];
#define FS2SPEC_WRITE 1
#include "fs2spec.h"
int load_script(char *file)
{
    return fs2spec_load(file, srcbuf, SRCSZ,
                        secbuf);
}
static int tf_load(char *name)
{
    return fs2spec_load(name, tf_buf,
                        TFILE_CAP, secbuf);
}
static int tf_flush(void)
{
    return fs2spec_write(tf_name, tf_buf,
                         tf_len, secbuf);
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
static int tf_load(char *name)
{
    FILE *f;
    int n;
    f = fopen(name, "rb");
    if (!f)
        return -1;
    n = (int)fread(tf_buf, 1, TFILE_CAP - 1, f);
    fclose(f);
    tf_buf[n] = 0;
    return n;
}
static int tf_flush(void)
{
    FILE *f;
    f = fopen(tf_name, "wb");
    if (!f)
        return -1;
    fwrite(tf_buf, 1, tf_len, f);
    fclose(f);
    return 0;
}
#endif
int tf_isopen(void)
{
    return tf_mode != 0;
}
int tf_eof(void)
{
    return tf_mode != 1 || tf_pos >= tf_len;
}
int tf_open(char *name, int write, int append)
{
    int n;
    if (tf_mode)
        tf_close();
    s_ncpy(tf_name, name, 64);
    tf_pos = 0;
    if (write && !append) {
        tf_len = 0;
        tf_buf[0] = 0;
        tf_mode = 2;
        return 0;
    }
    n = tf_load(name);
    if (n < 0) {
        if (write) {
            tf_len = 0;
            tf_buf[0] = 0;
            tf_mode = 2;
            return 0;
        }
        tf_mode = 0;
        return -1;
    }
    tf_len = n;
    tf_mode = write ? 2 : 1;
    if (write)
        tf_pos = tf_len;
    return 0;
}
int tf_readline(char *buf, int cap)
{
    int i;
    if (tf_mode != 1 || tf_pos >= tf_len)
        return 0;
    i = 0;
    while (tf_pos < tf_len &&
           tf_buf[tf_pos] != '\n') {
        if (tf_buf[tf_pos] != '\r' &&
            i < cap - 1) {
            buf[i] = tf_buf[tf_pos];
            i++;
        }
        tf_pos++;
    }
    if (tf_pos < tf_len)
        tf_pos++;
    buf[i] = 0;
    return 1;
}
int tf_write(char *s)
{
    int i;
    if (tf_mode != 2)
        return -1;
    for (i = 0; s[i]; i++) {
        if (tf_len >= TFILE_CAP - 1) {
            seterr("file buffer full");
            return -1;
        }
        tf_buf[tf_len] = s[i];
        tf_len++;
    }
    tf_buf[tf_len] = 0;
    return 0;
}
int tf_close(void)
{
    int r;
    r = 0;
    if (tf_mode == 2)
        r = tf_flush();
    tf_mode = 0;
    tf_len = 0;
    tf_pos = 0;
    return r;
}
char *tf_load_text(char *name, int *len)
{
    int n;
    if (tf_mode)
        tf_close();
    n = tf_load(name);
    if (n < 0) {
        *len = 0;
        return 0;
    }
    *len = n;
    return tf_buf;
}
