/* cfiler.c - CFILER: C implementation of the
 * FILER file manager (docs/programs/cfiler.md),
 * coexisting with the TSCM script FILER.SCM,
 * which stays for its hackability.  Key operation,
 * drive toggle and hierarchy handling match
 * FILER.SCM: hjkl move, n/p page, Enter enters a
 * directory or runs the selected program and
 * comes back, v views (MDV, else CAT), e edits
 * (TVI, else KSCED, else SCED), c copies, r
 * renames, d deletes with confirmation, u
 * toggles FD0:/RD0:, BS goes to the parent, q
 * quits.  Child programs run through the
 * returning-exec library (src/rexec.h): the piece
 * whose absence kept the C version waiting.
 *
 * Usage (82 argument convention):
 *   CFILER [-V] [-l] [FD0:|RD0:] [PATH]
 * -V prints the banner only.  -l lists PATH (the
 * root by default) one name per line, directories
 * with a trailing '/', and exits without
 * interactive input; stdout is the listing data
 * only.  Without -l the interactive filer starts
 * at the given drive/path.  Exit 0 ok, 1 list
 * failure, 2 usage. */
#include "cfiler.h"
#include "rexec.h"
#include "string.h"

int __cc_conout(int c);
int __cc_keyin(void);
void __exit(int code);
int __inkey(void);
int __cc_getlin(char *buf, int max);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);

#define K_CURDRV 0xE904

static int dv;
static char cp[2][CF_PATHMAX];
static int cu;
static int pg;
static int nc;
static int pp;
static char ms[48];
static char pathbuf[CF_PATHMAX + 24];
static char argbuf2[CF_PATHMAX + 24];
static char inbuf[CF_PATHMAX];
static char srcbuf[CF_PATHMAX + 24];
static char tvibuf[CF_PATHMAX + 24];

static void out_c(int c)
{
    __cc_conout(c & 255);
}

static void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++)
        out_c(s[i]);
}

static void out_nl(void)
{
    out_c('\r');
    out_c('\n');
}

static void out_num(int v)
{
    char tmp[8];
    int n;
    n = 0;
    if (v == 0)
        tmp[n++] = '0';
    while (v > 0) {
        tmp[n++] = '0' + v % 10;
        v = v / 10;
    }
    while (n > 0)
        out_c(tmp[--n]);
}

static void set_ms(char *s)
{
    int i;
    i = 0;
    while (s[i] && i < 47) {
        ms[i] = s[i];
        i++;
    }
    ms[i] = 0;
}

static void width(void)
{
    /* page rows follow the font cell height (B23):
     * header + rows + footer(3) fit the screen, so
     * 18/9/5 rows at 25/16/12 screen rows */
    nc = rx_cols() == 80 ? 4 : 3;
    pp = nc * (rx_rows() - 7);
    pg = pp > 0 ? cu / pp : 0;
}

static void clamp(void)
{
    if (cu >= cf_nn)
        cu = cf_nn > 0 ? cf_nn - 1 : 0;
    if (cu < 0)
        cu = 0;
    pg = pp > 0 ? cu / pp : 0;
}

static void reload(void)
{
    if (cf_list(dv, cp[dv]) != 0) {
        cf_nn = 0;
        set_ms("read NG");
    }
    clamp();
}

/* absolute path of entry name in the current
 * directory, into pathbuf */
static char *join_cur(char *name)
{
    if (cp[dv][0] == '/' && cp[dv][1] == 0) {
        strcpy(pathbuf, "/");
        strcat(pathbuf, name);
    } else {
        strcpy(pathbuf, cp[dv]);
        strcat(pathbuf, "/");
        strcat(pathbuf, name);
    }
    return pathbuf;
}

static void cell(int i)
{
    char *s;
    int w;
    int len;
    int j;
    s = cf_names[i];
    w = cf_isdir[i] ? 9 : 10;
    len = strlen(s);
    if (len > w)
        len = w;
    out_c(i == cu ? '[' : ' ');
    for (j = 0; j < len; j++)
        out_c(s[j]);
    if (cf_isdir[i])
        out_c('/');
    for (j = len + (cf_isdir[i] ? 1 : 0); j < 10;
         j++)
        out_c(' ');
    out_c(i == cu ? ']' : ' ');
}

