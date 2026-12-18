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
static int parse_name(char *file, char *name10,
                      int *drv)
{
    int i;
    int c;
    *drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    if (file[0] && upcase(file[1] & 255) == 'D' &&
        file[2] >= '0' && file[2] <= '9' &&
        file[3] == ':') {
        if (upcase(file[0] & 255) == 'F' &&
            file[2] == '0')
            *drv = 0;
        else if (upcase(file[0] & 255) == 'R' &&
                 file[2] == '0')
            *drv = 1;
        else
            return -1;
        file += 4;
    }
    if (file[0] == '/')
        file++;
    i = 0;
    while (file[i]) {
        c = file[i] & 255;
        if (i >= 10 || c <= 32 || c == '/' ||
            c == ':')
            return -1;
        name10[i] = upcase(c);
        i++;
    }
    if (i == 0)
        return -1;
    while (i < 10)
        name10[i++] = ' ';
    return 0;
}
static void set_namebuf(char *name10)
{
    int i;
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, name10[i] & 255);
}
int load_file(char *file, char *buf, int cap)
{
    char name10[10];
    int drv;
    int old;
    int ent;
    int rec;
    int left;
    int len;
    int i;
    if (parse_name(file, name10, &drv) < 0)
        return -1;
    old = __cc_peek(K_CURDRV);
    set_namebuf(name10);
    __cc_poke(K_CURDRV, drv);
    ent = 0;
    if (__cc_fs_begin() == 0)
        ent = __cc_fs_find();
    __cc_poke(K_CURDRV, old);
    if (ent == 0)
        return -1;
    rec = __cc_peek16(ent + 10);
    left = __cc_peek16(ent + 12);
    len = 0;
    while (left > 0 && len < cap - 1) {
        int n;
        if (__cc_blk_read(drv, rec, secbuf) != 0)
            break;
        rec++;
        n = left > 256 ? 256 : left;
        if (n > cap - 1 - len)
            n = cap - 1 - len;
        for (i = 0; i < n; i++) {
            buf[len] = secbuf[i];
            len++;
        }
        left -= n;
    }
    buf[len] = 0;
    return len;
}
#define K_FWSEC 0xE90B
#define K_FWLEN 0xE909
#define K_FWLOAD 0xE920
int write_file(char *file, char *data, int append)
{
    static char combined[CAPSZ];
    char name10[10];
    int drv;
    int old;
    int out[2];
    int rec;
    int left;
    int total;
    int pos;
    int i;
    combined[0] = 0;
    if (append)
        load_file(file, combined, CAPSZ);
    {
        int l;
        l = s_len(combined);
        s_ncpy(combined + l, data, CAPSZ - l);
    }
    if (parse_name(file, name10, &drv) < 0)
        return -1;
    total = s_len(combined);
    old = __cc_peek(K_CURDRV);
    set_namebuf(name10);
    __cc_poke(K_CURDRV, drv);
    __cc_fs_begin();
    __cc_fs_find();
    set_namebuf(name10);
    __cc_poke16(K_FWSEC, 0);
    __cc_poke16(K_FWLOAD, 0);
    out[0] = 0;
    out[1] = 0;
    if (__cc_fs_alloc(0, out) != 0) {
        __cc_poke(K_CURDRV, old);
        return -1;
    }
    __cc_poke(K_CURDRV, old);
    rec = out[0];
    left = out[1];
    pos = 0;
    while (pos < total) {
        for (i = 0; i < 256; i++)
            secbuf[i] = pos + i < total ?
                combined[pos + i] : 0;
        if (left <= 0 ||
            __cc_blk_write(drv, rec, secbuf) != 0)
            return -1;
        rec++;
        left--;
        pos += 256;
    }
    old = __cc_peek(K_CURDRV);
    set_namebuf(name10);
    __cc_poke(K_CURDRV, drv);
    __cc_poke16(K_FWLEN, total);
    __cc_poke16(K_FWLOAD, 0);
    if (__cc_fs_commit() != 0) {
        __cc_poke(K_CURDRV, old);
        return -1;
    }
    __cc_poke(K_CURDRV, old);
    return 0;
}
#endif

