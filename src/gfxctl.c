/* gfxctl.c - GFXCTL: device-control face of the
 * B20 font / text-display / graphic drivers
 * (.GFXDRV pool module, SYS_FONT 92h / SYS_TDISP
 * 64h / SYS_GRF_DRAW 72h; docs/programs/gfxdrv.md).
 *
 * Why a separate small program: DEVCTRL is about
 * 24 KB at 0x4000, so its body covers the 0x9000
 * pool seat -- loading .GFXDRV from inside DEVCTRL
 * would overwrite DEVCTRL itself, and a driver
 * installed beforehand is overwritten by DEVCTRL's
 * own load.  DEVCTRL therefore delegates
 * /dev/font, /dev/tdisp and /dev/gfx here through
 * the returning-exec library (the MT/USE shape);
 * GFXCTL ends below 0x9000, loads .GFXDRV itself
 * when the seat magic is absent, and answers.
 * The seat contents do not survive the DEVCTRL
 * snapshot restore, so a persistent install is
 * GFXSET (or USE GFXSET) from the shell; the font
 * state / user gaiji cells outside the seat do
 * survive, so settings made here persist.
 *
 * Usage (argv carries no program name):
 *   GFXCTL [-v] FONT|TDISP|GFX [sub...]
 *   GFXCTL            install + GFX.CFG (GFXSET form)
 *   GFXCTL -V         banner only
 * Exit code 0 success, 1 refusal / not found,
 * 2 usage.  Output through __cc_conout, no stdio. */
#include "rexec.h"
#include "string.h"

int __cc_conout(int c);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);

int verbose;
char devname[16];

void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++)
        __cc_conout(s[i] & 255);
}

void out_nl(void)
{
    out_s("\r\n");
}

void out_line(char *s)
{
    out_s(s);
    out_nl();
}

void out_num(int v)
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

int eq_ci(char *a, char *b)
{
    int i;
    for (i = 0; a[i] && b[i]; i++)
        if (upcase(a[i] & 255) != upcase(b[i] & 255))
            return 0;
    return a[i] == b[i];
}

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

int err_sub(char *valid)
{
    out_s("GFXCTL: ");
    out_s(devname);
    out_s(": UNKNOWN SUBCOMMAND, USE ");
    out_line(valid);
    return 1;
}

/* ---- FONT / TDISP / GFX: B20 drivers (2026-12-26)
 * The font driver, text-display driver and graphic
 * driver live in the .GFXDRV pool module; installing
 * it (GFXSET) adds SYS_FONT 92h / SYS_TDISP 64h /
 * SYS_GRF_DRAW 72h to the system-call layer, and
 * these DEVCTRL faces are their device-control form.
 * Absent driver = the defined failure, reported
 * with the install hint. */
int rx_gfx(int num, int fn, char *pb);
int rx_load(char *name);
static void gfx_config_apply(void);
static char gfx_pb[16];
static char gfx_gbuf[8];

static int gfx_absent(void)
{
    out_line("GFXCTL: GFXDRV NOT INSTALLED");
    out_line("  INSTALL: GFXSET (OR DEVCTRL /dev/gfx install)");
    return 1;
}

static void out_hex2(int v)
{
    char *d;
    d = "0123456789ABCDEF";
    out_s(" ");
    /* two digits through a tiny buffer */
    {
        char b[3];
        b[0] = d[(v >> 4) & 15];
        b[1] = d[v & 15];
        b[2] = 0;
        out_s(b);
    }
}

/* Font ids: family + height class * 4 (families
 * ANK/MISAKI8/MISAKI16/GAIJI, heights 8/12/16 giving
 * 25/16/12 rows).  Names and bare numbers 0-11. */
static int font_id_of(char *s, int *out)
{
    int v;
    if (eq_ci(s, "ank") || eq_ci(s, "ank8"))
        *out = 0;
    else if (eq_ci(s, "misaki") || eq_ci(s, "misaki8"))
        *out = 1;
    else if (eq_ci(s, "misaki16"))
        *out = 2;
    else if (eq_ci(s, "gaiji") || eq_ci(s, "gaiji8"))
        *out = 3;
    else if (eq_ci(s, "ank12"))
        *out = 4;
    else if (eq_ci(s, "misaki8x12"))
        *out = 5;
    else if (eq_ci(s, "misaki12") ||
             eq_ci(s, "misaki16x12"))
        *out = 6;
    else if (eq_ci(s, "gaiji12"))
        *out = 7;
    else if (eq_ci(s, "ank16"))
        *out = 8;
    else if (eq_ci(s, "misaki8x16"))
        *out = 9;
    else if (eq_ci(s, "misaki1616") ||
             eq_ci(s, "misaki16x16"))
        *out = 10;
    else if (eq_ci(s, "gaiji16"))
        *out = 11;
    else if (parse_num(s, &v) == 0 && v <= 11)
        *out = v;
    else
        return 1;
    return 0;
}

