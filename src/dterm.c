/* dterm.c - DTERM: dumb terminal over the
 * serial line (load 0x4000, ddmap.d88).
 * User request 2026-12-19 (dumb terminal over
 * serial/PPP; SSH is out of reach on 8-bit), on
 * the /DEV/SE + /DEV/PTY base landed
 * 2026-12-25.  Reproduction-side seasoning: the
 * novel does not specify it.
 *
 * Local keyboard/screen (/DEV/CON face: INKEY /
 * CONOUT) is wired straight to the serial line
 * (/DEV/SE face: SIN / SOUT / SPOLL, IOCS
 * 28-30, .SEROVL on demand).  The reverse
 * direction (operating TapeOS from an external
 * terminal) is DEVCTRL /dev/pty bind se.
 *
 * Escape (user request 2026-12-25: logged into
 * Debian, start the receiving command there,
 * drop out of DTERM to a local command line,
 * run the sending command, come back): Ctrl-]
 * no longer exits at once; it opens a local
 * escape prompt (the telnet shape) while the
 * serial session stays up.  At the prompt:
 *   <Enter> / c   back to the terminal
 *   !cmd args     run a local command, then back
 *   cmd args      same (e.g. sxfer send ...)
 *   e             toggle local echo
 *   ]             send a literal Ctrl-] to the line
 *   ?             help
 *   q             quit DTERM
 * A leading ! forces a local command, so a
 * program named e/q/c/help stays reachable.
 * The child runs through the returning-exec
 * library (src/rexec.h, the DEVCTRL/CFILER
 * precedent: EMM pool + PATHRUN required, flat
 * child at most 20479 bytes; SXFER fits), which
 * snapshots this image to an EMM extent and
 * restores it afterwards, so the echo setting
 * and the session survive the child.  Without
 * EMM/PATHRUN the launch is refused at the
 * prompt and the terminal itself keeps working.
 * While the prompt or a child runs, incoming
 * bytes are not displayed; the remote side is
 * expected to be waiting (a transfer peer
 * retries), exactly as with telnet's prompt.
 *
 * Run: G 4000 [-e] [-h] [-V]
 *   -e  local echo (default: remote echo)
 *   -h  usage
 *   -V  banner only
 * Every key except Ctrl-], ESC included, goes
 * to the line.  Received bytes are shown raw.
 * Exit code 0, or 1 for a bad argument / no
 * serial overlay (SPOLL carry set).  X1 only.
 * Output goes through __cc_conout directly, like
 * DEVCTRL, so no stdio is linked. */
#include "rexec.h"

int __cc_conout(int c);
int __inkey(void);
int __cc_keyin(void);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_spoll(void);   /* 1 ready, 0 none, -1 no .SEROVL */
int __cc_sin(void);
int __cc_sout(int c);

/* LASTPROG record (0E4C9h, spec 2.2): PATHRUN
 * rewrites it for the escape child, so without
 * saving it here a second G 4000 would rerun
 * the child (SXFER) instead of DTERM; the
 * DEVCTRL precedent.  Save at entry, restore
 * at exit, beside the rexec front cells. */
#define LASTPROG 0xE4C9
static char lastprog[13];

static int echo_on;
static char line[128];
static char name[32];

static void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++)
        __cc_conout(s[i] & 255);
}

