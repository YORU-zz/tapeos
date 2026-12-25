/* fs2spec.h - common file-specification loader for
 * the CC-built tiny languages and TASH (B14,
 * 2026-12-25).  Include once, from the TU that
 * owns the script/file loader; everything is
 * static so no link change is needed.
 *
 * Contract (docs/file-specification.md): an
 * optional FD0:/RD0: descriptor, hierarchical
 * paths with components of up to 16 chars and a
 * total of up to 127 chars, '/' the only
 * separator, explicit refusal past every limit.
 * On an FS2 volume the path resolves through
 * the common FSMOD services (FS2_PATH / ALLOC /
 * COMMIT, spec 3.7.2, ENV cwd spec 3.7.4); on a
 * ver.0 / legacy volume only a root name of
 * 1..10 chars works, exactly as the loaders this
 * replaces behaved.  RD1:, HD0:, LO0:, SG0:,
 * /DEV/* and dd-mmap segment descriptors are
 * refused explicitly (empty cells: the sector
 * layer here is the FD/RD pair, __cc_blk_read).
 *
 * Why trampolines: the FS2/ENV/MINFO helpers
 * live in src/ccfs2.z80, linked only into CC
 * and CPP; linking it into every tiny language
 * would grow each resident image and every
 * self-build kit list.  Instead a tiny machine
 * code stub is built in a static buffer and
 * called through a function pointer (the SDBG
 * precedent, src/sdbg.c).  IX/IY are preserved
 * around every service call because the C frame
 * lives in IX.  Stub shapes:
 *   svc:  push ix; push iy; rst 08h; db SVC;
 *         pop iy; pop ix; jr c,err; ld hl,0; ret;
 *         err: or a; jr nz,fail; ld hl,1; ret;
 *         fail: ld hl,-1; ret
 *         (0 ok, 1 absent for FS2_PATH, -1 error)
 *   env:  ld b,drv; ld a,4; push ix; push iy;
 *         rst 08h; db 5Fh; pop iy; pop ix;
 *         jr c,fail; ret   (hl = cwd cell ptr)
 *         fail: ld hl,0; ret
 *   minfo: ld hl,buf; ld a,drv; push ix; push iy;
 *         call 0E45Dh; pop iy; pop ix; jr c,fail;
 *         ld hl,0; ret; fail: ld hl,-1; ret
 * The including TU must declare the __cc_*
 * helpers it already declares (__cc_peek,
 * __cc_poke, __cc_peek16, __cc_poke16,
 * __cc_fs_begin, __cc_fs_find, __cc_blk_read;
 * __cc_fs_alloc/__cc_fs_commit/__cc_blk_write
 * for fs2spec_write).  ASCII only. */
#ifndef FS2SPEC_H
#define FS2SPEC_H

int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_poke16(int addr, int val);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_blk_read(int drv, int rec, char *buf);
int __cc_blk_write(int drv, int rec, char *buf);
int __cc_fs_alloc(int flags, int *out);
int __cc_fs_commit(void);

#define F2S_NAMEBUF 0xE358
#define F2S_CURDRV 0xE904
#define F2S_FWLEN 0xE909
#define F2S_FWSEC 0xE90B
#define F2S_FWLOAD 0xE920
#define F2S_PB 0xE9C0

/* Trampoline templates, patched in place (the
 * image is writable RAM).  Byte shapes are in
 * the header comment. */
static char f2s_svc_t[] = {
    0xDD, 0xE5, 0xFD, 0xE5, 0xCF, 0,
    0xFD, 0xE1, 0xDD, 0xE1, 0x38, 4,
    0x21, 0, 0, 0xC9, 0xB7, 0x20, 4,
    0x21, 1, 0, 0xC9, 0x21, 0xFF, 0xFF, 0xC9
};
static char f2s_env_t[] = {
    0x06, 0, 0x3E, 4, 0xDD, 0xE5, 0xFD, 0xE5,
    0xCF, 0x5F, 0xFD, 0xE1, 0xDD, 0xE1,
    0x38, 1, 0xC9, 0x21, 0, 0, 0xC9
};
static char f2s_minfo_t[] = {
    0x21, 0, 0, 0x3E, 0, 0xDD, 0xE5, 0xFD, 0xE5,
    0xCD, 0x5D, 0xE4, 0xFD, 0xE1, 0xDD, 0xE1,
    0x38, 4, 0x21, 0, 0, 0xC9,
    0x21, 0xFF, 0xFF, 0xC9
};

static int f2s_up(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}

/* FS2/ENV service call through the trampoline.
 * kind 0: plain service (svc = RST number);
 * kind 1: ENV cwd for drv (svc ignored).
 * Returns the stub's HL. */
static int f2s_svc(int kind, int svc, int drv)
{
    int (*fp)();
    if (kind == 1) {
        f2s_env_t[1] = drv;
        fp = (int (*)())((int)f2s_env_t);
    } else {
        f2s_svc_t[5] = svc;
        fp = (int (*)())((int)f2s_svc_t);
    }
    return fp();
}

/* MINFO descriptor sector into buf (256 bytes).
 * 0 / -1. */
