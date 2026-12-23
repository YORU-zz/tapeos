/* kprof.c - KPROF: kernel profiler table dump
 * (see docs/kprof.md and docs/programs/kprof.md).
 * Reads the table the KPROF nucleus variant keeps
 * at 06E00h (src/kprofdef.inc): per-entry call
 * counts and CTC ch3 ticks (1 tick = 256 CPU
 * cycles), corrected for the measured trampoline
 * overhead.  The image must end below 06E00h so
 * loading KPROF does not overwrite the table
 * (asserted in tools/ccbuild.py).
 *
 * Usage (82 argument convention):
 *   KPROF [-a]     report (default: corrected
 *                  ticks descending; -a: entry
 *                  order)
 *   KPROF RESET    clear counts and ticks
 *   KPROF -V       banner only
 * Exit 0 ok, 1 no table / usage. */
#include "toolio.h"
#include "string.h"

#define KP_TAB 0x6e00
#define KP_ENT 0x6e10
#define KP_NENT 68

static char *names[KP_NENT] = {
    "I:INKEY", "I:KEYIN", "I:CONOUT", "I:PRTMSG",
    "I:CRLF", "I:GETLIN", "I:CLRSCR", "I:LOCATE",
    "I:HEXOUT", "I:HEX16", "I:TINF", "I:TDAT",
    "I:TWINF", "I:TWDAT", "I:TCTRL", "I:DREAD",
    "I:DWRITE", "I:MINIT", "I:MDIR", "I:MSTORE",
    "I:DELAY", "I:BEEP", "I:RTGET", "I:BREAK",
    "I:RREAD", "I:RWRITE", "I:RINIT", "I:MFREE",
    "I:SIN", "I:SOUT", "I:SPOLL", "I:MINFO",
    "I:ARGADR", "I:SHLSVC", "I:EPADR", "I:NMADR",
    "S:EXEC", "S:FS_LOAD", "S:FS_BEGIN", "S:DIR_LOAD",
    "S:FW_WRITE", "S:DIR_INIT", "S:FS_BEGIN_FD",
    "S:FIND_ENTRY", "S:FE_PTRS", "S:MM_COUNTFREE",
    "S:MM_FIND", "S:MM_BLKADDR", "S:MM_FATGET",
    "S:DBG", "S:TP_SKIP", "S:TP_LOAD",
    "S:SCHED", "S:FW_ALLOC", "S:FW_COMMIT", "S:FSM19",
    "S:FSM20", "S:FSM21", "S:FSM22", "S:FSM23",
    "S:FSM24", "S:FSM25", "S:FSM26", "S:FSM27",
    "S:FSM28", "S:FSM29", "S:FSM30", "S:ENV"
};

/* wait/long entries: ticks wrap at 65536 cycles,
 * so the row is marked and excluded from totals */
static int is_wait(int i)
{
    return i == 1 || i == 5 || (i >= 10 && i <= 13)
        || i == 20;
}

/* launch veneers: counted, not timed */
static int is_countonly(int i)
{
    return i == 36 || i == 37 || i == 51;
}

static long rd24(int addr)
{
    unsigned char *p;
    p = (unsigned char *)addr;
    return (long)p[0] + ((long)p[1] << 8)
        + ((long)p[2] << 16);
}

static long calls[KP_NENT];
static long corr[KP_NENT];
static int order[KP_NENT];

int main(int argc, char **argv)
{
    unsigned char *tab;
    long ovh, totc, tott;
    int i, j, byaddr;
    tab = (unsigned char *)KP_TAB;
    if (argc > 0 && (strcmp(argv[0], "-V") == 0
                     || strcmp(argv[0],
                               "--version") == 0)) {
        tio_printf("KPROF - KERNEL PROFILER\r\n");
        return 0;
    }
    if (tab[0] != 'K' || tab[1] != 'P') {
        tio_printf("KPROF: NO TABLE "
                   "(KPROF KERNEL?)\r\n");
        return 1;
    }
    byaddr = 0;
    if (argc > 0) {
        if (strcmp(argv[0], "RESET") == 0
            || strcmp(argv[0], "reset") == 0) {
            for (i = 0; i < KP_NENT * 6; i++)
                tab[0x10 + i] = 0;
            tab[4] = 0;
            tio_printf("KPROF RESET\r\n");
            return 0;
        }
        if (strcmp(argv[0], "-a") == 0)
            byaddr = 1;
        else {
            tio_printf("USAGE: KPROF [-a|RESET]\r\n");
            return 1;
        }
    }
    ovh = (long)tab[6] + ((long)tab[7] << 8);
    totc = 0;
    tott = 0;
    for (i = 0; i < KP_NENT; i++) {
        long raw;
        calls[i] = rd24(KP_ENT + i * 6);
        raw = rd24(KP_ENT + i * 6 + 3);
        corr[i] = raw - ovh * calls[i] / 256;
        if (corr[i] < 0)
            corr[i] = 0;
        order[i] = i;
        if (!is_wait(i) && !is_countonly(i)) {
            totc += calls[i];
            tott += corr[i];
        }
    }
    if (!byaddr) {
        for (i = 0; i < KP_NENT; i++)
            for (j = i + 1; j < KP_NENT; j++)
                if (corr[order[j]] > corr[order[i]]) {
                    int t;
                    t = order[i];
                    order[i] = order[j];
                    order[j] = t;
                }
    }
    tio_printf("KPROF CTC=%s OVH=%ld/256 "
               "TICK=256CYC\r\n",
               tab[3] ? "YES" : "NO", ovh);
    tio_printf("ID NAME        CALLS  TICKS AVG\r\n");
    for (j = 0; j < KP_NENT; j++) {
        i = order[j];
        if (calls[i] == 0)
            continue;
        tio_printf("%2d %-11s %6ld %6ld %5ld%s\r\n",
                   i, names[i], calls[i], corr[i],
                   calls[i] ? corr[i] * 256 / calls[i]
                            : 0,
                   is_wait(i) ? " *" :
                   is_countonly(i) ? " c" : "");
    }
    tio_printf("TOTAL(excl * c) %6ld %6ld\r\n",
               totc, tott);
    return 0;
}