static void out_line(char *s)
{
    out_s(s);
    out_s("\r\n");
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

static int eq(char *a, char *b)
{
    int i;
    for (i = 0; a[i] && b[i]; i++)
        if (a[i] != b[i])
            return 0;
    return a[i] == b[i];
}

/* case-insensitive equality, for prompt words */
static int eq_ci(char *a, char *b)
{
    int i;
    int x;
    int y;
    for (i = 0; a[i] && b[i]; i++) {
        x = a[i] & 255;
        y = b[i] & 255;
        if (x >= 'a' && x <= 'z')
            x = x - 32;
        if (y >= 'a' && y <= 'z')
            y = y - 32;
        if (x != y)
            return 0;
    }
    return a[i] == b[i];
}

static void esc_help(void)
{
    out_line("DTERM ESCAPE:");
    out_line("  <ENTER>/C  BACK TO TERMINAL");
    out_line("  !CMD ARGS  RUN LOCAL COMMAND");
    out_line("  CMD ARGS   SAME (SXFER ...)");
    out_line("  E          TOGGLE LOCAL ECHO");
    out_line("  ]          SEND CTRL-] TO LINE");
    out_line("  ?          THIS HELP");
    out_line("  Q          QUIT DTERM");
}

/* Run one local command through rexec and
 * report the outcome.  Returns 1 when the child
 * ran (resume the terminal), 0 when the launch
 * was refused (stay at the prompt). */
static int esc_run(char *cmd)
{
    int i;
    int r;
    char *args;
    i = 0;
    while (cmd[i] && cmd[i] != ' ' && i < 31) {
        name[i] = cmd[i];
        i++;
    }
    name[i] = 0;
    args = cmd + i;
    while (*args == ' ')
        args++;
    r = rexec_run("DTRM", name, args);
    if (r < 0) {
        out_s("DTERM: CANNOT RUN ");
        out_s(name);
        out_line(" (EMM/PATHRUN/ARGS?)");
        return 0;
    }
    out_s("DTERM: ");
    out_s(name);
    out_s(" EXIT ");
    out_num(r);
    out_line(", BACK");
    return 1;
}

/* Prompt line input: own KEYIN loop with echo
 * and backspace, not GETLIN, so escape commands
 * stay out of the shell history and the prompt
 * has no GTLEDIT editing.  (On xmil the first
 * character after Ctrl-] is eaten by the
 * harness/core Ctrl latch when keys are injected
 * by script; a sacrificial leading space in the
 * key script absorbs it.  A physical Ctrl key
 * release does not latch.) */
static void read_line(void)
{
    int n;
    int k;
    n = 0;
    for (;;) {
        k = __cc_keyin() & 255;
        if (k == 13 || k == 10) {
            out_s("\r\n");
            break;
        }
        if (k == 8 || k == 127) {
            if (n > 0) {
                n--;
                out_s("\b \b");
            }
            continue;
        }
        if (k < 32 || k >= 127)
            continue;
        if (n < 127) {
            line[n++] = k;
            __cc_conout(k);
        }
    }
    line[n] = 0;
}

/* The escape prompt.  Returns 1 to quit DTERM,
 * 0 to resume the terminal.  Help, echo toggle
 * and a refused launch stay at the prompt; a
 * child run resumes at once, which is the
 * transfer use case (escape, SXFER, back). */
static int escape(void)
{
    char *p;
    int force;
    out_s("\r\n");
    for (;;) {
        out_s("DTERM> ");
        read_line();
        p = line;
        while (*p == ' ')
            p++;
        force = 0;
        if (*p == '!') {
            force = 1;
            p++;
            while (*p == ' ')
                p++;
        }
        if (!*p) {
            if (force)
                esc_help();
            else
                return 0;
            continue;
        }
        if (!force) {
            if (eq_ci(p, "c") ||
                eq_ci(p, "continue") ||
                eq_ci(p, "resume"))
                return 0;
            if (eq_ci(p, "q") ||
                eq_ci(p, "quit") ||
                eq_ci(p, "exit"))
                return 1;
            if (eq(p, "?") || eq_ci(p, "help") ||
                eq_ci(p, "h")) {
                esc_help();
                continue;
            }
            if (eq_ci(p, "e") ||
                eq_ci(p, "echo")) {
                echo_on = !echo_on;
                out_s("DTERM: LOCAL ECHO ");
                out_line(echo_on ? "ON" : "OFF");
                continue;
            }
            if (eq(p, "]")) {
                __cc_sout(0x1d);
                return 0;
            }
        }
        if (esc_run(p))
            return 0;
    }
}

static int run_main(int argc, char **argv)
{
    int k;
    echo_on = 0;
    if (argc == 1) {
        if (eq(argv[0], "-e"))
            echo_on = 1;
        else if (eq(argv[0], "-h") ||
                 eq(argv[0], "--help")) {
            out_line("USAGE: DTERM [-e] [-h] [-V]");
            return 0;
        } else if (eq(argv[0], "-V") ||
                   eq(argv[0], "--version")) {
            out_line("DTERM - DUMB TERMINAL (SERIAL)");
            return 0;
        } else {
            out_line("USAGE: DTERM [-e] [-h] [-V]");
            return 1;
        }
    } else if (argc != 0) {
        out_line("USAGE: DTERM [-e] [-h] [-V]");
        return 1;
    }
    if (__cc_spoll() < 0) {
        out_line("DTERM: NO SERIAL (.SEROVL)");
        return 1;
    }
    out_line("DTERM: CTRL-] FOR ESCAPE PROMPT");
    for (;;) {
        if (__cc_spoll() > 0) {
            __cc_conout(__cc_sin() & 255);
            continue;
        }
        k = __inkey() & 255;
        if (!k)
            continue;
        if (k == 0x1d) {
            if (escape())
                return 0;
            continue;
        }
        __cc_sout(k);
        if (echo_on)
            __cc_conout(k);
    }
}

int main(int argc, char **argv)
{
    int r;
    int i;
    /* CFILER/DEVCTRL precedent: save the shell
     * front cells and LASTPROG at entry, restore
     * before exit, or the escape child run
     * leaves them pointing at the child. */
    rexec_front_save();
    for (i = 0; i < 13; i++)
        lastprog[i] = __cc_peek(LASTPROG + i);
    r = run_main(argc, argv);
    for (i = 0; i < 13; i++)
        __cc_poke(LASTPROG + i, lastprog[i] & 255);
    rexec_front_restore();
    return r;
}
