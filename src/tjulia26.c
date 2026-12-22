/* tjulia26.c - Tiny Julia load + main */
#include "tjulia.h"

/* Script reading through the legacy shell FS
 * services (as TFORTH): root files only,
 * 1..10 char names, optional FD0:/RD0:. */
static int upcase1(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
static char secbuf[256];
int load_file(char *file, char *buf, int cap)
{
#ifdef TJ_HOST
    FILE *f;
    int n;
    f = fopen(file, "rb");
    if (!f) return -1;
    n = (int)fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;
    return n;
#else
    char name10[10];
    int drv, old, ent, rec, left, len, i, c;
    drv = __cc_peek(K_CURDRV_TJ) == 1 ? 1 : 0;
    if (file[0] && upcase1(file[1] & 255) == 'D' &&
        file[2] >= '0' && file[2] <= '9' &&
        file[3] == ':') {
        if (upcase1(file[0] & 255) == 'F' &&
            file[2] == '0')
            drv = 0;
        else if (upcase1(file[0] & 255) == 'R' &&
                 file[2] == '0')
            drv = 1;
        else
            return -1;
        file += 4;
    }
    if (file[0] == '/') file++;
    i = 0;
    while (file[i]) {
        c = file[i] & 255;
        if (i >= 10 || c <= 32 || c == '/' || c == ':')
            return -1;
        name10[i] = upcase1(c);
        i++;
    }
    if (i == 0) return -1;
    while (i < 10) name10[i++] = ' ';
    old = __cc_peek(K_CURDRV_TJ);
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF_TJ + i, name10[i] & 255);
    __cc_poke(K_CURDRV_TJ, drv);
    ent = 0;
    if (__cc_fs_begin() == 0)
        ent = __cc_fs_find();
    __cc_poke(K_CURDRV_TJ, old);
    if (ent == 0) return -1;
    rec = __cc_peek16(ent + 10);
    left = __cc_peek16(ent + 12);
    len = 0;
    while (left > 0 && len < cap - 1) {
        int n;
        if (__cc_blk_read(drv, rec, secbuf) != 0)
            break;
        rec++;
        n = left > 256 ? 256 : left;
        if (n > cap - 1 - len) n = cap - 1 - len;
        for (i = 0; i < n; i++) {
            buf[len] = secbuf[i];
            len++;
        }
        left -= n;
    }
    buf[len] = 0;
    return len;
#endif
}
int include_depth;
static char evalbuf[1024];
int tj_include_eval(char *s, int is_eval, int base)
{
    int st[6];
    char ss[32];
    char *oldsrc;
    int n;
    if (include_depth > 0) {
        seterr("nested include/eval not supported");
        vsp = base;
        push_nothing();
        return 1;
    }
    if (is_eval) {
        s_copy(evalbuf, s, 1024);
        include_depth++;
        oldsrc = src;
        state_save(st, ss);
        lex_init(evalbuf);
        parse_block(1);
        {
            int t, a, b;
            t = vst[vsp - 1]; a = vsa[vsp - 1];
            b = vsb[vsp - 1];
            state_restore(oldsrc, st, ss);
            include_depth--;
            vsp = base;
            push_val(t, a, b);
        }
        return 1;
    }
    n = load_file(s, incbuf, 1024);
    if (n < 0) {
        seterr2("include: cannot open ", s);
        vsp = base;
        push_nothing();
        return 1;
    }
    include_depth++;
    oldsrc = src;
    state_save(st, ss);
    lex_init(incbuf);
    parse_block(1);
    {
        int t, a, b;
        t = vst[vsp - 1]; a = vsa[vsp - 1];
        b = vsb[vsp - 1];
        state_restore(oldsrc, st, ss);
        include_depth--;
        vsp = base;
        push_val(t, a, b);
    }
    return 1;
}
