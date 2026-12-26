/* devctrl2.c - DEVCTRL banner/usage/list (second
 * TU: one TU hits CC's relocation cap, the COBASE
 * precedent).  See devctrl.c. */
#include "devctrl.h"
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
#define PTY_CELL 0xE927
static void pty_cell_init(void);

void banner(void)
{
    out_line("DEVCTRL (UNIFIED DEVICE CONTROL)");
}

void usage(void)
{
    banner();
    out_line("USAGE: DEVCTRL [list|-l|-V|-h]");
    out_line("       DEVCTRL [-v] /dev/<name> <sub> [args...]");
    out_line("  NAME: MT0 FS1T AUX LO0 FD0 RD0 RD1 HD0");
    out_line("        MM0 EM0 EM1 GR0 SG0 SYS NULL ZERO");
    out_line("        CON MML SE PTY MT MTB MTC PIPE/<SIG><SEQ>");
    out_line("        FONT TDISP GFX");
    out_line("        DRIVER(USE)");
    out_line("  NO SUBCOMMAND = status/info");
}

void list_devices(void)
{
    banner();
    out_s("/DEV/MT0   BLOCK tape: rew ff stop eject play rec\r\n           status list check eot fsf wtest (MT)\r\n/DEV/FS1T  BLOCK alias of MT0\r\n/DEV/MT    BLOCK alias of MTB\r\n/DEV/MTB   BLOCK tape record face (= MT0)\r\n/DEV/MTC   CHAR tape byte-stream face (= MT0)\r\n/DEV/AUX   CHAR tape audio PCM: play rec stop info\r\n/DEV/LO0   BLOCK loop: bind [-r] FILE, unbind, status\r\n/DEV/FD0   BLOCK floppy volume: info (DD/COPY move data)\r\n");
    out_s("/DEV/RD0   BLOCK RAMDISK 0: info\r\n/DEV/RD1   BLOCK RAMDISK 1: info\r\n/DEV/HD0   BLOCK SASI HDD volume: info (HDDRV)\r\n/DEV/MM0   BLOCK main memory (dd-mmap): info\r\n/DEV/EM0   BLOCK EMM memory (dd-mmap): info\r\n/DEV/EM1   BLOCK EMM memory 1 (dd-mmap): info\r\n");
    out_s("/DEV/GR0   BLOCK GRAM store (dd-mmap): info\r\n/DEV/SG0   BLOCK unified segment view: info\r\n/DEV/SYS   BLOCK runtime allocation: info\r\n/DEV/NULL  CHAR sink / instant EOF: info\r\n/DEV/ZERO  CHAR zero stream: info\r\n/DEV/CON   CHAR console: info cursor [x y]\r\n");
    out_s("/DEV/MML   CHAR MML play sink: info (MMLDRV)\r\n/DEV/SE    CHAR serial RS-232C 9600 8N1: info block nonblock\r\n/DEV/PTY   CHAR pseudo-terminal: info bind con|jcon|se block nonblock cursor [x y]\r\n/DEV/PIPE/<SIG><SEQ> CHAR named pipe: create/info/remove/list (PIPE)\r\nDRIVERS    RMM BLINK KEYMON HOOKSV JCON IME\r\n           HDDRV MMLDRV SEDRV GTLEDIT:\r\n           install [args], stop, detach, status\r\n\r\n");
}


/* ---- PIPE/<sig><seq>: everything to PIPE ---- */
int do_pipe(int argc, char **argv, int sub)
{
    /* devname is PIPE/XXXXXX; PIPE takes the verb
     * then the 6-char name.  No subcommand = info,
     * list needs no name. */
    char *verb;
    int i;
    int n;
    if (sub < argc && eq_ci(argv[sub], "list"))
        verb = "list";
    else if (sub >= argc || eq_ci(argv[sub], "info") ||
             eq_ci(argv[sub], "status"))
        verb = "info";
    else if (eq_ci(argv[sub], "create"))
        verb = "create";
    else if (eq_ci(argv[sub], "remove"))
        verb = "remove";
    else
        return err_sub("create/info/status/remove/list");
    if (build_args(verb_prefix(verb), argc, argv,
                   argc) != 0)
        return 1;
    if (verb[0] != 'l') {
        n = 0;
        while (argstr[n])
            n++;
        argstr[n++] = ' ';
        for (i = 5; devname[i]; i++)
            argstr[n++] = devname[i];
        argstr[n] = 0;
    }
    return delegate("PIPE");
}