static char *font_name_of(int id)
{
    if (id == 1)
        return "MISAKI8";
    if (id == 2)
        return "MISAKI16";
    if (id == 3)
        return "GAIJI8";
    if (id == 4)
        return "ANK12";
    if (id == 5)
        return "MISAKI8X12";
    if (id == 6)
        return "MISAKI16X12";
    if (id == 7)
        return "GAIJI12";
    if (id == 8)
        return "ANK16";
    if (id == 9)
        return "MISAKI8X16";
    if (id == 10)
        return "MISAKI16X16";
    if (id == 11)
        return "GAIJI16";
    return "ANK8";
}

int do_font(int argc, char **argv, int sub)
{
    int id;
    int ku;
    int ten;
    int i;
    if (sub >= argc || eq_ci(argv[sub], "info") ||
        eq_ci(argv[sub], "status")) {
        if (rx_gfx(0x92, 1, gfx_pb) >= 256)
            return gfx_absent();
        out_s("/DEV/FONT: ");
        out_s(font_name_of(gfx_pb[0] & 255));
        out_s(" CELL ");
        out_num(gfx_pb[1] & 255);
        out_s("x");
        out_num(gfx_pb[2] & 255);
        out_nl();
        out_line("  set ank|misaki|misaki16|gaiji[12|16], glyph KU TEN,");
        out_line("  gaiji get|set CODE [HEX16], reset");
        return 0;
    }
    if (eq_ci(argv[sub], "set")) {
        if (sub + 1 >= argc ||
            font_id_of(argv[sub + 1], &id) != 0)
            return err_sub("set ank|misaki|misaki16|gaiji[12|16]");
        gfx_pb[0] = id;
        if (rx_gfx(0x92, 0, gfx_pb) >= 256)
            return gfx_absent();
        return 0;
    }
    if (eq_ci(argv[sub], "reset")) {
        if (rx_gfx(0x92, 5, gfx_pb) >= 256)
            return gfx_absent();
        return 0;
    }
    if (eq_ci(argv[sub], "glyph")) {
        if (sub + 2 >= argc ||
            parse_num(argv[sub + 1], &ku) != 0 ||
            parse_num(argv[sub + 2], &ten) != 0)
            return err_sub("glyph KU TEN");
        gfx_pb[4] = ku;
        gfx_pb[5] = ten;
        gfx_pb[6] = (int)gfx_gbuf & 255;
        gfx_pb[7] = ((int)gfx_gbuf >> 8) & 255;
        if (rx_gfx(0x92, 2, gfx_pb) >= 256) {
            out_line("DEVCTRL: /DEV/FONT glyph UNAVAILABLE");
            out_line("  (ANK HAS NO READ PORT; MISAKI8/GAIJI8");
            out_line("   NEED THE LIVE EMM FONT: JCON/MDV)");
            return 1;
        }
        out_s("GLYPH");
        for (i = 0; i < 8; i++)
            out_hex2(gfx_gbuf[i] & 255);
        out_nl();
        return 0;
    }
    if (eq_ci(argv[sub], "gaiji")) {
        if (sub + 2 >= argc ||
            parse_num(argv[sub + 2], &ten) != 0)
            return err_sub("gaiji get|set CODE [HEX16]");
        gfx_pb[5] = ten;
        gfx_pb[6] = (int)gfx_gbuf & 255;
        gfx_pb[7] = ((int)gfx_gbuf >> 8) & 255;
        if (eq_ci(argv[sub + 1], "get")) {
            if (rx_gfx(0x92, 4, gfx_pb) >= 256)
                return gfx_absent();
            out_s("GAIJI");
            for (i = 0; i < 8; i++)
                out_hex2(gfx_gbuf[i] & 255);
            out_nl();
            return 0;
        }
        if (eq_ci(argv[sub + 1], "set")) {
            char *h;
            if (sub + 3 >= argc)
                return err_sub("gaiji set CODE HEX16");
            h = argv[sub + 3];
            for (i = 0; i < 16; i++) {
                int c;
                c = h[i] & 255;
                if (c >= '0' && c <= '9')
                    c = c - '0';
                else if (c >= 'a' && c <= 'f')
                    c = c - 'a' + 10;
                else if (c >= 'A' && c <= 'F')
                    c = c - 'A' + 10;
                else
                    return err_sub("gaiji set CODE HEX16");
                if ((i & 1) == 0)
                    gfx_gbuf[i / 2] = c << 4;
                else
                    gfx_gbuf[i / 2] |= c;
            }
            if (h[16] != 0)
                return err_sub("gaiji set CODE HEX16");
            if (rx_gfx(0x92, 3, gfx_pb) >= 256)
                return gfx_absent();
            return 0;
        }
        return err_sub("gaiji get|set CODE [HEX16]");
    }
    return err_sub("info/set/glyph/gaiji/reset");
}

