/* tash24.c - TASH B27 external-command
   lookup for command -v/type (target only;
   the host version is in tash22.c).  Split
   from tash22.c: one TU with fs2spec plus
   both scans exceeded the 4,608B seat. */
#include "tash.h"
#define K_CURDRV 0xE904
static int upcase(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
static char secbuf[256];
#ifndef TASH_HOST
#define FS2SPEC_NO_LOAD 1
#include "fs2spec.h"
#define DIRBUF 0xE500
int ta_root_scan(int drv, char *want,
                     char *dir, char *fpat,
                     char *pre, int start,
                     int *count)
{
    int base;
    int nblk;
    int blk;
    int off;
    int ent;
    int i;
    int len;
    char name[12];
    base = drv ? 0 : 32;
    if (__cc_blk_read(drv, base,
                      (char *)DIRBUF) != 0)
        return 0;
    if (__cc_peek(DIRBUF) != 'T' ||
        __cc_peek(DIRBUF + 1) != 'O' ||
        __cc_peek(DIRBUF + 2) != 'S' ||
        __cc_peek(DIRBUF + 3) != 'D')
        return 0;
    nblk = __cc_peek(DIRBUF + 5) & 255;
    if (nblk == 0)
        nblk = 1;
    if (nblk > 8)
        nblk = 8;
    for (blk = 0; blk < nblk; blk++) {
        if (blk > 0 &&
            __cc_blk_read(drv, base + blk,
                          (char *)DIRBUF) != 0)
            break;
        off = blk == 0 ? 16 : 0;
        for (; off + 16 <= 256; off += 16) {
            ent = DIRBUF + off;
            if (__cc_peek(ent) == 0)
                continue;
            len = 10;
            while (len > 0 &&
                   (__cc_peek(ent + len - 1) ==
                        ' ' ||
                    __cc_peek(ent + len - 1) == 0))
                len--;
            for (i = 0; i < len; i++)
                name[i] = __cc_peek(ent + i);
            name[len] = 0;
            if (!want)
                ta_glob_add(name, dir, fpat, pre,
                         start, count);
            else {
                int eq;
                eq = s_len(want) == len;
                for (i = 0; eq && i < len; i++)
                    if (upcase(name[i] & 255) !=
                        upcase(want[i] & 255))
                        eq = 0;
                if (eq)
                    return 1;
            }
        }
    }
    return 0;
}
/* ENV PATH/LIBPATH read (RST 08H 5Fh, A=0/2,
   DE=default): the same strings PATHRUN
   searches (spec 3.7.4), so command -v agrees
   with what external execution would find.
   TASH's own exported PATH is not synced to
   the system ENV (documented), so it is not
   consulted here either. */
static char env_t[] = {
    0x3E, 0, 0x11, 0, 0, 0xDD, 0xE5, 0xFD, 0xE5,
    0xCF, 0x5F, 0xFD, 0xE1, 0xDD, 0xE1, 0x38, 1,
    0xC9, 0xEB, 0xC9
};
static void env_path_str(int which, char *buf,
                         int cap)
{
    int (*fp)();
    char *def;
    char *got;
    def = which ? "FD0:/SHARE;FD0:/LIB;"
                  "RD0:/SHARE;RD0:/LIB" :
                  "FD0:/BIN;RD0:/BIN";
    env_t[1] = which ? 2 : 0;
    env_t[3] = (int)def & 255;
    env_t[4] = ((int)def >> 8) & 255;
    fp = (int (*)())((int)env_t);
    got = (char *)fp();
    s_ncpy(buf, got ? got : def, cap);
}
static int cand_exists(char *cand)
{
    int drv;
    int fs2;
    char *p;
    drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    p = cand;
    if (p[0] && upcase(p[1] & 255) == 'D' &&
        p[2] == '0' && p[3] == ':' &&
        (upcase(p[0] & 255) == 'F' ||
         upcase(p[0] & 255) == 'R')) {
        drv = upcase(p[0] & 255) == 'R' ? 1 : 0;
        p += 4;
    }
    fs2 = fs2spec_is_fs2(drv, secbuf);
    if (fs2 < 0)
        return 0;
    if (fs2) {
        if (fs2spec_pb_path(cand, drv) != 0)
            return 0;
        return !(__cc_peek(F2S_PB + 1) & 2);
    }
    if (p[0] == '/')
        p++;
    {
        int i;
        for (i = 0; p[i]; i++)
            if (p[i] == '/')
                return 0;
        if (i == 0 || i > 10)
            return 0;
    }
    return ta_root_scan(drv, p, NULL, NULL, NULL, 0, NULL);
}
int ta_ext_lookup(char *name, char *out, int cap)
{
    char cand[64];
    char list[64];
    int i;
    int which;
    for (i = 0; name[i]; i++)
        if (name[i] == ':' || name[i] == '/') {
            if (cand_exists(name)) {
                s_ncpy(out, name, cap);
                return 1;
            }
            return 0;
        }
    /* cwd first, then PATH, then LIBPATH:
       the PATHRUN search order. */
    if (cand_exists(name)) {
        s_ncpy(out, name, cap);
        return 1;
    }
    for (which = 0; which < 2; which++) {
        env_path_str(which, list, 64);
        i = 0;
        while (list[i]) {
            int j;
            j = 0;
            while (list[i] && list[i] != ';' &&
                   j < 44) {
                cand[j] = list[i];
                j++;
                i++;
            }
            if (list[i] == ';')
                i++;
            cand[j] = 0;
            if (!j)
                continue;
            if (cand[j - 1] != '/' &&
                cand[j - 1] != ':') {
                cand[j] = '/';
                j++;
                cand[j] = 0;
            }
            s_ncpy(cand + j, name, 64 - j);
            if (cand_exists(cand)) {
                s_ncpy(out, cand, cap);
                return 1;
            }
        }
    }
    return 0;
}
#endif