static int f2s_minfo(int drv, char *buf)
{
    int (*fp)();
    f2s_minfo_t[1] = (int)buf & 255;
    f2s_minfo_t[2] = ((int)buf >> 8) & 255;
    f2s_minfo_t[4] = drv;
    fp = (int (*)())((int)f2s_minfo_t);
    return fp();
}

/* Validate a file specification and pick the
 * drive.  *drv in: default, out: chosen.
 * Returns the offset of the path part, or -1.
 * Same rules as toscold.c spec_parse. */
static int fs2spec_parse(char *name, int *drv)
{
    int i;
    int off;
    int comp;
    int c;
    i = 0;
    while (name[i])
        i++;
    if (i == 0 || i > 127)
        return -1;
    off = 0;
    if (name[0] && f2s_up(name[1] & 255) == 'D' &&
        name[2] >= '0' && name[2] <= '9' &&
        name[3] == ':') {
        if (f2s_up(name[0] & 255) == 'F' &&
            name[2] == '0')
            *drv = 0;
        else if (f2s_up(name[0] & 255) == 'R' &&
                 name[2] == '0')
            *drv = 1;
        else
            return -1;
        off = 4;
    }
    i = off;
    if (name[i] == '/')
        i++;
    if (!name[i])
        return -1;
    comp = 0;
    while (name[i]) {
        c = name[i] & 255;
        if (c == '/') {
            if (comp == 0)
                return -1;
            comp = 0;
            i++;
            if (!name[i])
                return -1;
            continue;
        }
        if (c <= 32 || c == 127 || c == '\\' ||
            c == ':' || c == '*' || c == '?')
            return -1;
        comp++;
        if (comp > 16)
            return -1;
        i++;
    }
    if (comp == 0)
        return -1;
    i--;
    while (i > off && name[i] != '/')
        i--;
    if (name[i] == '/')
        i++;
    if (name[i] == '.' &&
        (name[i + 1] == 0 ||
         (name[i + 1] == '.' && name[i + 2] == 0)))
        return -1;
    return off;
}

/* Root name into name10 (space padded) for the
 * legacy interface.  *drv in/out as above.
 * 0 / -1.  Case is preserved, as the loaders
 * this replaces did (the kernel folds). */
static int f2s_root_name(char *name, char *name10)
{
    int i;
    if (name[0] == '/')
        name++;
    i = 0;
    while (name[i]) {
        if (i >= 10 || name[i] == '/')
            return -1;
        name10[i] = name[i];
        i++;
    }
    if (i == 0)
        return -1;
    while (i < 10)
        name10[i++] = ' ';
    return 0;
}

static int f2s_cur_drive(void)
{
    int d;
    d = __cc_peek(F2S_CURDRV);
    return d == 1 ? 1 : 0;
}

/* MINFO claim test: 1 = FS2, 0 = ver.0/legacy,
 * -1 = unreadable.  secbuf must hold 256. */
static int fs2spec_is_fs2(int drv, char *secbuf)
{
    int i;
    for (i = 0; i < 16; i++) {
        if (f2s_minfo(drv, secbuf) == 0 &&
            secbuf[0] == 'T' && secbuf[1] == 'O' &&
            secbuf[2] == 'S' && secbuf[3] == 'D')
            return secbuf[4] == 3 &&
                (secbuf[14] & 2) != 0;
    }
    return -1;
}

static void f2s_pb_clear(void)
{
    int i;
    for (i = 0; i < 64; i++)
        __cc_poke(F2S_PB + i, 0);
}

/* Seed FSMPB for FS2_PATH on drv with that
 * drive's ENV cwd and resolve name.
 * 0 exists / 1 absent / -1 error. */
static int fs2spec_pb_path(char *name, int drv)
{
    int cwd;
    int i;
    f2s_pb_clear();
    __cc_poke(F2S_PB, drv);
    cwd = f2s_svc(1, 0, drv);
    if (cwd != 0)
        for (i = 0; i < 4; i++)
            __cc_poke(F2S_PB + 18 + i,
                      __cc_peek(cwd + i));
    __cc_poke16(F2S_PB + 36, (int)name);
    return f2s_svc(0, 0x59, drv);
}

#ifndef FS2SPEC_NO_LOAD
/* Read a whole file into buf (cap includes the
 * NUL): length, or -1.  Truncates at cap-1
 * exactly as the old loaders did. */
