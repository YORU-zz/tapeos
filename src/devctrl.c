/* devctrl.c - DEVCTRL: unified device management
 * command (2026-12-24 user proposal:
 * "DEVCTRL /dev/<name> <sub> [args...]", /dev/mt0
 * may just call MT).  See docs/programs/devctrl.md
 * and interface-spec 3.7.7.  Reproduction-side
 * seasoning: the novel does not specify it.
 *
 * DEVCTRL is a unified entry point, not a new
 * device layer: transport / driver / loop work is
 * delegated to the existing MT / USE / USELOOP
 * commands through the returning-exec library
 * (src/rexec.h, the CFILER precedent: EMM pool +
 * PATHRUN required, flat child at most 20479
 * bytes; MT / USE / USELOOP all fit).  Those
 * commands stay; DEVCTRL coexists with them.
 * Devices with no operation command (FD0, NULL,
 * ...) answer info/status themselves and refuse
 * other subcommands with a pointer to the command
 * that does the work (DD / COPY / DDMAP / ...).
 *
 * Usage (82 argument convention, corrected
 * 2026-12-24: not a filter, but operations stay
 * silent on success like MT/USE; list/info/status
 * output is the purpose and always prints):
 *   DEVCTRL                  device list
 *   DEVCTRL list | -l        device list
 *   DEVCTRL -V | --version   banner only
 *   DEVCTRL -h | --help      usage
 *   DEVCTRL [-v] /dev/<name> <sub> [args...]
 * The device name is case-insensitive; the leading
 * "/" and the "DEV/" prefix may be omitted and a
 * trailing ":" is accepted (mt0, MT0:, /dev/mt0
 * are the same).  -v is passed to the child.
 * argv carries no program name (ccat.c precedent).
 * Exit code: the child's code propagated (127 =
 * child not found, from PATHRUN), 1 for an unknown
 * device/subcommand or a refused launch (no EMM
 * pool / PATHRUN), 0 on success.  The delegated
 * command line must fit ARGBUF (rexec.h: at most
 * 8 tokens / 46 string bytes for "-x name args"),
 * so a very long operand can be refused.
 * Output goes through __cc_conout directly, like
 * CFILER, so no stdio is linked. */
#include "rexec.h"
#include "string.h"

int __cc_conout(int c);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);

/* LASTPROG record (0E4C9h, spec 2.2): TMSH
 * G 4000 reloads the last 0x4000 program from
 * this record, and PATHRUN rewrites it for the
 * delegated child (MT / USE / USELOOP), so
 * without saving it here a second G 4000 would
 * rerun the child instead of DEVCTRL (xmil
 * 2026-12-25).  Save at entry, restore at exit,
 * beside the rexec front cells. */
#define LASTPROG 0xE4C9
static char lastprog[13];

static int verbose;
static char devname[16];
static char argstr[128];
static char minfobuf[256];

static void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++)
        __cc_conout(s[i] & 255);
}

static void out_nl(void)
{
    out_s("\r\n");
}

static void out_line(char *s)
{
    out_s(s);
    out_nl();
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
        __cc_conout(tmp[--n]);
}

static int upcase(int c)
{
    if (c >= 'a' && c <= 'z')
        return c - 32;
    return c;
}

/* case-insensitive equality */
static int eq_ci(char *a, char *b)
{
    int i;
    for (i = 0; a[i] && b[i]; i++)
        if (upcase(a[i] & 255) != upcase(b[i] & 255))
            return 0;
    return a[i] == b[i];
}

static int eq_exact(char *a, char *b)
{
    int i;
    for (i = 0; a[i] && b[i]; i++)
        if (a[i] != b[i])
            return 0;
    return a[i] == b[i];
}

static int is_verb(char *s)
{
    /* exact "-v": eq_ci would also match "-V"
     * (banner) and swallow it as verbose */
    return eq_exact(s, "-v") ||
           eq_ci(s, "--verbose");
}

/* Normalise a device operand into devname
 * (upper case, no /DEV/ prefix, no trailing :).
 * Returns 0 ok, -1 malformed. */
