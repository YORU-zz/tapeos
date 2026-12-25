/* tiad2.c - TIAD commands and interactive
 * edit/run loops.  See src/tiad.h.
 * Argument form (82 convention) runs to
 * completion with no interactive input;
 * run/edit are explicit interactive modes:
 * Tab selects a visible pad, Enter decides
 * (input pads take input, buttons fire),
 * q quits, e/r switch edit/run, w saves. */
#include "tiad.h"

static char joinbuf[96];

static char *join_args(int argc, char **argv,
                       int from)
{
    int i;
    int o;
    int k;
    o = 0;
    for (i = from; i < argc; i++) {
        if (i > from && o < 95) {
            joinbuf[o] = ' ';
            o++;
        }
        k = 0;
        while (argv[i][k] && o < 95) {
            joinbuf[o] = argv[i][k];
            o++;
            k++;
        }
    }
    joinbuf[o] = 0;
    return joinbuf;
}

/* Split NAME.slot in place; returns pad index
 * or -1, slot pointer via out param. */
static int split_ref(char *ref, char **slot)
{
    int i;
    static char nm[NAMELEN];
    i = 0;
    while (ref[i] && ref[i] != '.')
        i++;
    if (ref[i] != '.')
        return -1;
    ref[i] = 0;
    td_ncpy(nm, ref, NAMELEN);
    *slot = &ref[i + 1];
    return td_find(nm);
}

static void show_slots(int i)
{
    static char *slots[30];
    static char buf[TEXTLEN];
    int k;
    int j;
    slots[0] = "id";
    slots[1] = "name";
    slots[2] = "kind";
    slots[3] = "x";
    slots[4] = "y";
    slots[5] = "w";
    slots[6] = "h";
    slots[7] = "visible";
    slots[8] = "parent";
    slots[9] = "children";
    slots[10] = "value";
    slots[11] = "text";
    slots[12] = "expr";
    slots[13] = "source";
    slots[14] = "action";
    slots[15] = "min";
    slots[16] = "max";
    slots[17] = "step";
    slots[18] = "interval";
    slots[19] = "max-lines";
    slots[20] = "ime-on";
    slots[21] = "running";
    slots[22] = "count";
    slots[23] = "lines";
    slots[24] = "title";
    slots[25] = "updates";
    slots[26] = "depth";
    slots[27] = "descendants";
    slots[28] = "pressed";
    slots[29] = "runs";
    for (k = 0; k < 30; k++) {
        if (td_slotstr(i, slots[k], buf,
                       TEXTLEN) == 0) {
            td_out(pname[i]);
            td_out(".");
            td_out(slots[k]);
            td_out("=");
            td_out(buf);
            td_nl();
        }
    }
    if (pkind[i] == K_DICT) {
        for (j = 0; j < ndict; j++) {
            if (dpad[j] != i)
                continue;
            td_out(pname[i]);
            td_out(".");
            td_out(dkey[j]);
            td_out("=");
            td_out(dval[j]);
            td_nl();
        }
    }
}

/* ---- argument commands ---- */
static int usage(void)
{
    td_out("USAGE: TIAD -V|new FILE|FILE "
           "[list|show|get|set|add|del|move|"
           "resize|attach|detach|visible|"
           "press|tick|inc|dec|reset|dup|save|"
           "run|edit] ...\r\n");
    return 1;
}

