/* tiad3.c - TIAD code pads, buttons, timers
 * and app file load/save.  Split from tiad.c
 * for CC's per-file relocation cap.
 * See src/tiad.h. */
#include "tiad.h"

/* ---- code pads, buttons, timers ---- */
/* Code source: statements separated by ';'.
 *   set NAME.slot = expr
 *   inc NAME / dec NAME / reset NAME
 *   print template
 * Expressions reference pads by name. */
static char *trim(char *s)
{
    int n;
    while (*s == ' ' || *s == '\t')
        s++;
    n = td_len(s);
    while (n > 0 &&
           (s[n - 1] == ' ' || s[n - 1] == '\t')) {
        n--;
        s[n] = 0;
    }
    return s;
}
static int starts(char *s, char *pre)
{
    int i;
    i = 0;
    while (pre[i]) {
        if (s[i] != pre[i])
            return 0;
        i++;
    }
    return 1;
}

static int exec_stmt(char *st)
{
    int i;
    int v;
    int ok;
    char *p;
    static char ref[32];
    static char buf[TEXTLEN];
    st = trim(st);
    if (*st == 0)
        return 0;
    if (starts(st, "set ")) {
        p = trim(&st[4]);
        i = 0;
        while (p[i] && p[i] != '=' && i < 31) {
            ref[i] = p[i];
            i++;
        }
        ref[i] = 0;
        if (p[i] != '=')
            return -1;
        v = td_eval(trim(&p[i + 1]), &ok);
        if (!ok)
            return -1;
        /* ref is NAME.slot */
        i = 0;
        while (ref[i] && ref[i] != '.')
            i++;
        if (ref[i] != '.')
            return -1;
        ref[i] = 0;
        {
            static char nm[NAMELEN];
            td_ncpy(nm, trim(ref), NAMELEN);
            v = v;
            td_itoa(v, buf, TEXTLEN);
            i = td_find(nm);
            if (i < 0)
                return -1;
            return td_setslot(i,
                              trim(&ref[td_len(nm) + 1]),
                              buf);
        }
    }
    if (starts(st, "inc ") ||
        starts(st, "dec ") ||
        starts(st, "reset ")) {
        int mode;
        mode = starts(st, "inc ") ? 1 :
               starts(st, "dec ") ? -1 : 0;
        p = trim(&st[mode == 0 ? 6 : 4]);
        i = td_find(p);
        if (i < 0)
            return -1;
        if (mode == 0)
            pval[i] = 0;
        else
            pval[i] = td_clamp(i, pval[i] +
                                mode * pstep[i]);
        appdirty = 1;
        return td_propagate();
    }
    if (starts(st, "print ")) {
        p = trim(&st[6]);
        if (td_render(p, buf, TEXTLEN) < 0)
            return -1;
        td_out(buf);
        td_nl();
        return 0;
    }
    return -1;
}

int td_exec_code(int i)
{
    static char src[TEXTLEN];
    char *p;
    char *q;
    if (pkind[i] != K_CODE)
        return -1;
    td_ncpy(src, ptext[i], TEXTLEN);
    p = src;
    for (;;) {
        q = p;
        while (*q && *q != ';')
            q++;
        if (*q == ';') {
            *q = 0;
            q++;
            if (exec_stmt(p) < 0)
                return -1;
            p = q;
        } else {
            if (exec_stmt(p) < 0)
                return -1;
            break;
        }
    }
    pval[i]++;
    appdirty = 1;
    return td_propagate();
}

/* Activate a pad: button fires its action
 * code pad, counter steps, timer toggles. */
int td_press(int i)
{
    int j;
    if (pkind[i] == K_BUTTON) {
        pval[i]++;
        appdirty = 1;
        if (paction[i][0]) {
            j = td_find(paction[i]);
            if (j < 0)
                return -1;
            return td_exec_code(j);
        }
        return td_propagate();
    }
    if (pkind[i] == K_COUNTER) {
        pval[i] = td_clamp(i, pval[i] +
                            pstep[i]);
        appdirty = 1;
        return td_propagate();
    }
    if (pkind[i] == K_TIMER) {
        pflag[i] = pflag[i] ? 0 : 1;
        appdirty = 1;
        return 0;
    }
    if (pkind[i] == K_CODE)
        return td_exec_code(i);
    return 0;
}

/* Advance running timers by n ticks; a timer
 * reaching its interval fires its action
 * code pad and wraps. */