static int norm_dev(char *s)
{
    int i;
    int n;
    /* drive prefix form FD0:/DEV/MT0 */
    for (i = 0; s[i]; i++) {
        if (s[i] == ':' && s[i + 1] == '/') {
            s = s + i + 1;
            break;
        }
    }
    if (s[0] == '/')
        s++;
    if (upcase(s[0] & 255) == 'D' &&
        upcase(s[1] & 255) == 'E' &&
        upcase(s[2] & 255) == 'V' && s[3] == '/')
        s = s + 4;
    n = 0;
    for (i = 0; s[i]; i++) {
        if (s[i] == ':' && s[i + 1] == 0)
            break;
        if (s[i] == '/' || s[i] == ':')
            return -1;
        if (n >= 15)
            return -1;
        devname[n++] = upcase(s[i] & 255);
    }
    devname[n] = 0;
    return n > 0 ? 0 : -1;
}

/* Build the child argument string from tokens
 * argv[from..argc) with an optional fixed prefix
 * (already containing any -v).  Returns 0 ok,
 * -1 too long. */
static int build_args(char *prefix, int argc,
                      char **argv, int from)
{
    int i;
    int n;
    n = 0;
    argstr[0] = 0;
    if (prefix != NULL) {
        for (i = 0; prefix[i]; i++) {
            if (n >= 126)
                return -1;
            argstr[n++] = prefix[i];
        }
    }
    for (i = from; i < argc; i++) {
        int j;
        if (n > 0) {
            if (n >= 126)
                return -1;
            argstr[n++] = ' ';
        }
        for (j = 0; argv[i][j]; j++) {
            if (n >= 126)
                return -1;
            argstr[n++] = argv[i][j];
        }
    }
    argstr[n] = 0;
    return 0;
}

static char *verb_prefix(char *rest)
{
    /* small static buffer: "[-v] rest" */
    static char buf[32];
    int i;
    int n;
    n = 0;
    if (verbose) {
        buf[n++] = '-';
        buf[n++] = 'v';
        if (rest[0])
            buf[n++] = ' ';
    }
    for (i = 0; rest[i] && n < 31; i++)
        buf[n++] = rest[i];
    buf[n] = 0;
    return buf;
}

/* Delegate to a child command; propagate its exit
 * code (127 = not found).  A refused launch
 * (rexec -1: no EMM pool / PATHRUN, or the line
 * does not fit ARGBUF) is an error here. */
static int delegate(char *child)
{
    int r;
    r = rexec_run("DVCT", child, argstr);
    if (r < 0) {
        out_s("DEVCTRL: CANNOT RUN ");
        out_s(child);
        out_line(" (EMM/PATHRUN?)");
        return 1;
    }
    return r;
}

static int delegate_args(char *child, char *prefix,
                         int argc, char **argv,
                         int from)
{
    if (build_args(prefix, argc, argv, from) != 0) {
        out_line("DEVCTRL: ARGUMENTS TOO LONG");
        return 1;
    }
    return delegate(child);
}

static int err_sub(char *valid)
{
    out_s("DEVCTRL: /DEV/");
    out_s(devname);
    out_s(": UNKNOWN SUBCOMMAND, USE ");
    out_line(valid);
    return 1;
}

static void banner(void)
{
    out_line("DEVCTRL (UNIFIED DEVICE CONTROL)");
}

static void usage(void)
{
    banner();
    out_line("USAGE: DEVCTRL [list|-l|-V|-h]");
    out_line("       DEVCTRL [-v] /dev/<name> <sub> [args...]");
    out_line("  NAME: MT0 FS1T AUX LO0 FD0 RD0 RD1 HD0");
    out_line("        MM0 EM0 EM1 GR0 SG0 SYS NULL ZERO");
    out_line("        CON MML, OR A DRIVER NAME (USE)");
    out_line("  NO SUBCOMMAND = status/info");
}