int do_tdisp(int argc, char **argv, int sub)
{
    int cols;
    int rows;
    if (sub >= argc || eq_ci(argv[sub], "info") ||
        eq_ci(argv[sub], "status")) {
        if (rx_gfx(0x64, 0, gfx_pb) >= 256)
            return gfx_absent();
        out_s("/DEV/TDISP: ");
        out_num(gfx_pb[0] & 255);
        out_s("x");
        out_num(gfx_pb[1] & 255);
        out_s(" CHARS, CELL ");
        out_num(gfx_pb[2] & 255);
        out_s("x");
        out_num(gfx_pb[3] & 255);
        out_nl();
        out_line("  set COLS [ROWS]  (40|80, ROWS 25|16|12)");
        return 0;
    }
    if (eq_ci(argv[sub], "set")) {
        rows = 0;
        if (sub + 1 >= argc ||
            parse_num(argv[sub + 1], &cols) != 0)
            return err_sub("set COLS [ROWS]");
        if (sub + 2 < argc &&
            parse_num(argv[sub + 2], &rows) != 0)
            return err_sub("set COLS [ROWS]");
        gfx_pb[0] = cols;
        gfx_pb[1] = rows;
        if (rx_gfx(0x64, 1, gfx_pb) >= 256) {
            out_line("GFXCTL: TDISP set REFUSED");
            out_line("  (COLS 40|80, ROWS 25|16|12; DRIVER INSTALLED?)");
            return 1;
        }
        return 0;
    }
    return err_sub("info/set");
}

int do_gfx(int argc, char **argv, int sub)
{
    if (sub >= argc || eq_ci(argv[sub], "info") ||
        eq_ci(argv[sub], "status")) {
        if (rx_gfx(0x64, 0, gfx_pb) >= 256)
            return gfx_absent();
        out_s("/DEV/GFX: GRAPHIC PLANE ");
        out_num((gfx_pb[0] & 255) * 8);
        out_line("x200, DRIVER .GFXDRV AT 9000H");
        out_line("  install/stop/clear/show/hide");
        out_line("  DRAW: SYS_GRF_DRAW 72H (LINE/RECT/FILL/");
        out_line("        ELLIPSE/MOVE/ROTATE/TEXT/GLYPH)");
        return 0;
    }
    if (eq_ci(argv[sub], "install") ||
        eq_ci(argv[sub], "start") ||
        eq_ci(argv[sub], "on")) {
        /* Load .GFXDRV and apply GFX.CFG (load
         * 0x6000), the GFXSET install contract.
         * GFXCTL ends below the 0x9000 seat, so the
         * load does not overwrite this program. */
        if (rx_load(".GFXDRV   ") != 0) {
            out_line("GFXCTL: .GFXDRV NOT FOUND");
            return 1;
        }
        if (rx_load("GFX.CFG   ") == 0)
            gfx_config_apply();
        if (verbose)
            out_line("GFXDRV INSTALLED (SYS 64H/72H/92H)");
        return 0;
    }
    if (eq_ci(argv[sub], "stop") ||
        eq_ci(argv[sub], "off") ||
        eq_ci(argv[sub], "detach")) {
        __cc_poke(0x9000, 0);
        __cc_poke(0x9001, 0);
        return 0;
    }
    if (eq_ci(argv[sub], "clear")) {
        if (rx_gfx(0x70, 0, gfx_pb) >= 256)
            return gfx_absent();
        return 0;
    }
    if (eq_ci(argv[sub], "show")) {
        if (rx_gfx(0x60, 1, gfx_pb) >= 256)
            return gfx_absent();
        return 0;
    }
    if (eq_ci(argv[sub], "hide")) {
        if (rx_gfx(0x60, 0, gfx_pb) >= 256)
            return gfx_absent();
        return 0;
    }
    return err_sub("info/install/stop/clear/show/hide");
}