static int fs2spec_load(char *file, char *buf,
                        int cap, char *secbuf)
{
    char name10[10];
    int drv;
    int old;
    int ent;
    int rec;
    int left;
    int len;
    int i;
    int r;
    int off;
    drv = f2s_cur_drive();
    off = fs2spec_parse(file, &drv);
    if (off < 0)
        return -1;
    r = fs2spec_is_fs2(drv, secbuf);
    if (r < 0)
        return -1;
    if (r) {
        if (fs2spec_pb_path(file, drv) != 0)
            return -1;
        if (__cc_peek(F2S_PB + 1) & 2)
            return -1;          /* directory */
        if (__cc_peek16(F2S_PB + 28) != 0)
            return -1;          /* size past 64K */
        drv = __cc_peek(F2S_PB);
        if (drv > 1)
            return -1;
        rec = __cc_peek16(F2S_PB + 22);
        left = __cc_peek16(F2S_PB + 26);
    } else {
        if (f2s_root_name(file + off, name10) != 0)
            return -1;
        old = __cc_peek(F2S_CURDRV);
        for (i = 0; i < 10; i++)
            __cc_poke(F2S_NAMEBUF + i,
                      name10[i] & 255);
        __cc_poke(F2S_CURDRV, drv);
        ent = 0;
        if (__cc_fs_begin() == 0)
            ent = __cc_fs_find();
        __cc_poke(F2S_CURDRV, old);
        if (ent == 0)
            return -1;
        rec = __cc_peek16(ent + 10);
        left = __cc_peek16(ent + 12);
    }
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

#endif /* FS2SPEC_NO_LOAD */

#ifdef FS2SPEC_WRITE
/* Write len bytes of data to file, replacing
 * it (no-reuse on FS2, legacy ALLOC/COMMIT on
 * ver.0).  0 / -1.  len must fit one extent
 * reservation the volume can grant; callers
 * here write at most a few hundred bytes. */
static int fs2spec_write(char *file, char *data,
                         int len, char *secbuf)
{
    char name10[10];
    char name16[16];
    int parent[2];
    int drv;
    int old;
    int out[2];
    int rec;
    int reserved;
    int pos;
    int i;
    int r;
    int fs2;
    int off;
    drv = f2s_cur_drive();
    off = fs2spec_parse(file, &drv);
    if (off < 0)
        return -1;
    r = fs2spec_is_fs2(drv, secbuf);
    if (r < 0)
        return -1;
    fs2 = r;
    if (fs2) {
        r = fs2spec_pb_path(file, drv);
        if (r < 0)
            return -1;
        if (r == 0 && (__cc_peek(F2S_PB + 1) & 2))
            return -1;          /* directory */
        for (i = 0; i < 16; i++)
            name16[i] = __cc_peek(F2S_PB + 2 + i);
        parent[0] = __cc_peek16(F2S_PB + 18);
        parent[1] = __cc_peek16(F2S_PB + 20);
        f2s_pb_clear();
        __cc_poke(F2S_PB, drv);
        __cc_poke(F2S_PB + 1, 3);
        for (i = 0; i < 16; i++)
            __cc_poke(F2S_PB + 2 + i,
                      name16[i] & 255);
        __cc_poke16(F2S_PB + 18, parent[0]);
        __cc_poke16(F2S_PB + 20, parent[1]);
        if (f2s_svc(0, 0x54, drv) != 0)
            return -1;          /* FS2_ALLOC */
        rec = __cc_peek16(F2S_PB + 22);
        reserved = __cc_peek16(F2S_PB + 27);
    } else {
        if (f2s_root_name(file + off, name10) != 0)
            return -1;
        old = __cc_peek(F2S_CURDRV);
        for (i = 0; i < 10; i++)
            __cc_poke(F2S_NAMEBUF + i,
                      name10[i] & 255);
        __cc_poke(F2S_CURDRV, drv);
        __cc_fs_begin();
        __cc_fs_find();
        for (i = 0; i < 10; i++)
            __cc_poke(F2S_NAMEBUF + i,
                      name10[i] & 255);
        __cc_poke16(F2S_FWSEC, 0);
        __cc_poke16(F2S_FWLOAD, 0);
        out[0] = 0;
        out[1] = 0;
        if (__cc_fs_alloc(0, out) != 0) {
            __cc_poke(F2S_CURDRV, old);
            return -1;
        }
        __cc_poke(F2S_CURDRV, old);
        rec = out[0];
        reserved = out[1];
    }
    if (len > reserved * 256)
        return -1;
    pos = 0;
    while (pos < len) {
        int n;
        n = len - pos > 256 ? 256 : len - pos;
        for (i = 0; i < 256; i++)
            secbuf[i] = i < n ? data[pos + i] : 0;
        if (__cc_blk_write(drv, rec, secbuf) != 0)
            return -1;
        rec++;
        pos += n;
    }
    if (fs2) {
        for (i = 0; i < 16; i++)
            __cc_poke(F2S_PB + 2 + i,
                      name16[i] & 255);
        __cc_poke16(F2S_PB + 26, len);
        __cc_poke16(F2S_PB + 28, 0);
        __cc_poke16(F2S_PB + 30, 0);
        if (f2s_svc(0, 0x55, drv) != 0)
            return -1;          /* FS2_COMMIT */
        return 0;
    }
    old = __cc_peek(F2S_CURDRV);
    for (i = 0; i < 10; i++)
        __cc_poke(F2S_NAMEBUF + i, name10[i] & 255);
    __cc_poke(F2S_CURDRV, drv);
    __cc_poke16(F2S_FWLEN, len);
    __cc_poke16(F2S_FWLOAD, 0);
    r = __cc_fs_commit();
    __cc_poke(F2S_CURDRV, old);
    return r != 0 ? -1 : 0;
}

#endif /* FS2SPEC_WRITE */

#endif