static void list_devices(void)
{
    banner();
    out_line("/DEV/MT0   tape: rew ff stop eject play rec");
    out_line("           status list check eot fsf wtest (MT)");
    out_line("/DEV/FS1T  alias of MT0");
    out_line("/DEV/AUX   tape audio PCM: play rec stop info");
    out_line("/DEV/LO0   loop: bind [-r] FILE, unbind, status");
    out_line("/DEV/FD0   floppy volume: info (DD/COPY move data)");
    out_line("/DEV/RD0   RAMDISK 0: info");
    out_line("/DEV/RD1   RAMDISK 1: info");
    out_line("/DEV/HD0   SASI HDD volume: info (HDDRV driver)");
    out_line("/DEV/MM0   main memory (dd-mmap): info");
    out_line("/DEV/EM0   EMM memory (dd-mmap): info");
    out_line("/DEV/EM1   EMM memory 1 (dd-mmap): info");
    out_line("/DEV/GR0   GRAM store (dd-mmap): info");
    out_line("/DEV/SG0   unified segment view (dd-mmap): info");
    out_line("/DEV/SYS   runtime allocation (dd-mmap): info");
    out_line("/DEV/NULL  sink / instant EOF: info");
    out_line("/DEV/ZERO  zero stream: info");
    out_line("/DEV/CON   console: info");
    out_line("/DEV/MML   MML play sink: info (MMLDRV driver)");
    out_line("DRIVERS    RMM BLINK KEYMON HOOKSV JCON IME");
    out_line("           HDDRV MMLDRV SEDRV GTLEDIT:");
    out_line("           install [args], stop, detach, status");
}

/* ---- MT0 / FS1T: everything to MT ---- */
static char *mt_subs[] = {
    "rew", "rewind", "ff", "stop", "eject",
    "offline", "play", "rec", "status", "list",
    "check", "eot", "fsf", "wtest", NULL
};

static int do_mt(int argc, char **argv, int sub)
{
    int i;
    if (sub >= argc || eq_ci(argv[sub], "info"))
        return delegate_args("MT",
                             verb_prefix("status"),
                             argc, argv, argc);
    for (i = 0; mt_subs[i] != NULL; i++)
        if (eq_ci(argv[sub], mt_subs[i]))
            return delegate_args("MT",
                                 verb_prefix(""),
                                 argc, argv, sub);
    return err_sub("rew/ff/stop/eject/play/rec/"
                   "status/list/check/eot/fsf/wtest");
}

/* ---- AUX: transport to MT, info here ---- */
static int do_aux(int argc, char **argv, int sub)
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

/* ---- LO0: to USELOOP ---- */
static int do_lo0(int argc, char **argv, int sub)
{
    if (sub >= argc || eq_ci(argv[sub], "status") ||
        eq_ci(argv[sub], "info"))
        return delegate_args("USELOOP",
                             verb_prefix("LO0:"),
                             argc, argv, argc);
    if (eq_ci(argv[sub], "bind")) {
        /* bind [-r] FILE / bind FILE [-r]:
         * USELOOP takes [-v] [-r] LO0: FILE */
        int i;
        int ro;
        int file;
        ro = 0;
        file = -1;
        for (i = sub + 1; i < argc; i++) {
            if (eq_ci(argv[i], "-r"))
                ro = 1;
            else if (file < 0)
                file = i;
            else
                return err_sub("bind [-r] FILE");
        }
        if (file < 0) {
            out_line("DEVCTRL: /DEV/LO0 bind NEEDS FILE");
            return 1;
        }
        return delegate_args("USELOOP",
                             verb_prefix(ro ? "-r LO0:"
                                            : "LO0:"),
                             argc, argv, file);
    }
    if (eq_ci(argv[sub], "unbind") ||
        eq_ci(argv[sub], "detach"))
        return delegate_args("USELOOP",
                             verb_prefix("-d LO0:"),
                             argc, argv, argc);
    return err_sub("bind/unbind/status");
}

/* ---- drivers: to USE ---- */
static char *drivers[] = {
    "RMM", "BLINK", "KEYMON", "HOOKSV", "JCON",
    "IME", "HDDRV", "MMLDRV", "SEDRV", "GTLEDIT",
    NULL
};