static void draw(void)
{
    int i;
    int pages;
    width();
    clamp();
    rx_clrscr();
    out_s("CFILER ");
    out_s(dv ? "RD0:" : "FD0:");
    out_s(cp[dv]);
    out_s("  ");
    out_num(cf_nn);
    out_s(" files p");
    out_num(pg + 1);
    out_c('/');
    pages = cf_nn == 0 ? 1 :
        (cf_nn + pp - 1) / pp;
    out_num(pages);
    if (cf_trunc)
        out_s(" +");
    out_nl();
    for (i = pg * pp; i < cf_nn && i < pg * pp + pp;
         i++) {
        cell(i);
        if ((i - pg * pp) % nc == nc - 1)
            out_nl();
    }
    if (cf_nn == 0 || (cf_nn - pg * pp) % nc != 0)
        out_nl();
    if (cf_nn > 0) {
        out_s(cf_names[cu]);
        if (cf_isdir[cu]) {
            out_s("/ <DIR>");
        } else {
            out_c(' ');
            out_num(cf_recs[cu]);
            out_s("rec ld=");
            out_num(cf_loadpg[cu] & 255);
        }
    } else {
        out_s("empty");
    }
    out_nl();
    out_s(ms);
    out_nl();
    out_s("hjkl n/p Ent v e c r d u BS q");
    out_nl();
}

static void move(int d)
{
    cu += d;
    if (cu < 0)
        cu = 0;
    clamp();
    set_ms("");
}

static void page_move(int d)
{
    pg += d;
    if (pg < 0)
        pg = 0;
    if (pg * pp > cf_nn - 1)
        pg = cf_nn > 0 ? (cf_nn - 1) / pp : 0;
    cu = pg * pp;
    clamp();
    set_ms("");
}

/* run a child and come back; 1 when it ran (any
 * exit code except PATHRUN's 127 not-found), 0
 * when it did not run.  Reloads the listing and
 * sets the message either way. */
static int run_child(char *name, char *args)
{
    int r;
    r = rexec_run("CFEX", name, args);
    reload();
    /* Drain keystrokes buffered while the child
     * ran (the Enter that launched it can still
     * be queued on return and would relaunch). */
    while (__inkey() & 255)
        ;
    if (r < 0) {
        set_ms(rexec_available() ? "not run" :
               "no EMM");
        return 0;
    }
    if (r == 127) {
        set_ms("not run");
        return 0;
    }
    set_ms("back");
    return 1;
}

static void enter(void)
{
    char *p;
    if (cf_nn == 0) {
        set_ms("none");
        return;
    }
    if (cf_isdir[cu]) {
        p = join_cur(cf_names[cu]);
        strcpy(cp[dv], p);
        cu = 0;
        set_ms("");
        reload();
        return;
    }
    p = join_cur(cf_names[cu]);
    strcpy(argbuf2, p);
    if ((cf_loadpg[cu] & 255) == 0) {
        if (!run_child(argbuf2, ""))
            set_ms(rexec_available() ?
                   "data: not run" : "no EMM");
    } else {
        run_child(argbuf2, "");
    }
}

static void up(void)
{
    int i;
    if (cp[dv][0] == '/' && cp[dv][1] == 0) {
        set_ms("root");
        return;
    }
    i = strlen(cp[dv]) - 1;
    while (i > 0 && cp[dv][i] != '/')
        i--;
    if (i == 0)
        strcpy(cp[dv], "/");
    else
        cp[dv][i] = 0;
    cu = 0;
    set_ms("");
    reload();
}

