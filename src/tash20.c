/* tash20.c - TASH external execution.
   A command that is neither a function nor a
   builtin is run through PATHRUN -x (PATH /
   LIBPATH search, #! dispatch, flat binaries at
   their recorded origin, flat-wrapped, TOSR and
   RREL images: spec 3.7.4/3.7.5/3.7.8) and TASH
   resumes afterwards, like TISH.  TASH itself
   lives at 0x4000 with its overlay seat at
   0xC000, so the whole 0x4000-0xDFFF span (plus
   the 0xE000-0xE0FF work-buffer tail) is
   snapshotted to the EMM snapshot area reserved
   at startup (12 pages after the overlay cache
   in the one "TAOV" extent) and restored by the
   trampoline in
   src/tashexec.z80; PATHRUN is staged in the
   extent and copied to 0x4000 by the trampoline.
   Without EMM (no extent) external commands are
   refused with 126 and TASH runs as before.
   The child's stdin/stdout are the console: under
   capture (pipe non-final stage, command
   substitution), input feeding or redirection
   the command is refused with 126 instead of
   silently losing the wiring (documented empty
   cell in docs/lang-tash.md).  A name PATHRUN
   cannot find prints its "NO EXEC NAME" and
   returns 127; no second message here. */
#include "tash.h"
int __ovl_big_put(int lo, int hi, int v);
int __ta_exec_run(int base_lo, int base_hi,
                  int pr_size);
int __argbuf(void);
#define K_CURDRV 0xE904
#define DIRBUF 0xE500

/* refusal messages go straight to the console,
   bypassing capture: they are stderr in spirit,
   and under $(...) they must not pollute the
   captured value. */
static void err_s(char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        if (s[i] == '\n')
            __cc_conout('\r');
        __cc_conout(s[i] & 255);
        i++;
    }
}

/* Locate PATHRUN in the root directory of the
   current drive, then the FD root, by scanning
   the directory blocks directly (FD records
   32.., RAMDISK blocks 0..; 16-byte entries,
   name space-padded to 10, +10 start record,
   +12 size, +14 load address: fs_core.inc).
   The FS services are deliberately not used:
   on a ver.1 volume fs_begin loads the FS2MOD
   module at 0xD000, which overwrites TASH's
   work buffers and, in a deep script call
   chain, live stack frames below 0xE000
   (measured on xmil: . HELLO.SH external exec
   garbled the script).  Root entries of a
   ver.1 volume live in the same blocks, so the
   scan sees them.  On success returns the
   drive and fills *rec/*size; the recorded
   load address must be 0x4000 and the size at
   most 4KB (the staging slot in the extent).
   -1 if absent or unusable. */
static int find_pathrun(int *rec, int *size)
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
    cur = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    tries[0] = cur;
    tries[1] = 0;
    for (t = 0; t < 2; t++) {
        drv = tries[t];
        if (t == 1 && drv == cur)
            break;
        base = drv ? 0 : 32;
        if (__cc_blk_read(drv, base,
                          (char *)DIRBUF) != 0)
            continue;
        if (__cc_peek(DIRBUF) != 'T' ||
            __cc_peek(DIRBUF + 1) != 'O' ||
            __cc_peek(DIRBUF + 2) != 'S' ||
            __cc_peek(DIRBUF + 3) != 'D')
            continue;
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
                for (i = 0; i < 10; i++)
                    if (__cc_peek(ent + i) !=
                        (name[i] & 255))
                        break;
                if (i < 10)
                    continue;
                if (__cc_peek16(ent + 14) != 0x4000)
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

int exec_external(int argc, char **argv)
{
    int i;
    int total;
    int drv;
    int rec;
    int size;
    int nsec;
    int s;
    int j;
    int n;
    int argbuf;
    int dst;
    unsigned int blo;
    unsigned int lo;
    int hi;
    int cur;
    if (capon || inon) {
        err_s("TASH: ");
        err_s(argv[0]);
        err_s(": external command cannot run "
              "with capture/redirection\n");
        return 126;
    }
    if (!ta_exec_ok) {
        err_s("TASH: ");
        err_s(argv[0]);
        err_s(": external exec needs EMM\n");
        return 126;
    }
    /* ARGBUF (82 convention): argc byte, argv
       pointers, strings from +17, exit code at
       +63, so at most 8 tokens and 46 string
       bytes including NULs.  Tokens are copied
       whole: an argument containing a space
       stays one token. */
    total = 3; /* "-x" plus NUL */
    for (i = 0; i < argc; i++)
        total += s_len(argv[i]) + 1;
    if (argc + 1 > 8 || total > 46) {
        err_s("TASH: ");
        err_s(argv[0]);
        err_s(": command line too long for "
              "external exec\n");
        return 126;
    }
    cur = __cc_peek(K_CURDRV);
    drv = find_pathrun(&rec, &size);
    if (drv < 0) {
        err_s("TASH: PATHRUN not found\n");
        return 126;
    }
    /* stage PATHRUN at extent+0xA000, sector by
       sector through DIRBUF (0xE500, the kernel
       directory-sector buffer, dead once the
       entry above is extracted).  Not cat_buf:
       that work buffer at 0xDA00 sits in the
       stack's growth path, and in a deep script
       call chain the stack reaches it, so sector
       reads there overwrote live frames (argc
       and argv zeroed; measured on xmil with
       . HELLO.SH). */
    blo = (ta_exec_base[0] & 255) |
        ((ta_exec_base[1] & 255) << 8);
    lo = blo + 0xA000;
    hi = (ta_exec_base[2] & 255) + (lo < blo ? 1 : 0);
    nsec = (size + 255) >> 8;
    for (s = 0; s < nsec; s++) {
        if (__cc_blk_read(drv, rec + s,
                          (char *)DIRBUF) != 0) {
            err_s("TASH: PATHRUN read error\n");
            return 126;
        }
        n = size - s * 256;
        if (n > 256)
            n = 256;
        for (j = 0; j < n; j++) {
            __ovl_big_put((int)lo, hi,
                          __cc_peek(DIRBUF + j) & 255);
            lo++;
            if (lo == 0)
                hi++;
        }
    }
    /* build ARGBUF: "-x" NAME ARGS... */
    argbuf = __argbuf();
    for (i = 0; i < 64; i++)
        __cc_poke(argbuf + i, 0);
    __cc_poke(argbuf, argc + 1);
    dst = argbuf + 17;
    for (i = -1; i < argc; i++) {
        char *tok;
        tok = i < 0 ? "-x" : argv[i];
        __cc_poke16(argbuf + 1 + (i + 1) * 2, dst);
        j = 0;
        while (tok[j]) {
            __cc_poke(dst, tok[j] & 255);
            dst++;
            j++;
        }
        __cc_poke(dst, 0);
        dst++;
    }
    __ta_exec_run((int)blo, ta_exec_base[2] & 255,
                  size);
    /* the child may have selected another drive;
       TASH resumes on the drive it left */
    __cc_poke(K_CURDRV, cur);
    return __cc_peek(argbuf + 63) & 255;
}