static int is_driver(void)
{
    int i;
    for (i = 0; drivers[i] != NULL; i++)
        if (eq_ci(devname, drivers[i]))
            return 1;
    return 0;
}

static int do_driver(int argc, char **argv, int sub)
{
    char pre[32];
    int i;
    int n;
    if (sub >= argc || eq_ci(argv[sub], "status") ||
        eq_ci(argv[sub], "info") ||
        eq_ci(argv[sub], "list"))
        /* USE has no per-driver query: the whole
         * registry list is the status (documented
         * empty cell, docs/programs/devctrl.md). */
        return delegate_args("USE", "-l",
                             argc, argv, argc);
    if (eq_ci(argv[sub], "install") ||
        eq_ci(argv[sub], "start") ||
        eq_ci(argv[sub], "on")) {
        n = 0;
        if (verbose) {
            pre[n++] = '-';
            pre[n++] = 'v';
            pre[n++] = ' ';
        }
        for (i = 0; devname[i] && n < 30; i++)
            pre[n++] = devname[i];
        pre[n] = 0;
        return delegate_args("USE", pre, argc, argv,
                             sub + 1);
    }
    if (eq_ci(argv[sub], "stop") ||
        eq_ci(argv[sub], "off") ||
        eq_ci(argv[sub], "detach") ||
        eq_ci(argv[sub], "uninstall")) {
        n = 0;
        if (verbose) {
            pre[n++] = '-';
            pre[n++] = 'v';
            pre[n++] = ' ';
        }
        pre[n++] = '-';
        pre[n++] = (eq_ci(argv[sub], "stop") ||
                    eq_ci(argv[sub], "off")) ? 's'
                                              : 'u';
        pre[n++] = ' ';
        for (i = 0; devname[i] && n < 30; i++)
            pre[n++] = devname[i];
        pre[n] = 0;
        return delegate_args("USE", pre, argc, argv,
                             argc);
    }
    return err_sub("install/stop/detach/status");
}

/* ---- static-info devices ---- */
struct static_dev {
    char *name;
    int drv;            /* MINFO drive or -1 */
    char *desc;
    char *hint;
};

static struct static_dev static_devs[] = {
    { "FD0", 0, "FLOPPY VOLUME, RAW 256B SECTORS",
      "DATA: DD/COPY; FILES: DIR/COPY" },
    { "RD0", 1, "RAMDISK 0 VOLUME, RAW 256B SECTORS",
      "DATA: DD/COPY; RESIZE: SEE TOS-DISK DOC" },
    { "RD1", 2, "RAMDISK 1 VOLUME, RAW 256B SECTORS",
      "DATA: DD/COPY" },
    { "HD0", -1, "SASI HDD VOLUME, RAW 256B SECTORS",
      "DRIVER: DEVCTRL HDDRV install; DATA: DD" },
    { "MM0", -1, "MAIN MEMORY 64KB (DD-MMAP)",
      "LEDGER: DDMAP dir MM0:" },
    { "EM0", -1, "EMM MEMORY (DD-MMAP)",
      "LEDGER: DDMAP dir EM0:" },
    { "EM1", -1, "EMM MEMORY 1 (DD-MMAP)",
      "LEDGER: DDMAP dir EM1:" },
    { "GR0", -1, "GRAM STORE (DD-MMAP)",
      "LEDGER: DDMAP dir GR0:" },
    { "SG0", -1, "UNIFIED SEGMENT VIEW (DD-MMAP)",
      "LEDGER: DDMAP dir SG0:" },
    { "SYS", -1, "RUNTIME ALLOCATION (DD-MMAP)",
      "ALLOC: DDMAP alloc SYS:NAME BLOCKS" },
    { "NULL", -1, "SINK, READ IS INSTANT EOF",
      "USE AS A FILE: CAT /DEV/NULL" },
    { "ZERO", -1, "INFINITE ZERO STREAM, SINK",
      "USE AS A FILE: DD if=/DEV/ZERO ..." },
    { "CON", -1, "CONSOLE, KEYIN/CONOUT",
      "USE AS A FILE: /DEV/CON" },
    { "MML", -1, "MML TEXT SINK, PLAYS ON CLOSE",
      "DRIVER: DEVCTRL MMLDRV install" },
    { NULL, -1, NULL, NULL }
};

