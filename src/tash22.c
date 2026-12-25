/* tash22.c - TASH B27 pathname expansion
   (glob) and external-command lookup for
   command -v/type.  Split from tash19.c:
   fs2spec plus the scan code exceeded the
   CC relocation limit in one TU. */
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
#endif

/* ---- B27: pathname expansion (glob) and
   external-command lookup for command -v/type.
   Glob enumerates one directory: the cwd (or
   the FD0:/RD0: drive's cwd), or the directory
   part of the pattern on an FS2 volume through
   FS2_ENUM; ver.0/legacy volumes enumerate the
   root only.  Matches are appended to fields[]
   in sorted order; no match returns 0 and the
   caller keeps the literal word (POSIX).  A
   leading dot in a name needs a leading dot in
   the pattern; "." and ".." never match. */
/* State is passed on the stack, not in TU
   statics: pattern_match is a cross-overlay
   call and overlay statics are not restored
   when this group reloads. */
void ta_glob_add(char *name, char *dir,
                     char *pat, char *pre,
                     int start, int *count)
{
    char field[FIELDSZ];
    int i;
    int pos;
    if (name[0] == '.' && pat[0] != '.')
        return;
    if (s_eq(name, ".") || s_eq(name, ".."))
        return;
    if (!pattern_match(pat, name))
        return;
    field[0] = 0;
    s_ncpy(field, pre, FIELDSZ);
    {
        int l;
        l = s_len(field);
        s_ncpy(field + l, dir, FIELDSZ - l);
        l = s_len(field);
        if (l && field[l - 1] != ':' &&
            field[l - 1] != '/' &&
            l < FIELDSZ - 1) {
            field[l] = '/';
            field[l + 1] = 0;
            l++;
        }
        s_ncpy(field + l, name, FIELDSZ - l);
    }
    if (nfields >= MAXFIELD)
        return;
    /* insertion sort into the added range */
    pos = nfields;
    for (i = start; i < nfields; i++) {
        if (s_eq(fields[i], field))
            return;
        if (s_cmp(field, fields[i]) < 0) {
            pos = i;
            break;
        }
    }
    for (i = nfields; i > pos; i--)
        s_cpy(fields[i], fields[i - 1]);
    s_cpy(fields[pos], field);
    nfields++;
    (*count)++;
}
static int glob_parse(char *pat, int *drv,
                      char *dir, char *fpat,
                      char *pre)
{
    int i;
    int slash;
    pre[0] = 0;
    *drv = -1;
    if (pat[0] && upcase(pat[1] & 255) == 'D' &&
        pat[2] == '0' && pat[3] == ':' &&
        (upcase(pat[0] & 255) == 'F' ||
         upcase(pat[0] & 255) == 'R')) {
        *drv = upcase(pat[0] & 255) == 'R' ? 1 : 0;
        for (i = 0; i < 4; i++)
            pre[i] = pat[i];
        pre[4] = 0;
        pat += 4;
    }
    slash = -1;
    for (i = 0; pat[i]; i++)
        if (pat[i] == '/')
            slash = i;
    if (slash >= 0) {
        if (slash > 63)
            return -1;
        for (i = 0; i < slash; i++)
            dir[i] = pat[i];
        dir[slash] = 0;
        if (slash == 0)
            s_cpy(dir, "/");
        pat += slash + 1;
    } else
        dir[0] = 0;
    s_ncpy(fpat, pat, 36);
    for (i = 0; fpat[i]; i++)
        if (fpat[i] == '*' ||
            fpat[i] == '?' ||
            fpat[i] == '[')
            return 0;
    return -1;
}
#ifdef TASH_HOST
#include <dirent.h>
#include <unistd.h>
#include <stdlib.h>
int ta_glob(char *pat)
{
    int drv;
    int start;
    int count;
    char *dir;
    char *fpat;
    char *pre;
    DIR *d;
    dir = glob_dir_b;
    fpat = glob_pat_b;
    pre = glob_pre_b;
    struct dirent *de;
    if (glob_parse(pat, &drv, dir, fpat, pre) < 0)
        return 0;
    start = nfields;
    count = 0;
    d = opendir(dir[0] ? dir : ".");
    if (!d)
        return 0;
    while ((de = readdir(d)) != NULL)
        ta_glob_add(de->d_name, dir, fpat, pre,
                 start, &count);
    closedir(d);
    return count;
}
int ta_ext_lookup(char *name, char *out, int cap)
{
    char *path;
    char cand[128];
    int i;
    if (access(name, X_OK) == 0) {
        s_ncpy(out, name, cap);
        return 1;
    }
    path = getenv("PATH");
    if (!path)
        return 0;
    i = 0;
    while (path[i]) {
        int j;
        j = 0;
        while (path[i] && path[i] != ':' &&
               j < 90) {
            cand[j] = path[i];
            j++;
            i++;
        }
        if (path[i] == ':')
            i++;
        cand[j] = 0;
        if (j && cand[j - 1] != '/') {
            cand[j] = '/';
            j++;
            cand[j] = 0;
        }
        s_ncpy(cand + j, name, 128 - j);
        if (access(cand, X_OK) == 0) {
            s_ncpy(out, cand, cap);
            return 1;
        }
    }
    return 0;
}
#else
#define DIRBUF 0xE500
static int tdir_walk(int drv, int head, char *want,
                     char *dir, char *fpat,
                     char *pre, int start,
                     int *count);