static void view(void)
{
    char *p;
    if (cf_nn == 0) {
        set_ms("none");
        return;
    }
    if (cf_isdir[cu]) {
        set_ms("dir");
        return;
    }
    p = join_cur(cf_names[cu]);
    strcpy(argbuf2, p);
    if (run_child("MDV", argbuf2))
        return;
    if (run_child("FD0:/BIN/MDV", argbuf2))
        return;
    if (run_child("CAT", argbuf2))
        return;
    if (run_child("FD0:/BIN/CAT", argbuf2))
        return;
    set_ms(rexec_available() ? "no viewer" :
           "no EMM");
}

static void edit(void)
{
    char *p;
    char *tviargs;
    tviargs = tvibuf;
    if (cf_nn == 0) {
        set_ms("none");
        return;
    }
    if (cf_isdir[cu]) {
        set_ms("dir");
        return;
    }
    p = join_cur(cf_names[cu]);
    strcpy(argbuf2, p);
    strcpy(tviargs, dv ? "1 " : "0 ");
    strcat(tviargs, argbuf2);
    if (run_child("TVI", tviargs))
        return;
    if (run_child("FD0:/BIN/TVI", tviargs))
        return;
    /* KSCED cannot open a path (image cap, B16):
     * in a subdirectory fall through to SCED. */
    if (cp[dv][0] == '/' && cp[dv][1] == 0) {
        if (run_child("KSCED", argbuf2))
            return;
        if (run_child("FD0:/BIN/KSCED", argbuf2))
            return;
    }
    if (run_child("SCED", argbuf2))
        return;
    if (run_child("FD0:/BIN/SCED", argbuf2))
        return;
    set_ms(rexec_available() ? "no editor" :
           "no EMM");
}

/* prompt for a destination; returns the absolute
 * target path in argbuf2, or 0 on cancel.  A
 * drive prefix naming the other drive is refused
 * by returning the empty string marker via ms. */
static char *ask_target(char *verb)
{
    int len;
    char *s;
    rx_clrscr();
    out_s(verb);
    out_c(' ');
    out_s(cf_names[cu]);
    out_s(" > ");
    len = __cc_getlin(inbuf, CF_PATHMAX - 1);
    inbuf[len] = 0;
    s = inbuf;
    while (*s == ' ')
        s++;
    len = strlen(s);
    while (len > 0 && s[len - 1] == ' ')
        s[--len] = 0;
    if (len == 0)
        return 0;
    if ((s[0] == 'F' || s[0] == 'f' ||
         s[0] == 'R' || s[0] == 'r') &&
        (s[1] == 'D' || s[1] == 'd') &&
        s[2] >= '0' && s[2] <= '9' && s[3] == ':') {
        int want;
        want = (s[0] == 'R' || s[0] == 'r') ? 1 : 0;
        if (s[2] != '0' || want != dv) {
            set_ms("other drive");
            return "";
        }
        s += 4;
        if (s[0] == 0)
            return 0;
    }
    if (s[0] != '/' &&
        strlen(cp[dv]) + 1 + strlen(s) >=
        CF_PATHMAX) {
        set_ms("too long");
        return "";
    }
    if (s[0] == '/') {
        strcpy(argbuf2, s);
    } else if (cp[dv][1] == 0) {
        strcpy(argbuf2, "/");
        strcat(argbuf2, s);
    } else {
        strcpy(argbuf2, cp[dv]);
        strcat(argbuf2, "/");
        strcat(argbuf2, s);
    }
    return argbuf2;
}

static void copy_op(void)
{
    char *dst;
    char *src;
    src = srcbuf;
    if (cf_nn == 0) {
        set_ms("none");
        return;
    }
    if (cf_isdir[cu]) {
        set_ms("dir");
        return;
    }
    strcpy(src, join_cur(cf_names[cu]));
    dst = ask_target("COPY");
    if (dst == 0) {
        set_ms("cancel");
        return;
    }
    if (dst[0] == 0)
        return;
    set_ms(cf_copy(dv, src, dst) == 0 ?
           "copy ok" : "copy NG");
    reload();
}

