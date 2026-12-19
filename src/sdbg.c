/* sdbg.c - SDBG: symbolic debugger (see
 * docs/programs/sdbg.md).  Written in C for CC,
 * in the m4 line of language tools.  RDBG is the
 * relocatable machine-code debugger; SDBG is the
 * symbol-aware companion: breakpoints, examine
 * and poke by symbol name from a MAP file (the
 * PROF symbol format: "NAME HEXADDR" lines, or
 * TLINK --map lines).
 *
 * Breakpoints patch RST 30H (0xF7) and install a
 * handler at 0x0030 for the session (the three
 * vector bytes are saved and restored on exit).
 * The handler saves AF/BC/DE/HL/IX/IY and SP on
 * the target stack and longjmps back to the
 * command loop; continue restores them and jumps
 * to the breakpoint address with the original
 * byte back in place.  A hit disarms that one
 * breakpoint (re-arm with b) so continue does
 * not re-trap.  The target runs on its own
 * 1 KB stack; its RET returns to SDBG.
 * A target that itself executes RST 30H is
 * reported as a breakpoint hit at that PC.
 *
 * Usage (82 argument convention):
 *   SDBG [-l ADDR] [PROG [MAP]]   interactive
 *   SDBG -c 'b main;r;x main;q' [PROG [MAP]]
 *   SDBG -V
 * -c runs the commands to completion with no
 * interactive input.  PROG loads at ADDR
 * (default C000, above the SDBG image). */
#include "sdbg.h"




struct Sym syms[MAXSYM];
int nsym;
struct Bp bps[MAXBP];
int nbp;
int loadaddr;
int entry;
int hit_pc;
static int save_sp;
static int dbg_sp;
static jmp_buf jb;
static char stub[96];
static char tstack[1024];
static int vec_save[3];
int have_hit;
int quitflag;

#define ST_HANDLER 0
#define ST_RUN 40
#define ST_RET 56
#define ST_CONT 62

int hexval(char *s, int *out)
{
    long v;
    int any;
    v = 0;
    any = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        s += 2;
    while (*s != 0) {
        int c;
        c = *s & 255;
        if (c >= '0' && c <= '9')
            v = v * 16 + c - '0';
        else if (c >= 'a' && c <= 'f')
            v = v * 16 + c - 'a' + 10;
        else if (c >= 'A' && c <= 'F')
            v = v * 16 + c - 'A' + 10;
        else
            return 0;
        any = 1;
        s++;
    }
    *out = (int)v;
    return any;
}


/* split line into two whitespace tokens in
 * place; returns token count (sscanf would pull
 * the whole scanf module into the image) */
static int two_tokens(char *line, char **t1,
                      char **t2)
{
    char *p;
    p = line;
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p == 0 || *p == '\n' || *p == '\r')
        return 0;
    *t1 = p;
    while (*p != 0 && *p != ' ' && *p != '\t' &&
           *p != '\n' && *p != '\r')
        p++;
    if (*p == 0)
        return 1;
    *p++ = 0;
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p == 0 || *p == '\n' || *p == '\r')
        return 1;
    *t2 = p;
    while (*p != 0 && *p != ' ' && *p != '\t' &&
           *p != '\n' && *p != '\r')
        p++;
    *p = 0;
    return 2;
}

static void cut_dots(char *s)
{
    int i;
    for (i = 0; s[i] != 0; i++)
        if (s[i] == '.' && s[i + 1] == '.') {
            s[i] = 0;
            return;
        }
}

int load_map(char *name)
{
    int h;
    char line[160];
    char *nm;
    char *a1;
    h = tio_open(name);
    if (h == 0)
        return 2;
    while (tio_readline(line, 160) > 0) {
        int addr;
        if (two_tokens(line, &nm, &a1) != 2)
            continue;
        if (nm[0] == '#')
            continue;
        cut_dots(a1);
        if (!hexval(a1, &addr))
            continue;
        if (nsym >= MAXSYM)
            break;
        strncpy(syms[nsym].name, nm, 15);
        syms[nsym].name[15] = 0;
        syms[nsym].addr = addr;
        nsym++;
    }
    tio_close();
    tio_printf("SYMBOLS %d\r\n", nsym);
    return 0;
}

int resolve(char *s, int *out)
{
    int i;
    char *plus;
    int off;
    plus = 0;
    {
        int k;
        for (k = 0; s[k] != 0; k++)
            if (s[k] == '+') {
                plus = s + k;
                break;
            }
    }
    off = 0;
    if (plus != 0) {
        *plus = 0;
        if (!hexval(plus + 1, &off))
            return 0;
    }
    for (i = 0; i < nsym; i++)
        if (strcmp(syms[i].name, s) == 0) {
            *out = syms[i].addr + off;
            return 1;
        }
    if (hexval(s, out)) {
        *out += off;
        return 1;
    }
    return 0;
}

void print_addr(int addr)
{
    int i;
    int best;
    best = -1;
    for (i = 0; i < nsym; i++)
        if (syms[i].addr <= addr &&
            (best < 0 ||
             syms[i].addr >= syms[best].addr))
            best = i;
    tio_printf("%04X", addr);
    if (best >= 0) {
        if (syms[best].addr == addr)
            tio_printf(" %s", syms[best].name);
        else
            tio_printf(" %s+%X", syms[best].name,
                   addr - syms[best].addr);
    }
}

int load_prog(char *name, int addr)
{
    int h;
    int c;
    int n;
    h = tio_open(name);
    if (h == 0)
        return 2;
    n = 0;
    while ((c = tio_getc()) >= 0) {
        __cc_poke(addr + n, c);
        n++;
    }
    tio_close();
    loadaddr = addr;
    entry = addr;
    tio_printf("LOADED %s %d BYTES AT %04X\r\n",
           name, n, addr);
    return 0;
}