/* ---- MML / SE: static info (see devctrl.c) ---- */
static int do_static2(char *desc, char *hint,
                      int argc, char **argv, int sub)
{
    if (sub < argc && !eq_ci(argv[sub], "info") &&
        !eq_ci(argv[sub], "status")) {
        out_s("DEVCTRL: /DEV/");
        out_s(devname);
        out_s(" HAS NO ");
        out_s(argv[sub]);
        out_line(" OPERATION");
        out_s("  ");
        out_line(hint);
        return 1;
    }
    out_s("/DEV/");
    out_s(devname);
    out_s(": ");
    out_line(desc);
    out_s("  ");
    out_line(hint);
    return 0;
}

int do_mml(int argc, char **argv, int sub)
{
    return do_static2("CHAR MML TEXT SINK, PLAYS ON CLOSE",
                      "DRIVER: DEVCTRL MMLDRV install",
                      argc, argv, sub);
}

int do_se(int argc, char **argv, int sub)
{
    if (sub < argc && (eq_ci(argv[sub], "block") ||
                       eq_ci(argv[sub], "nonblock"))) {
        int flags;
        pty_cell_init();
        flags = __cc_peek(PTY_CELL + 2);
        if (eq_ci(argv[sub], "nonblock"))
            flags |= 2;
        else
            flags &= ~2;
        __cc_poke(PTY_CELL + 2, flags);
        return 0;
    }
    return do_static2(
        "CHAR SERIAL RS-232C, 9600 8N1 (SIN/SOUT)",
        "USE AS A FILE: /DEV/SE (CFIO V16, .CFSEOVL); block/nonblock",
        argc, argv, sub);
}

/* ---- PTY / SE ioctl shape (2026-12-25) ----
 * The PTY state cell 0E927h: "P", backend
 * (0 CON, 1 JCON, 2 SE), flags (bit0 PTY
 * non-blocking, bit1 SE non-blocking), busy.
 * DEVCTRL bind/block/nonblock is the ioctl /
 * O_NONBLOCK counterpart; CFIO cf_ctl 18/19
 * is the program-side form. */
static void pty_cell_init(void)
{
    if (__cc_peek(PTY_CELL) != 'P') {
        __cc_poke(PTY_CELL, 'P');
        __cc_poke(PTY_CELL + 1, 0);
        __cc_poke(PTY_CELL + 2, 0);
        __cc_poke(PTY_CELL + 3, 0);
    }
}

static char *pty_backend_name(int b)
{
    if (b == 1)
        return "JCON";
    if (b == 2)
        return "SE";
    return "CON";
}

int __rx_curget(void);
void rx_locate(int x, int y);
static int parse_num(char *s, int *out)
{
    int v;
    int i;
    v = 0;
    if (!s[0])
        return 1;
    for (i = 0; s[i]; i++) {
        if (s[i] < '0' || s[i] > '9')
            return 1;
        v = v * 10 + s[i] - '0';
        if (v > 255)
            return 1;
    }
    *out = v;
    return 0;
}
/* cursor [x y]: the ioctl shape of IOCS 36
 * CURGET / 7 LOCATE (cf_ctl 21/22 program-side).
 * No argument prints "x y"; x y moves there. */
int do_cursor(int argc, char **argv, int sub)
{
    int pos;
    int x;
    int y;
    if (sub + 1 == argc) {
        pos = __rx_curget();
        out_num(pos / 256);
        out_s(" ");
        out_num(pos % 256);
        out_nl();
        return 0;
    }
    if (sub + 3 == argc &&
        parse_num(argv[sub + 1], &x) == 0 &&
        parse_num(argv[sub + 2], &y) == 0) {
        rx_locate(x, y);
        return 0;
    }
    return err_sub("cursor [x y]");
}

