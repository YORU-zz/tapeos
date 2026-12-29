/* tp35.c - Tiny Perl system/exec external
 * execution, split from tp27.c so its
 * overlay group fits the 4,608-byte seat
 * (B37).  See tp27.c for the model. */
#include "tperl.h"
#ifdef __CC__
int __ovl_big_put(int lo, int hi, int v);
int __ta_exec_run(int base_lo, int base_hi,
                  int pr_size);
int __argbuf(void);
int __cc_blk_read(int drv, int rec, char *buf);
#define TP_K_CURDRV 0xE904
#define TP_DIRBUF 0xE500
static int tp_find_pathrun(int *rec, int *size)
{
    int cur;
    int tries[2];
    int t;
    int drv;
    int base;
    int nblk;
    int blk;
    int off;
    int ent;
    int i;
    char *name;
    name = "PATHRUN   ";
    cur = __cc_peek(TP_K_CURDRV) == 1 ? 1 : 0;
    tries[0] = cur;
    tries[1] = 0;
    for (t = 0; t < 2; t++) {
        drv = tries[t];
        if (t == 1 && drv == cur)
            break;
        base = drv ? 0 : 32;
        if (__cc_blk_read(drv, base,
                          (char *)TP_DIRBUF) != 0)
            continue;
        if (__cc_peek(TP_DIRBUF) != 'T' ||
            __cc_peek(TP_DIRBUF + 1) != 'O' ||
            __cc_peek(TP_DIRBUF + 2) != 'S' ||
            __cc_peek(TP_DIRBUF + 3) != 'D')
            continue;
        nblk = __cc_peek(TP_DIRBUF + 5) & 255;
        if (nblk == 0)
            nblk = 1;
        if (nblk > 8)
            nblk = 8;
        for (blk = 0; blk < nblk; blk++) {
            if (blk > 0 &&
                __cc_blk_read(
                    drv, base + blk,
                    (char *)TP_DIRBUF) != 0)
                break;
            off = blk == 0 ? 16 : 0;
            for (; off + 16 <= 256; off += 16) {
                ent = TP_DIRBUF + off;
                if (__cc_peek(ent) == 0)
                    continue;
                for (i = 0; i < 10; i++)
                    if (__cc_peek(ent + i) !=
                        (name[i] & 255))
                        break;
                if (i < 10)
                    continue;
                if (__cc_peek16(ent + 14) !=
                    0x4000)
                    continue;
                *size = __cc_peek16(ent + 12);
                if (*size <= 0 || *size > 4096)
                    continue;
                *rec = __cc_peek16(ent + 10);
                return drv;
            }
        }
    }
    return -1;
}
static int tp_exec_external(int argc,
                            char **argv)
{
    int i;
    int total;
    int drv;
    int rec;
    int size;
    int nsec;
    int sec;
    int j;
    int n;
    int argbuf;
    int dst;
    unsigned int blo;
    unsigned int lo;
    int hi;
    int cur;
    if (!tp_exec_ok)
        return -1;
    total = 3;
    for (i = 0; i < argc; i++)
        total += slen(argv[i]) + 1;
    if (argc + 1 > 8 || total > 46)
        return -1;
    cur = __cc_peek(TP_K_CURDRV);
    drv = tp_find_pathrun(&rec, &size);
    if (drv < 0)
        return -1;
    blo = (tp_exec_base[0] & 255) |
          ((tp_exec_base[1] & 255) << 8);
    lo = blo + 0xA000;
    hi = (tp_exec_base[2] & 255) +
         (lo < blo ? 1 : 0);
    nsec = (size + 255) >> 8;
    for (sec = 0; sec < nsec; sec++) {
        if (__cc_blk_read(drv, rec + sec,
                          (char *)TP_DIRBUF) != 0)
            return -1;
        n = size - sec * 256;
        if (n > 256)
            n = 256;
        for (j = 0; j < n; j++) {
            __ovl_big_put(
                (int)lo, hi,
                __cc_peek(TP_DIRBUF + j) & 255);
            lo++;
            if (lo == 0)
                hi++;
        }
    }
    argbuf = __argbuf();
    for (i = 0; i < 64; i++)
        __cc_poke(argbuf + i, 0);
    __cc_poke(argbuf, argc + 1);
    dst = argbuf + 17;
    for (i = -1; i < argc; i++) {
        char *tok;
        tok = i < 0 ? "-x" : argv[i];
        __cc_poke16(argbuf + 1 + (i + 1) * 2,
                    dst);
        j = 0;
        while (tok[j]) {
            __cc_poke(dst, tok[j] & 255);
            dst++;
            j++;
        }
        __cc_poke(dst, 0);
        dst++;
    }
    __ta_exec_run((int)blo,
                  tp_exec_base[2] & 255, size);
    __cc_poke(TP_K_CURDRV, cur);
    return __cc_peek(argbuf + 63) & 255;
}
#endif
int tp_system_args(Val **args, int n)
{
    static char cmdbuf[128];
    static char *argv2[8];
    int argc2;
    int i;
    int pos;
    if (n <= 0)
        return -1;
    if (n == 1) {
        /* split the single string on spaces
           into a private copy */
        int len;
        len = args[0]->len;
        if (len > 127)
            len = 127;
        for (i = 0; i < len; i++)
            cmdbuf[i] = args[0]->s[i];
        cmdbuf[len] = 0;
        argc2 = 0;
        pos = 0;
        while (cmdbuf[pos] && argc2 < 8) {
            while (cmdbuf[pos] == ' ' ||
                   cmdbuf[pos] == '\t')
                pos++;
            if (!cmdbuf[pos])
                break;
            argv2[argc2] = cmdbuf + pos;
            argc2++;
            while (cmdbuf[pos] &&
                   cmdbuf[pos] != ' ' &&
                   cmdbuf[pos] != '\t')
                pos++;
            if (cmdbuf[pos]) {
                cmdbuf[pos] = 0;
                pos++;
            }
        }
        if (argc2 == 0)
            return -1;
    } else {
        argc2 = n > 8 ? 8 : n;
        for (i = 0; i < argc2; i++)
            argv2[i] = args[i]->s;
    }
#ifdef __CC__
    return tp_exec_external(argc2, argv2);
#else
    {
        char line[256];
        int rc;
        line[0] = 0;
        for (i = 0; i < argc2; i++) {
            if (i > 0)
                strcat(line, " ");
            strcat(line, argv2[i]);
        }
        rc = system(line);
        if (rc < 0)
            return -1;
        return (rc >> 8) & 255;
    }
#endif
}