/* GFX.CFG at 0x6000 (rx_load recorded address):
 * FONT=/COLS=/ROWS= decimal lines, the GFXSET
 * config contract.  Best effort, unknown keys
 * ignored. */
static int cfg_num(int at)
{
    int v;
    v = 0;
    while (__cc_peek(at) >= '0' &&
           __cc_peek(at) <= '9') {
        v = v * 10 + (__cc_peek(at) - '0');
        at++;
    }
    return v;
}

static int cfg_key(int at, char *key)
{
    int i;
    for (i = 0; key[i]; i++)
        if (__cc_peek(at + i) != key[i])
            return 0;
    return 1;
}

static void gfx_config_apply(void)
{
    int at;
    int cols;
    int rows;
    cols = 0;
    rows = 0;
    for (at = 0x6000; at < 0x6200; at++) {
        int c;
        c = __cc_peek(at);
        if (c == 0)
            break;
        if (at != 0x6000 && __cc_peek(at - 1) != 10)
            continue;
        if (cfg_key(at, "FONT=")) {
            gfx_pb[0] = cfg_num(at + 5);
            rx_gfx(0x92, 0, gfx_pb);
        } else if (cfg_key(at, "COLS="))
            cols = cfg_num(at + 5);
        else if (cfg_key(at, "ROWS="))
            rows = cfg_num(at + 5);
    }
    if (cols != 0 || rows != 0) {
        gfx_pb[0] = cols;   /* 0 = keep */
        gfx_pb[1] = rows;
        rx_gfx(0x64, 1, gfx_pb);
    }
}

/* Load .GFXDRV when the seat magic is absent, so
 * every face works whether or not GFXSET ran. */
static int ensure_driver(void)
{
    if (__cc_peek(0x9000) == 'G' &&
        __cc_peek(0x9001) == 'F')
        return 0;
    if (rx_load(".GFXDRV   ") != 0)
        return 1;
    return 0;
}

int main(int argc, char **argv)
{
    int i;
    int sub;
    verbose = 0;
    i = 0;
    if (i < argc && argv[i][0] == '-' &&
        argv[i][1] == 'V' && argv[i][2] == 0) {
        out_line("GFXCTL 1.0 (B20 FONT/TDISP/GFX)");
        return 0;
    }
    if (i < argc && eq_ci(argv[i], "-v")) {
        verbose = 1;
        i++;
    }
    if (i >= argc) {
        /* install form, like GFXSET */
        if (rx_load(".GFXDRV   ") != 0) {
            out_line("GFXCTL: .GFXDRV NOT FOUND");
            return 1;
        }
        if (rx_load("GFX.CFG   ") == 0)
            gfx_config_apply();
        if (verbose)
            out_line("GFXDRV INSTALLED (SYS 64H/72H/92H)");
        return 0;
    }
    {
        int j;
        for (j = 0; j < 15 && argv[i][j]; j++)
            devname[j] = upcase(argv[i][j] & 255);
        devname[j] = 0;
    }
    sub = i + 1;
    if (!eq_ci(devname, "FONT") &&
        !eq_ci(devname, "TDISP") &&
        !eq_ci(devname, "GFX")) {
        out_line("USAGE: GFXCTL [-v] FONT|TDISP|GFX [sub...]");
        return 2;
    }
    if (ensure_driver() != 0) {
        out_line("GFXCTL: .GFXDRV NOT FOUND");
        return 1;
    }
    if (eq_ci(devname, "FONT"))
        return do_font(argc, argv, sub);
    if (eq_ci(devname, "TDISP"))
        return do_tdisp(argc, argv, sub);
    return do_gfx(argc, argv, sub);
}