int do_pty(int argc, char **argv, int sub)
{
    int flags;
    pty_cell_init();
    flags = __cc_peek(PTY_CELL + 2);
    if (sub >= argc || eq_ci(argv[sub], "info") ||
        eq_ci(argv[sub], "status")) {
        out_s("/DEV/PTY: CHAR PSEUDO-TERMINAL, BOUND TO /DEV/");
        out_line(pty_backend_name(__cc_peek(PTY_CELL + 1)));
        out_s(flags & 1 ? "  NONBLOCKING INPUT"
                        : "  BLOCKING INPUT");
        out_line(", USE AS A FILE: /DEV/PTY (CFIO V16)");
        out_line("  bind con|jcon|se, block, nonblock, cursor [x y]");
        return 0;
    }
    if (eq_ci(argv[sub], "bind")) {
        int b;
        if (sub + 1 >= argc)
            return err_sub("bind con|jcon|se");
        if (eq_ci(argv[sub + 1], "con"))
            b = 0;
        else if (eq_ci(argv[sub + 1], "jcon"))
            b = 1;
        else if (eq_ci(argv[sub + 1], "se"))
            b = 2;
        else
            return err_sub("bind con|jcon|se");
        __cc_poke(PTY_CELL + 1, b);
        if (verbose) {
            out_s("/DEV/PTY BOUND TO /DEV/");
            out_line(pty_backend_name(b));
        }
        return 0;
    }
    if (eq_ci(argv[sub], "cursor"))
        return do_cursor(argc, argv, sub);
    if (eq_ci(argv[sub], "block") ||
        eq_ci(argv[sub], "nonblock")) {
        if (eq_ci(argv[sub], "nonblock"))
            flags |= 1;
        else
            flags &= ~1;
        __cc_poke(PTY_CELL + 2, flags);
        return 0;
    }
    return err_sub("bind/block/nonblock/cursor/info");
}

/* AUX moved here 2026-12-26: devctrl.c hit
 * CC's relocation cap with the B20 dispatch. */
/* ---- AUX: transport to MT, info here ---- */
int do_aux(int argc, char **argv, int sub)
{
    if (sub >= argc || eq_ci(argv[sub], "info") ||
        eq_ci(argv[sub], "status")) {
        out_line("/DEV/AUX: TAPE AUDIO, 8000HZ 1-BIT PCM");
        out_line("  (8-BIT UNSIGNED MONO, VALUES 0/255)");
        out_line("  TRANSPORT IS MT: play/rec/stop HERE,");
        out_line("  READ/WRITE /DEV/AUX FOR THE SAMPLES");
        out_line("  (WAV CONVERSION: WAVTAPE)");
        return 0;
    }
    if (eq_ci(argv[sub], "play") ||
        eq_ci(argv[sub], "rec") ||
        eq_ci(argv[sub], "stop"))
        return delegate_args("MT", verb_prefix(""),
                             argc, argv, sub);
    return err_sub("play/rec/stop/info");
}

/* ---- FONT / TDISP / GFX: B20 drivers (2026-12-26)
 * Delegated to GFXCTL: DEVCTRL's own body (about
 * 24 KB at 0x4000) covers the 0x9000 pool seat, so
 * it can neither load .GFXDRV nor call a resident
 * one; GFXCTL ends below the seat and loads the
 * driver itself (src/gfxctl.c).  -1 = not one of
 * these names. */
int do_gfxdev(int argc, char **argv, int sub)
{
    if (!eq_ci(devname, "FONT") &&
        !eq_ci(devname, "TDISP") &&
        !eq_ci(devname, "GFX"))
        return -1;
    return delegate_args("GFXCTL", verb_prefix(devname),
                         argc, argv, sub);
}