static void put_stub(int off, int *bytes, int n)
{
    int i;
    int base;
    base = (int)stub;
    for (i = 0; i < n; i++)
        __cc_poke(base + off + i, bytes[i]);
}

void build_stubs(void)
{
    int base;
    void (*fp)();
    base = (int)stub;
    /* handler: push af/bc/de/hl/ix/iy;
     * ld hl,12; add hl,sp; ld e,(hl); inc hl;
     * ld d,(hl); dec de; ld (hit_pc),de;
     * ld (save_sp),sp; ld hl,1; push hl;
     * ld hl,jb; push hl; call longjmp */
    {
        static int h[] = {
            0xF5, 0xC5, 0xD5, 0xE5, 0xDD, 0xE5,
            0xFD, 0xE5, 0x21, 0x0C, 0x00, 0x39,
            0x5E, 0x23, 0x56, 0x1B, 0xED, 0x53,
            0, 0, 0xED, 0x73, 0, 0, 0x21, 0x01,
            0x00, 0xE5, 0x21, 0, 0, 0xE5, 0xCD,
            0, 0
        };
        put_stub(ST_HANDLER, h, 36);
    }
    __cc_poke16(base + ST_HANDLER + 18,
                (int)&hit_pc);
    __cc_poke16(base + ST_HANDLER + 22,
                (int)&save_sp);
    __cc_poke16(base + ST_HANDLER + 29, (int)jb);
    fp = longjmp;
    __cc_poke16(base + ST_HANDLER + 34, (int)fp);
    /* runstub: ld (dbg_sp),sp; ld sp,tstacktop;
     * ld hl,rettramp; push hl; jp target */
    {
        static int r[] = {
            0xED, 0x73, 0, 0, 0x31, 0, 0, 0x21,
            0, 0, 0xE5, 0xC3, 0, 0
        };
        put_stub(ST_RUN, r, 14);
    }
    __cc_poke16(base + ST_RUN + 2, (int)&dbg_sp);
    __cc_poke16(base + ST_RUN + 5,
                (int)tstack + 1024);
    __cc_poke16(base + ST_RUN + 8,
                base + ST_RET);
    /* rettramp: ld sp,(dbg_sp); ret */
    {
        static int t[] = { 0xED, 0x7B, 0, 0, 0xC9 };
        put_stub(ST_RET, t, 5);
    }
    __cc_poke16(base + ST_RET + 2, (int)&dbg_sp);
    /* contstub: ld (dbg_sp),sp; ld sp,(save_sp);
     * pop iy/ix/hl/de/bc/af; jp hit_pc */
    {
        static int k[] = {
            0xED, 0x73, 0, 0, 0xED, 0x7B, 0, 0,
            0xFD, 0xE1, 0xDD, 0xE1, 0xE1, 0xD1,
            0xC1, 0xF1, 0xC3, 0, 0
        };
        put_stub(ST_CONT, k, 18);
    }
    __cc_poke16(base + ST_CONT + 2, (int)&dbg_sp);
    __cc_poke16(base + ST_CONT + 6,
                (int)&save_sp);
}

void install_vector(void)
{
    int i;
    for (i = 0; i < 3; i++)
        vec_save[i] = __cc_peek(0x0030 + i);
    __cc_poke(0x0030, 0xC3);
    __cc_poke16(0x0031, (int)stub + ST_HANDLER);
}

void restore_vector(void)
{
    int i;
    for (i = 0; i < 3; i++)
        __cc_poke(0x0030 + i, vec_save[i]);
}

static void arm_bps(int skip_addr)
{
    int i;
    for (i = 0; i < nbp; i++)
        if (bps[i].armed &&
            bps[i].addr != skip_addr) {
            bps[i].orig =
                __cc_peek(bps[i].addr);
            __cc_poke(bps[i].addr, 0xF7);
        }
}

void disarm_bps(void)
{
    int i;
    for (i = 0; i < nbp; i++)
        if (bps[i].armed &&
            __cc_peek(bps[i].addr) == 0xF7)
            __cc_poke(bps[i].addr, bps[i].orig);
}

static void call_stub(int off)
{
    int (*fp)();
    fp = (int (*)())((int)stub + off);
    fp();
}

void do_run(int addr)
{
    arm_bps(-1);
    __cc_poke16((int)stub + ST_RUN + 12, addr);
    have_hit = 0;
    if (setjmp(jb) == 0) {
        call_stub(ST_RUN);
        disarm_bps();
        tio_printf("RETURNED\r\n");
    } else {
        int i;
        disarm_bps();
        have_hit = 1;
        for (i = 0; i < nbp; i++)
            if (bps[i].addr == hit_pc)
                bps[i].armed = 0;
        tio_printf("BREAK ");
        print_addr(hit_pc);
        tio_printf("\r\n");
    }
}

void do_cont(void)
{
    if (!have_hit) {
        tio_printf("NO BREAK TO CONTINUE\r\n");
        return;
    }
    arm_bps(hit_pc);
    __cc_poke16((int)stub + ST_CONT + 16, hit_pc);
    have_hit = 0;
    if (setjmp(jb) == 0) {
        call_stub(ST_CONT);
        disarm_bps();
        tio_printf("RETURNED\r\n");
    } else {
        int i;
        disarm_bps();
        have_hit = 1;
        for (i = 0; i < nbp; i++)
            if (bps[i].addr == hit_pc)
                bps[i].armed = 0;
        tio_printf("BREAK ");
        print_addr(hit_pc);
        tio_printf("\r\n");
    }
}