int main(int argc, char **argv)
{
    int i;
    int j;
    int mut;
    char *cmd;
    char *slot;
    static char buf[TEXTLEN];
    if (argc >= 1 &&
        (td_eq(argv[0], "-V") ||
         td_eq(argv[0], "--version"))) {
        td_out("TIAD (TINY INTELLIGENT "
               "ACTION PAD)\r\n");
        return 0;
    }
    if (argc >= 2 && td_eq(argv[0], "new")) {
        if (td_newapp(argv[1]) < 0) {
            td_out("TIAD: NEW ERROR\r\n");
            return 1;
        }
        td_out("CREATED ");
        td_out(argv[1]);
        td_nl();
        return 0;
    }
    if (argc < 1)
        return usage();
    if (td_load(argv[0]) < 0) {
        td_out("TIAD: LOAD ERROR\r\n");
        return 1;
    }
    cmd = argc >= 2 ? argv[1] : "list";
    mut = 0;
    i = -1;
    if (td_eq(cmd, "list")) {
        for (i = 0; i < npad; i++)
            td_showpad(i);
        return 0;
    }
    if (td_eq(cmd, "show")) {
        if (argc < 3) {
            for (i = 0; i < npad; i++)
                td_showpad(i);
            return 0;
        }
        i = td_find(argv[2]);
        if (i < 0)
            return 1;
        show_slots(i);
        return 0;
    }
    if (td_eq(cmd, "get")) {
        if (argc < 3)
            return 1;
        i = split_ref(argv[2], &slot);
        if (i < 0)
            return 1;
        if (td_slotstr(i, slot, buf,
                       TEXTLEN) < 0)
            return 1;
        td_out(buf);
        td_nl();
        return 0;
    }
    if (td_eq(cmd, "run")) {
        while (td_run_loop())
            if (!td_edit_loop())
                break;
        return 0;
    }
    if (td_eq(cmd, "edit")) {
        while (td_edit_loop())
            if (!td_run_loop())
                break;
        return 0;
    }
    if (td_eq(cmd, "save")) {
        if (td_save(argc >= 3 ? argv[2] :
                    appfile) < 0)
            return 1;
        td_out("SAVED\r\n");
        return 0;
    }
    /* mutating commands: saved back to the
     * app file so state persists */
    if (td_eq(cmd, "set")) {
        if (argc < 4)
            return 1;
        i = split_ref(argv[2], &slot);
        if (i < 0)
            return 1;
        if (td_setslot(i, slot,
                       join_args(argc, argv, 3))
                < 0)
            return 1;
        mut = 1;
    } else if (td_eq(cmd, "add")) {
        int kind;
        if (argc < 4)
            return 1;
        kind = td_kindof(argv[2]);
        if (kind < 0)
            return 1;
        i = td_addpad(kind, argv[3],
            argc >= 5 ? td_atoi(argv[4]) : 0,
            argc >= 6 ? td_atoi(argv[5]) : npad,
            argc >= 7 ? td_atoi(argv[6]) : 20,
            argc >= 8 ? td_atoi(argv[7]) : 1,
            1);
        if (i < 0)
            return 1;
        if (i != td_root())
            td_detach(i);
        mut = 1;
    } else if (td_eq(cmd, "dup")) {
        if (argc < 4)
            return 1;
        j = td_find(argv[2]);
        i = td_duppad(j, argv[3]);
        if (i < 0)
            return 1;
        if (td_propagate() < 0)
            return 1;
        mut = 1;
    } else if (td_eq(cmd, "del")) {
        if (argc < 3)
            return 1;
        i = td_find(argv[2]);
        if (td_delpad(i) < 0)
            return 1;
        i = 0;
        mut = 1;
    } else if (td_eq(cmd, "move")) {
        if (argc < 5)
            return 1;
        i = td_find(argv[2]);
        if (i < 0 || pkind[i] == K_ROOT)
            return 1;
        px[i] += td_atoi(argv[3]);
        py[i] += td_atoi(argv[4]);
        if (px[i] < 0)
            px[i] = 0;
        if (py[i] < 0)
            py[i] = 0;
        appdirty = 1;
        mut = 1;
    } else if (td_eq(cmd, "move-left") ||
               td_eq(cmd, "move-right") ||
               td_eq(cmd, "move-up") ||
               td_eq(cmd, "move-down")) {
        if (argc < 3)
            return 1;
        i = td_find(argv[2]);
        if (i < 0)
            return 1;
        if (td_setslot(i, cmd,
                argc >= 4 ? argv[3] : "1") < 0)
            return 1;
        mut = 1;
    } else if (td_eq(cmd, "resize")) {
        if (argc < 5)
            return 1;
        i = td_find(argv[2]);
        if (i < 0)
            return 1;
        if (td_setslot(i, "w", argv[3]) < 0 ||
            td_setslot(i, "h", argv[4]) < 0)
            return 1;
        mut = 1;
    } else if (td_eq(cmd, "attach")) {
        if (argc < 4)
            return 1;
        j = td_find(argv[2]);
        i = td_find(argv[3]);
        if (td_attach(i, j) < 0)
            return 1;
        mut = 1;
    } else if (td_eq(cmd, "detach")) {
        if (argc < 3)
            return 1;
        i = td_find(argv[2]);
        if (td_detach(i) < 0)
            return 1;
        mut = 1;
    } else if (td_eq(cmd, "visible")) {
        if (argc < 4)
            return 1;
        i = td_find(argv[2]);
        if (i < 0)
            return 1;
        if (td_setslot(i, "visible",
                       argv[3]) < 0)
            return 1;
        mut = 1;
    } else if (td_eq(cmd, "press")) {
        if (argc < 3)
            return 1;
        i = td_find(argv[2]);
        if (i < 0)
            return 1;
        if (td_press(i) < 0)
            return 1;
        mut = 1;
    } else if (td_eq(cmd, "tick")) {
        if (td_tick(argc >= 3 ?
                    td_atoi(argv[2]) : 1) < 0)
            return 1;
        i = 0;
        mut = 1;
    } else if (td_eq(cmd, "inc") ||
               td_eq(cmd, "dec") ||
               td_eq(cmd, "reset")) {
        if (argc < 3)
            return 1;
        i = td_find(argv[2]);
        if (i < 0)
            return 1;
        if (td_eq(cmd, "reset"))
            pval[i] = 0;
        else if (td_eq(cmd, "inc"))
            pval[i] += pstep[i];
        else
            pval[i] -= pstep[i];
        if (pkind[i] == K_NUMIN ||
            pkind[i] == K_COUNTER) {
            if (pval[i] < pmin[i])
                pval[i] = pmin[i];
            if (pval[i] > pmax[i])
                pval[i] = pmax[i];
        }
        appdirty = 1;
        if (td_propagate() < 0)
            return 1;
        mut = 1;
    } else {
        return usage();
    }
    if (mut) {
        if (td_save(appfile) < 0) {
            td_out("TIAD: SAVE ERROR\r\n");
            return 1;
        }
        if (i >= 0 && i < npad)
            td_showpad(i);
        /* show calc pads so propagation is
         * visible in argument form */
        for (j = 0; j < npad; j++)
            if (pkind[j] == K_CALC && j != i)
                td_showpad(j);
    }
    return 0;
}