int td_tick(int n)
{
    int i;
    int j;
    for (i = 0; i < npad; i++) {
        if (pkind[i] != K_TIMER || !pflag[i])
            continue;
        pval[i] += n;
        appdirty = 1;
        while (pstep[i] > 0 &&
               pval[i] >= pstep[i]) {
            pval[i] -= pstep[i];
            if (paction[i][0]) {
                j = td_find(paction[i]);
                if (j < 0)
                    return -1;
                if (td_exec_code(j) < 0)
                    return -1;
            }
        }
    }
    return td_propagate();
}

/* ---- app file load / save ---- */
/* Format (one directive per line):
 *   ; comment
 *   mode text
 *   pad KIND NAME X Y W H VISIBLE
 *   set NAME.SLOT VALUE...
 *   child PARENT CHILD
 *   parent CHILD PARENT
 * parent is required except for the hidden
 * root pad (pad root ROOT ... 0, written
 * first on save).  Pads a file leaves
 * parentless are attached to the root pad
 * on load, so old files without a root
 * line keep loading (their first base pad
 * becomes an ordinary child of the root);
 * the child lines above are the saved
 * form.  ROOT is a reserved pad name.
 * Saving writes every pad with its current
 * state, so an app built in run mode keeps
 * its values. */
static char filebuf[3072];
static int filelen;
static int filepos;
static char linebuf[128];

static int next_line(void)
{
    int i;
    if (filepos >= filelen)
        return 0;
    i = 0;
    while (filepos < filelen &&
           filebuf[filepos] != '\n' && i < 127) {
        linebuf[i] = filebuf[filepos];
        i++;
        filepos++;
    }
    while (filepos < filelen &&
           filebuf[filepos] != '\n')
        filepos++;
    if (filepos < filelen)
        filepos++;
    linebuf[i] = 0;
    if (i > 0 && linebuf[i - 1] == '\r') {
        i--;
        linebuf[i] = 0;
    }
    return 1;
}
static char *next_tok(char **pp)
{
    char *p;
    char *start;
    p = *pp;
    while (*p == ' ' || *p == '\t')
        p++;
    start = p;
    while (*p && *p != ' ' && *p != '\t')
        p++;
    if (*p) {
        *p = 0;
        p++;
    }
    *pp = p;
    return start;
}

int td_load(char *file)
{
    char *p;
    char *t1;
    char *t2;
    int i;
    int kind;
    npad = 0;
    ndict = 0;
    appdirty = 0;
    td_loading = 1;
    /* the hidden root pad always exists;
     * a pad root line in the file is the
     * saved form of this same pad */
    td_addpad(K_ROOT, "ROOT", 0, 0, 40, 25,
              0);
    td_ncpy(appfile, file, 32);
    filelen = td_legacy_load(file, filebuf, 3072);
    if (filelen < 0)
        { td_loading = 0; return -1; }
    filepos = 0;
    while (next_line()) {
        p = linebuf;
        t1 = next_tok(&p);
        if (t1[0] == 0 || t1[0] == ';')
            continue;
        if (td_eq(t1, "mode")) {
            t2 = next_tok(&p);
            if (!td_eq(t2, "text"))
                { td_loading = 0; return -1; }
        } else if (td_eq(t1, "pad")) {
            t1 = next_tok(&p);
            kind = td_kindof(t1);
            t2 = next_tok(&p);
            if (kind < 0)
                { td_loading = 0; return -1; }
            if (kind == K_ROOT)
                continue;
            {
                int x;
                int y;
                int w;
                int h;
                int vis;
                x = td_atoi(next_tok(&p));
                y = td_atoi(next_tok(&p));
                w = td_atoi(next_tok(&p));
                h = td_atoi(next_tok(&p));
                vis = td_atoi(next_tok(&p));
                if (td_addpad(kind, t2, x, y,
                              w, h, vis) < 0)
                    { td_loading = 0; return -1; }
            }
        } else if (td_eq(t1, "set")) {
            t1 = next_tok(&p);
            while (*p == ' ' || *p == '\t')
                p++;
            i = 0;
            while (t1[i] && t1[i] != '.')
                i++;
            if (t1[i] != '.')
                { td_loading = 0; return -1; }
            t1[i] = 0;
            i = td_find(t1);
            if (i < 0)
                { td_loading = 0; return -1; }
            /* slot name follows the dot; the
             * rest of the line is the value */
            {
                char *slot;
                slot = t1;
                while (*slot)
                    slot++;
                slot++;
                if (td_setslot(i, slot, p) < 0)
                    { td_loading = 0; return -1; }
            }
        } else if (td_eq(t1, "child")) {
            t1 = next_tok(&p);
            t2 = next_tok(&p);
            if (td_attach(td_find(t2),
                          td_find(t1)) < 0)
                { td_loading = 0; return -1; }
        } else if (td_eq(t1, "parent")) {
            t1 = next_tok(&p);
            t2 = next_tok(&p);
            if (td_attach(td_find(t1),
                          td_find(t2)) < 0)
                { td_loading = 0; return -1; }
        } else {
            { td_loading = 0; return -1; }
        }
    }
    td_normalize();
    appdirty = 0;
    i = td_propagate();
    td_loading = 0;
    return i;
}