static void rename_op(void)
{
    char *dst;
    char *src;
    src = srcbuf;
    if (cf_nn == 0) {
        set_ms("none");
        return;
    }
    strcpy(src, join_cur(cf_names[cu]));
    dst = ask_target("RENAME");
    if (dst == 0) {
        set_ms("cancel");
        return;
    }
    if (dst[0] == 0)
        return;
    set_ms(cf_rename(dv, src, dst) == 0 ?
           "ren ok" : "ren NG");
    reload();
}

static void delete_op(void)
{
    int k;
    char *src;
    src = srcbuf;
    if (cf_nn == 0) {
        set_ms("none");
        return;
    }
    if (cf_isdir[cu]) {
        set_ms("dir");
        return;
    }
    strcpy(src, join_cur(cf_names[cu]));
    rx_clrscr();
    out_s("DELETE ");
    out_s(cf_names[cu]);
    out_s(" ? (y/n)");
    out_nl();
    k = __cc_keyin() & 255;
    if (k == 'y' || k == 'Y') {
        set_ms(cf_delete(dv, src) == 0 ?
               "del ok" : "del NG");
        reload();
    } else {
        set_ms("kept");
    }
}

static void toggle_drive(void)
{
    if (dv == 0 && cf_media(1) == CF_NONE) {
        set_ms("no RD0");
        return;
    }
    dv = 1 - dv;
    __cc_poke(K_CURDRV, dv);
    cu = 0;
    set_ms("");
    reload();
}

static int list_mode(void)
{
    int i;
    if (cf_list(dv, cp[dv]) != 0)
        return 1;
    for (i = 0; i < cf_nn; i++) {
        out_s(cf_names[i]);
        if (cf_isdir[i])
            out_c('/');
        out_nl();
    }
    return 0;
}

int main(int argc, char **argv)
{
    int i;
    int listonly;
    int k;
    char *startpath;
    rexec_front_save();
    dv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    strcpy(cp[0], "/");
    strcpy(cp[1], "/");
    cu = 0;
    pg = 0;
    nc = 3;
    pp = 54;
    set_ms("");
    listonly = 0;
    startpath = 0;
    /* TapeOS argc counts arguments only:
     * argv[0] is the first argument. */
    for (i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-V") == 0 ||
            strcmp(argv[i], "--version") == 0) {
            out_s("CFILER 1.0");
            out_nl();
            return 0;
        } else if (strcmp(argv[i], "-l") == 0) {
            listonly = 1;
        } else if (strcmp(argv[i], "FD0:") == 0 ||
                   strcmp(argv[i], "fd0:") == 0) {
            dv = 0;
        } else if (strcmp(argv[i], "RD0:") == 0 ||
                   strcmp(argv[i], "rd0:") == 0) {
            dv = 1;
        } else if (argv[i][0] == '/') {
            if (strlen(argv[i]) >= CF_PATHMAX)
                return 2;
            startpath = argv[i];
        } else {
            out_s("usage: CFILER [-V] [-l] "
                  "[FD0:|RD0:] [PATH]");
            out_nl();
            return 2;
        }
    }
    if (startpath)
        strcpy(cp[dv], startpath);
    __cc_poke(K_CURDRV, dv);
    if (listonly) {
        i = list_mode();
        rexec_front_restore();
        return i;
    }
    reload();
    for (;;) {
        draw();
        k = __cc_keyin() & 255;
        if (k >= 'A' && k <= 'Z')
            k += 32;
        if (k == 'q')
            break;
        else if (k == 'h')
            move(-1);
        else if (k == 'l')
            move(1);
        else if (k == 'j')
            move(nc);
        else if (k == 'k')
            move(-nc);
        else if (k == 'n')
            page_move(1);
        else if (k == 'p')
            page_move(-1);
        else if (k == 13)
            enter();
        else if (k == 8)
            up();
        else if (k == 'v')
            view();
        else if (k == 'e')
            edit();
        else if (k == 'c')
            copy_op();
        else if (k == 'r')
            rename_op();
        else if (k == 'd')
            delete_op();
        else if (k == 'u')
            toggle_drive();
    }
    out_s("bye");
    out_nl();
    rexec_front_restore();
    __exit(0);
    return 0;
}
