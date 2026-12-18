/* rgedit.c - RGEDIT: RGCS-series editor set
 * for the VSHOOT tool data file VSDATA.
 * Novel ep.25: the protagonist writes map /
 * scenario / music editors in WICS for the
 * vertical shooter; the map-chip and
 * sound-effect editors are the user's added
 * pair (taste).  This implementation is C
 * (the language judgment is recorded in
 * docs/programs/rgedit.md); the five modes
 * share one file so every section VSHOOT
 * reads has exactly one editor that writes
 * it, and vice versa.
 *
 * Usage (82 argument convention):
 *   RGEDIT MAP|SCEN|CHIP|SE|MUSIC [NAME]
 *       interactive edit of NAME (default
 *       VSDATA; a missing file starts from
 *       the built-in defaults, unsaved)
 *   RGEDIT NEW [NAME]   write defaults, silent
 *   RGEDIT SHOW [NAME]  dump the file as text
 *   RGEDIT TEST [NAME]  self-check round trip
 *                       (default file VSTEST)
 *   RGEDIT -V           banner only
 * Argument forms run to completion with no
 * interactive input; only the five editor
 * modes are interactive. */
#include "rgedit.h"

static int upcase(int c)
{
    if (c >= 'a' && c <= 'z')
        return c - 32;
    return c;
}

static int word_eq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && upcase(a[i]) == b[i])
        i++;
    return a[i] == 0 && b[i] == 0;
}

static void copy_name(char *s)
{
    int i;
    for (i = 0; i < 15 && s[i]; i++)
        vs_name[i] = upcase(s[i]);
    vs_name[i] = 0;
}

static int usage(void)
{
    rg_out("USAGE: RGEDIT MAP|SCEN|CHIP|SE|MUSIC [NAME]\r\n");
    rg_out("       RGEDIT NEW|SHOW|TEST [NAME] / -V\r\n");
    return 1;
}

int main(int argc, char **argv)
{
    int mode, r;
    if (argc >= 1 && argv[0][0] == '-' &&
        (((argv[0][1] == 'V' || argv[0][1] == 'v') &&
          argv[0][2] == 0) ||
         (argv[0][1] == '-' && argv[0][2] == 'v'))) {
        rg_out("RGEDIT - RGCS EDITOR SET FOR VSDATA\r\n");
        return 0;
    }
    if (argc < 1 || argc > 2)
        return usage();
    copy_name(argc == 2 ? argv[1] : "VSDATA");
    if (word_eq(argv[0], "NEW")) {
        vs_defaults();
        if (!vs_save(vs_name)) {
            rg_out("RGEDIT: SAVE FAILED\r\n");
            return 1;
        }
        return 0;               /* silent */
    }
    if (word_eq(argv[0], "TEST")) {
        if (argc == 1)
            copy_name("VSTEST");
        return rg_test(vs_name);
    }
    mode = -1;
    if (word_eq(argv[0], "MAP"))
        mode = 0;
    else if (word_eq(argv[0], "SCEN"))
        mode = 1;
    else if (word_eq(argv[0], "CHIP"))
        mode = 2;
    else if (word_eq(argv[0], "SE"))
        mode = 3;
    else if (word_eq(argv[0], "MUSIC"))
        mode = 4;
    else if (word_eq(argv[0], "SHOW"))
        mode = 5;
    if (mode < 0)
        return usage();
    r = vs_load(vs_name);
    if (r < 0) {
        rg_out("RGEDIT: NOT VSDATA FORMAT\r\n");
        return 1;
    }
    if (r == 0) {
        if (mode == 5) {
            rg_out("RGEDIT: NO SUCH FILE\r\n");
            return 1;
        }
        vs_defaults();          /* new file, unsaved */
    }
    if (mode == 0)
        return ed_map();
    if (mode == 1)
        return ed_scen();
    if (mode == 2)
        return ed_chip();
    if (mode == 3)
        return ed_se();
    if (mode == 4)
        return ed_music();
    return rg_show();
}