static int tdir_resolve_comp(int drv, int head,
                             int root, char *comp)
{
    if (!comp[0] || s_eq(comp, "."))
        return head;
    if (s_eq(comp, "..")) {
        if (__cc_blk_read(drv, head,
                          (char *)0xE500) != 0)
            return -1;
        if (__cc_peek16(0xE500 + 10) != 0)
            return -1;
        head = __cc_peek16(0xE500 + 8);
        return head == 0 ? root : head;
    }
    return tdir_walk(drv, head, comp, NULL, NULL,
                     NULL, 0, NULL);
}
/* FS2 directory walk by hand (spec 3.7.2
   TDIR chains), deliberately not FS2_ENUM:
   the utility module loads at 0xD000 and
   overwrites TASH's work buffers and deep
   stack frames (measured on xmil: glob
   crashed at the first *.SH).  Sector reads
   into the kernel DIRBUF touch neither. */
static int tdir_root_head(int drv)
{
    if (__cc_blk_read(drv, drv ? 9 : 41,
                      (char *)DIRBUF) != 0)
        return -1;
    if (__cc_peek(DIRBUF) != 'T' ||
        __cc_peek(DIRBUF + 1) != 'O' ||
        __cc_peek(DIRBUF + 2) != 'S' ||
        __cc_peek(DIRBUF + 3) != '1')
        return -1;
    if (__cc_peek16(DIRBUF + 14) != 0)
        return -1;
    return __cc_peek16(DIRBUF + 12);
}
static int tdir_entry_name(int ent, char *name)
{
    int len;
    int i;
    len = 16;
    while (len > 0 &&
           (__cc_peek(ent + len - 1) == ' ' ||
            __cc_peek(ent + len - 1) == 0))
        len--;
    for (i = 0; i < len; i++)
        name[i] = __cc_peek(ent + i);
    name[len] = 0;
    return len;
}
/* Walk the TDIR chain at head.  With want set,
   return the start block of the named
   subdirectory (or -1); otherwise glob-add
   every entry and return 0. */
static int tdir_walk(int drv, int head, char *want,
                     char *dir, char *fpat,
                     char *pre, int start,
                     int *count)
{
    int blk;
    int guard;
    blk = head;
    guard = 128;
    while (blk > 0 && guard > 0) {
        int i;
        guard--;
        if (__cc_blk_read(drv, blk,
                          (char *)DIRBUF) != 0)
            return -1;
        if (__cc_peek(DIRBUF) != 'T' ||
            __cc_peek(DIRBUF + 1) != 'D' ||
            __cc_peek(DIRBUF + 2) != 'I' ||
            __cc_peek(DIRBUF + 3) != 'R')
            return -1;
        for (i = 0; i < 7; i++) {
            int ent;
            char name[18];
            ent = DIRBUF + 32 + i * 32;
            if (__cc_peek(ent) == 0)
                continue;
            if (!tdir_entry_name(ent, name))
                continue;
            if (want) {
                if (s_eq(name, want) &&
                    (__cc_peek(ent + 16) & 1)) {
                    if (__cc_peek16(ent + 22) != 0)
                        return -1;
                    return __cc_peek16(ent + 20);
                }
            } else
                ta_glob_add(name, dir, fpat, pre,
                            start, count);
        }
        if (__cc_peek16(DIRBUF + 6) != 0)
            return -1;
        blk = __cc_peek16(DIRBUF + 4);
    }
    return want ? -1 : 0;
}
int ta_glob(char *pat)
{
    int drv;
    int fs2;
    int start;
    int count;
    char *dir;
    char *fpat;
    char *pre;
    dir = glob_dir_b;
    fpat = glob_pat_b;
    pre = glob_pre_b;
    if (glob_parse(pat, &drv, dir, fpat, pre) < 0)
        return 0;
    if (drv < 0)
        drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    start = nfields;
    count = 0;
    fs2 = fs2spec_is_fs2(drv, secbuf);
    if (fs2 < 0)
        return 0;
    if (!fs2) {
        if (dir[0] && !s_eq(dir, "/"))
            return 0;
        ta_root_scan(drv, NULL, dir, fpat, pre,
                  start, &count);
        return count;
    }
    {
        int head;
        int root;
        char *p;
        root = tdir_root_head(drv);
        if (root < 0)
            return 0;
        if (!dir[0] || dir[0] != '/') {
            int cwd;
            cwd = f2s_svc(1, 0, drv);
            head = cwd ? __cc_peek16(cwd) : 0;
            if (head == 0)
                head = root;
        } else
            head = root;
        p = dir;
        if (*p == '/')
            p++;
        while (*p) {
            char *comp;
            comp = p;
            while (*p && *p != '/')
                p++;
            if (*p == '/') {
                *p = 0;
                p++;
                /* slash restored below before
                   glob_add uses dir */
                head = tdir_resolve_comp(
                    drv, head, root, comp);
                p[-1] = '/';
                if (head < 0)
                    return 0;
                continue;
            }
            head = tdir_resolve_comp(drv, head,
                                     root, comp);
            if (head < 0)
                return 0;
        }
        tdir_walk(drv, head, NULL, dir, fpat,
                  pre, start, &count);
        return count;
    }
}
#endif
