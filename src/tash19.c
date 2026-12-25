/* tash19.c - TASH file I/O */
#include "tash.h"
#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
static int upcase(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
static char secbuf[256];
#ifdef TASH_HOST
int load_file(char *file, char *buf, int cap)
{
    int h;
    int len;
    int c;
    h = __cc_host_open(file, 0);
    if (!h)
        return -1;
    len = 0;
    while (len < cap - 1 &&
           (c = __cc_host_getc(h)) >= 0) {
        buf[len] = c;
        len++;
    }
    buf[len] = 0;
    __cc_host_close(h);
    return len;
}
int write_file(char *file, char *data, int append)
{
    int h;
    int i;
    h = __cc_host_open(file, append ? 2 : 1);
    if (!h)
        return -1;
    i = 0;
    while (data[i]) {
        __cc_host_putc(h, data[i] & 255);
        i++;
    }
    __cc_host_close(h);
    return 0;
}
#else
#define FS2SPEC_WRITE 1
#include "fs2spec.h"
int load_file(char *file, char *buf, int cap)
{
    return fs2spec_load(file, buf, cap, secbuf);
}
int write_file(char *file, char *data, int append)
{
    static char combined[CAPSZ];
    combined[0] = 0;
    if (append)
        load_file(file, combined, CAPSZ);
    {
        int l;
        l = s_len(combined);
        s_ncpy(combined + l, data, CAPSZ - l);
    }
    {
        int r;
        r = fs2spec_write(file, combined,
                          s_len(combined), secbuf);
        /* The first FS2 service call in the
           process loads the FSMOD module into
           its seat and reports failure; the
           identical second call succeeds
           (measured on xmil: first redirect
           in a script failed, second worked).
           Retry once so the first write in a
           script is not lost. */
        if (r < 0)
            r = fs2spec_write(file, combined,
                              s_len(combined),
                              secbuf);
        return r;
    }
}
#endif