static int save_err;
/* load/save share one buffer (never live
 * at once); frees 3KB of program seat */
#define savebuf filebuf
static int savelen;
static void sput(char *s)
{
    int i;
    for (i = 0; s[i]; i++) {
        if (savelen >= 3071) {
            save_err = 1;
            return;
        }
        savebuf[savelen] = s[i];
        savelen++;
    }
    savebuf[savelen] = 0;
}
static void sputi(int v)
{
    static char b[16];
    td_itoa(v, b, 16);
    sput(b);
}
static void sset(char *name, char *slot,
                 char *val)
{
    sput("set ");
    sput(name);
    sput(".");
    sput(slot);
    sput(" ");
    sput(val);
    sput("\n");
}
static void sseti(char *name, char *slot, int v)
{
    static char b[16];
    td_itoa(v, b, 16);
    sset(name, slot, b);
}

int td_save(char *file)
{
    int i;
    int j;
    save_err = 0;
    savelen = 0;
    savebuf[0] = 0;
    sput("; TIAD app (text mode)\n");
    sput("mode text\n");
    for (i = 0; i < npad; i++) {
        sput("pad ");
        sput(td_kindname(pkind[i]));
        sput(" ");
        sput(pname[i]);
        sput(" ");
        sputi(px[i]);
        sput(" ");
        sputi(py[i]);
        sput(" ");
        sputi(pw[i]);
        sput(" ");
        sputi(ph[i]);
        sput(" ");
        sputi(pvis[i]);
        sput("\n");
    }
    for (i = 0; i < npad; i++) {
        if (ptext[i][0]) {
            if (pkind[i] == K_CALC)
                sset(pname[i], "expr", ptext[i]);
            else if (pkind[i] == K_CODE)
                sset(pname[i], "source",
                     ptext[i]);
            else if (pkind[i] == K_BASE)
                sset(pname[i], "title", ptext[i]);
            else
                sset(pname[i], "text", ptext[i]);
        }
        if (plines[i][0])
            sset(pname[i], "lines", plines[i]);
        if (paction[i][0])
            sset(pname[i], "action", paction[i]);
        if (pkind[i] == K_NUMIN ||
            pkind[i] == K_COUNTER) {
            sseti(pname[i], "min", pmin[i]);
            sseti(pname[i], "max", pmax[i]);
            sseti(pname[i], "value", pval[i]);
        }
        if (pkind[i] == K_COUNTER)
            sseti(pname[i], "step", pstep[i]);
        if (pkind[i] == K_TIMER) {
            sseti(pname[i], "interval",
                  pstep[i]);
            sseti(pname[i], "running", pflag[i]);
            sseti(pname[i], "count", pval[i]);
        }
        if (pkind[i] == K_TEXTIN) {
            sseti(pname[i], "max-lines",
                  pmax[i]);
            sseti(pname[i], "ime-on", pflag[i]);
        }
        if (pkind[i] == K_BUTTON)
            sseti(pname[i], "pressed", pval[i]);
        if (pkind[i] == K_CODE)
            sseti(pname[i], "runs", pval[i]);
        if (pkind[i] == K_BASE && pval[i])
            sseti(pname[i], "updates", pval[i]);
    }
    for (j = 0; j < ndict; j++)
        sset(pname[dpad[j]], dkey[j], dval[j]);
    for (i = 0; i < npad; i++) {
        if (pparent[i] >= 0) {
            sput("child ");
            sput(pname[pparent[i]]);
            sput(" ");
            sput(pname[i]);
            sput("\n");
        }
    }
    if (save_err)
        return -1;
    if (td_legacy_write(file, savebuf) < 0)
        return -1;
    td_ncpy(appfile, file, 32);
    appdirty = 0;
    return 0;
}

int td_newapp(char *file)
{
    int i;
    npad = 0;
    ndict = 0;
    td_addpad(K_ROOT, "ROOT", 0, 0, 40, 25,
              0);
    i = td_addpad(K_BASE, "MAIN", 0, 0, 40, 25,
                  1);
    if (i < 0)
        return -1;
    td_attach(i, td_root());
    td_ncpy(ptext[i], "TIAD APP", TEXTLEN);
    return td_save(file);
}
