/* prof.c - PROF: profiler report tool (see
 * docs/programs/prof.md).  Written in C for CC,
 * in the m4 line of language tools.
 *
 * Two modes:
 *   PROF [-a] MAP [SAMPLE...]
 *     Sample profile.  MAP is a symbol file: one
 *     "NAME HEXADDR" per line (the nm shape), or
 *     TLINK --map lines "NAME 0xSTART..0xEND ...".
 *     SAMPLE files hold one hex PC per line
 *     (0x prefix optional); no SAMPLE, or "-",
 *     reads stdin line-cooked.  Each sample is
 *     charged to the nearest symbol at or below
 *     it; samples below every symbol go to
 *     <unknown>.  Default order is count
 *     descending, -a is address order.
 *   PROF -s FILE.C...
 *     Static profile: per function, body lines,
 *     branch points (if/for/while/case/&&/||/?:)
 *     and call sites, from a token scan.
 *
 * Usage (82 argument convention; argument form
 * runs to completion).  Output is the report
 * table only.  Exit 0 ok, 2 usage/unreadable. */
#include "prof.h"



struct Sym syms[MAXSYM];
int nsym;
long total;
long unknown;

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
            break;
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
        syms[nsym].count = 0;
        nsym++;
    }
    tio_close();
    return 0;
}

void sort_syms(int byaddr)
{
    int i;
    int j;
    for (i = 0; i < nsym; i++)
        for (j = i + 1; j < nsym; j++) {
            int swap;
            swap = 0;
            if (byaddr) {
                if (syms[j].addr < syms[i].addr)
                    swap = 1;
            } else if (syms[j].count >
                       syms[i].count)
                swap = 1;
            if (swap) {
                struct Sym t;
                t = syms[i];
                syms[i] = syms[j];
                syms[j] = t;
            }
        }
}

void charge(int pc)
{
    int i;
    int best;
    best = -1;
    for (i = 0; i < nsym; i++)
        if (syms[i].addr <= pc &&
            (best < 0 ||
             syms[i].addr >= syms[best].addr))
            best = i;
    total++;
    if (best < 0)
        unknown++;
    else
        syms[best].count++;
}

int read_samples(char *name)
{
    int h;
    char line[160];
    h = 0;
    if (strcmp(name, "-") != 0) {
        h = tio_open(name);
        if (h == 0)
            return 2;
    }
    for (;;) {
        char *tok;
        char *rest;
        int pc;
        if (h != 0) {
            if (tio_readline(line, 160) == 0)
                break;
        } else {
            if (tio_getline(line, 128) <= 1)
                break;
        }
        if (two_tokens(line, &tok, &rest) < 1)
            continue;
        if (tok[0] == '#')
            continue;
        if (hexval(tok, &pc))
            charge(pc);
    }
    if (h != 0)
        tio_close();
    return 0;
}

void report(int byaddr)
{
    int i;
    sort_syms(byaddr);
    tio_printf("COUNT   PCT  ADDR  NAME\r\n");
    for (i = 0; i < nsym; i++) {
        long pct;
        if (syms[i].count == 0 && !byaddr)
            continue;
        pct = total > 0 ?
            (long)syms[i].count * 1000 / total : 0;
        tio_printf("%5d %3ld.%ld  %04X  %s\r\n",
               syms[i].count, pct / 10, pct % 10,
               syms[i].addr, syms[i].name);
    }
    if (unknown > 0) {
        long pct;
        pct = total > 0 ?
            unknown * 1000 / total : 0;
        tio_printf("%5ld %3ld.%ld  ----  <unknown>\r\n",
               unknown, pct / 10, pct % 10);
    }
    tio_printf("TOTAL %ld SAMPLES\r\n", total);
}

int main(int argc, char **argv)
{
    int i;
    int byaddr;
    int statik;
    int err;
    int nsamp;
    byaddr = 0;
    statik = 0;
    err = 0;
    nsamp = 0;
    nsym = 0;
    total = 0;
    unknown = 0;
    nfunc = 0;
    i = 0;
    while (i < argc) {
        if (strcmp(argv[i], "-V") == 0 ||
            strcmp(argv[i], "--version") == 0) {
            tio_printf("PROF 1.0\r\n");
            return 0;
        }
        if (strcmp(argv[i], "-a") == 0) {
            byaddr = 1;
            i++;
            continue;
        }
        if (strcmp(argv[i], "-s") == 0) {
            statik = 1;
            i++;
            continue;
        }
        break;
    }
    if (i >= argc) {
        tio_printf("USAGE: PROF [-a] MAP [SAMPLE...]"
                " / PROF -s FILE.C...\r\n");
        return 2;
    }
    if (statik) {
        for (; i < argc; i++)
            static_file(argv[i]);
        static_report();
        return 0;
    }
    if (load_map(argv[i]) != 0)
        return 2;
    i++;
    for (; i < argc; i++) {
        nsamp++;
        if (read_samples(argv[i]) != 0)
            err = 2;
    }
    if (nsamp == 0)
        read_samples("-");
    report(byaddr);
    return err;
}
