/* tiad5.c - TIAD interactive edit/run loops
 * (text mode).  Split from tiad2.c for CC's
 * per-file relocation cap.  See src/tiad.h. */
#include "tiad.h"

/* ---- interactive text-mode rendering ---- */
static int sel;

static void draw(int edit)
{
    int i;
    int k;
    static char buf[TEXTLEN];
    td_out(edit ? "== TIAD EDIT ==\r\n" :
                  "== TIAD RUN ==\r\n");
    for (i = 0; i < npad; i++) {
        if (pkind[i] == K_ROOT)
            continue;
        if (!td_effvis(i) && !edit)
            continue;
        for (k = 0; k < td_effx(i) && k < 39;
             k++)
            td_out(" ");
        td_out(i == sel ? ">" : " ");
        td_out("[");
        td_out(pname[i]);
        td_out("] ");
        td_content(i, buf, TEXTLEN);
        /* truncate to pad width */
        if (td_len(buf) > pw[i] && pw[i] > 0)
            buf[pw[i]] = 0;
        td_out(buf);
        if (!td_effvis(i))
            td_out(" (hidden)");
        td_nl();
        if (pkind[i] == K_TEXTIN &&
            plines[i][0]) {
            td_out("  ");
            td_out(plines[i]);
            td_nl();
        }
    }
    td_out(edit ?
        "TAB sel HJKL move shift resize "
        "A add D del S set V vis R run "
        "W save Q quit\r\n" :
        "TAB sel ENTER decide E edit "
        "T tick W save Q quit\r\n");
}

static void sel_next(int edit)
{
    int i;
    int start;
    start = sel;
    for (i = 0; i < npad; i++) {
        sel++;
        if (sel >= npad)
            sel = 0;
        if (pkind[sel] != K_ROOT &&
            (td_effvis(sel) || edit))
            return;
    }
    sel = start;
}

static char promptbuf[96];
static char *prompt(char *label)
{
    int n;
    td_out(label);
    n = __cc_getlin(promptbuf, 95);
    if (n < 0)
        n = 0;
    promptbuf[n] = 0;
    td_nl();
    return promptbuf;
}

static void activate(void)
{
    char *v;
    static char buf[TEXTLEN];
    if (sel < 0 || sel >= npad)
        return;
    if (pkind[sel] == K_NUMIN) {
        v = prompt("VALUE? ");
        td_setslot(sel, "value", v);
    } else if (pkind[sel] == K_TEXTIN) {
        v = prompt("TEXT? ");
        td_ncpy(buf, v, TEXTLEN);
        td_setslot(sel, "text", buf);
    } else {
        td_press(sel);
    }
}

int td_run_loop(void)
{
    int k;
    sel = 0;
    if (npad > 0 && !td_effvis(sel))
        sel_next(0);
    for (;;) {
        draw(0);
        k = __cc_keyin() & 255;
        if (k == 'q' || k == 'Q' || k == 27)
            return 0;
        if (k == 9)
            sel_next(0);
        else if (k == 13 || k == 10)
            activate();
        else if (k == 'e' || k == 'E')
            return 1;
        else if (k == 't' || k == 'T')
            td_tick(1);
        else if (k == 'w' || k == 'W') {
            if (td_save(appfile) == 0)
                td_out("SAVED\r\n");
        }
    }
}

int td_edit_loop(void)
{
    int k;
    char *v;
    static char buf[TEXTLEN];
    static char ref[32];
    int i;
    sel = 0;
    if (npad > 0 && pkind[sel] == K_ROOT)
        sel_next(1);
    for (;;) {
        draw(1);
        k = __cc_keyin() & 255;
        if (k == 'q' || k == 'Q' || k == 27)
            return 0;
        if (k == 9) {
            sel_next(1);
            continue;
        }
        if (sel < 0 || sel >= npad)
            continue;
        if (k == 'h')
            td_setslot(sel, "move-left", "1");
        else if (k == 'l')
            td_setslot(sel, "move-right", "1");
        else if (k == 'k')
            td_setslot(sel, "move-up", "1");
        else if (k == 'j')
            td_setslot(sel, "move-down", "1");
        else if (k == 'H') {
            if (pw[sel] > 1)
                pw[sel]--;
            appdirty = 1;
        }
        else if (k == 'L') {
            /* widen by one */
            pw[sel]++;
            appdirty = 1;
        } else if (k == 'K') {
            if (ph[sel] > 1)
                ph[sel]--;
            appdirty = 1;
        } else if (k == 'J') {
            ph[sel]++;
            appdirty = 1;
        } else if (k == 'v' || k == 'V') {
            pvis[sel] = pvis[sel] ? 0 : 1;
            appdirty = 1;
        } else if (k == 'a' || k == 'A') {
            v = prompt("KIND NAME? ");
            td_ncpy(buf, v, TEXTLEN);
            /* split kind and name */
            i = 0;
            while (buf[i] && buf[i] != ' ')
                i++;
            if (buf[i] == ' ') {
                buf[i] = 0;
                i = td_addpad(td_kindof(buf),
                              &buf[td_len(buf) + 1],
                              0, npad, 20, 1, 1);
                if (i >= 0) {
                    if (i != td_root())
                        td_detach(i);
                    sel = i;
                }
            }
        } else if (k == 'd' || k == 'D') {
            if (td_delpad(sel) == 0)
                sel = 0;
        } else if (k == 's' || k == 'S') {
            v = prompt("SLOT=VALUE? ");
            td_ncpy(buf, v, TEXTLEN);
            i = 0;
            while (buf[i] && buf[i] != '=')
                i++;
            if (buf[i] == '=') {
                buf[i] = 0;
                td_ncpy(ref, buf, 32);
                td_setslot(sel, ref, &buf[i + 1]);
            }
        } else if (k == 'r' || k == 'R') {
            return 1;
        } else if (k == 'w' || k == 'W') {
            if (td_save(appfile) == 0)
                td_out("SAVED\r\n");
        }
    }
}