static int do_static(struct static_dev *d, int argc,
                     char **argv, int sub)
{
    if (sub < argc && !eq_ci(argv[sub], "info") &&
        !eq_ci(argv[sub], "status")) {
        out_s("DEVCTRL: /DEV/");
        out_s(devname);
        out_s(" HAS NO ");
        out_s(argv[sub]);
        out_line(" OPERATION");
        out_s("  ");
        out_line(d->hint);
        return 1;
    }
    out_s("/DEV/");
    out_s(devname);
    out_s(": ");
    out_line(d->desc);
    if (d->drv >= 0) {
        if (rx_minfo(d->drv, minfobuf) == 0) {
            int total;
            int dstart;
            total = (minfobuf[10] & 255) +
                    (minfobuf[11] & 255) * 256;
            dstart = (minfobuf[8] & 255) +
                     (minfobuf[9] & 255) * 256;
            out_s("  BLOCKS ");
            out_num(total);
            out_s(" DATA-START ");
            out_num(dstart);
            out_s(" DESC-GEN ");
            out_num(minfobuf[4] & 255);
            out_s(" FLAGS ");
            out_num(minfobuf[14] & 255);
            out_nl();
        } else {
            out_line("  MINFO: NO READABLE VOLUME");
        }
    }
    out_s("  ");
    out_line(d->hint);
    return 0;
}

static int run_main(int argc, char **argv)
{
    int i;
    verbose = 0;
    i = 0;
    while (i < argc && is_verb(argv[i])) {
        verbose = 1;
        i++;
    }
    if (i >= argc) {
        list_devices();
        return 0;
    }
    if (eq_exact(argv[i], "-V") ||
        eq_ci(argv[i], "--version")) {
        banner();
        return 0;
    }
    if (eq_ci(argv[i], "-h") ||
        eq_ci(argv[i], "--help")) {
        usage();
        return 0;
    }
    if (eq_ci(argv[i], "list") || eq_ci(argv[i], "-l")) {
        list_devices();
        return 0;
    }
    if (argv[i][0] == '-') {
        out_s("DEVCTRL: UNKNOWN OPTION ");
        out_line(argv[i]);
        usage();
        return 1;
    }
    if (norm_dev(argv[i]) != 0) {
        out_s("DEVCTRL: BAD DEVICE NAME ");
        out_line(argv[i]);
        return 1;
    }
    i++;                /* subcommand index */
    if (i < argc && is_verb(argv[i])) {
        verbose = 1;
        i++;
    }
    if (eq_ci(devname, "MT0") || eq_ci(devname, "FS1T"))
        return do_mt(argc, argv, i);
    if (eq_ci(devname, "AUX"))
        return do_aux(argc, argv, i);
    if (eq_ci(devname, "LO0"))
        return do_lo0(argc, argv, i);
    if (is_driver())
        return do_driver(argc, argv, i);
    {
        int k;
        for (k = 0; static_devs[k].name != NULL; k++)
            if (eq_ci(devname, static_devs[k].name))
                return do_static(&static_devs[k],
                                 argc, argv, i);
    }
    out_s("DEVCTRL: UNKNOWN DEVICE /DEV/");
    out_line(devname);
    out_line("  DEVCTRL list SHOWS THE DEVICES");
    return 1;
}

int main(int argc, char **argv)
{
    int r;
    int i;
    /* CFILER precedent: save the shell front cells
     * at entry and restore them before exit, or
     * the child run zeroes them and the shell's
     * front restore on return goes wrong
     * (docs/programs/cfiler.md). */
    rexec_front_save();
    for (r = 0; r < 13; r++)
        lastprog[r] = __cc_peek(LASTPROG + r);
    r = run_main(argc, argv);
    for (i = 0; i < 13; i++)
        __cc_poke(LASTPROG + i, lastprog[i] & 255);
    rexec_front_restore();
    return r;
}
