/* tiad6.c - TIAD parent/children tree,
 * template rendering and pad display.
 * Split from tiad4.c for CC's per-file
 * relocation cap.  See src/tiad.h. */
#include "tiad.h"

/* ---- parent / children tree ----
 * parent is required for every pad except
 * the hidden root pad (kind root, name
 * ROOT): it is the one parentless pad, and
 * a pad with no parent is attached to it.
 * No base pad is special any more; base
 * pads are ordinary children of the root.
 * children[] is the inverse view of the
 * same links. */
int td_root(void)
{
    int i;
    for (i = 0; i < npad; i++)
        if (pkind[i] == K_ROOT)
            return i;
    return -1;
}
static int is_ancestor(int a, int i)
{
    int j;
    j = pparent[i];
    while (j >= 0) {
        if (j == a)
            return 1;
        j = pparent[j];
    }
    return 0;
}
int td_attach(int i, int j)
{
    if (i < 0 || i >= npad || j < 0 ||
        j >= npad || i == j)
        return -1;
    if (i == td_root())
        return -1;
    if (is_ancestor(i, j))
        return -1;
    pparent[i] = j;
    appdirty = 1;
    return 0;
}
/* Detach returns the pad to the root pad;
 * it never leaves a non-root pad
 * parentless.  The root pad itself has no
 * parent to detach from. */
int td_detach(int i)
{
    int r;
    r = td_root();
    if (i < 0 || i >= npad || i == r)
        return -1;
    pparent[i] = r;
    appdirty = 1;
    return 0;
}
void td_normalize(void)
{
    int i;
    int r;
    r = td_root();
    if (r < 0)
        return;
    pparent[r] = -1;
    pvis[r] = 0;
    px[r] = 0;
    py[r] = 0;
    for (i = 0; i < npad; i++)
        if (i != r && (pparent[i] < 0 ||
            pparent[i] >= npad ||
            pparent[i] == i))
            pparent[i] = r;
}
int td_depth(int i)
{
    int d;
    d = 0;
    while (pparent[i] >= 0) {
        i = pparent[i];
        d++;
    }
    return d;
}
int td_descendants(int i)
{
    int j;
    int n;
    n = 0;
    for (j = 0; j < npad; j++)
        if (j != i && is_ancestor(i, j))
            n++;
    return n;
}
/* Effective visibility / x: a pad pasted on
 * a hidden or shifted substrate follows it. */
int td_effvis(int i)
{
    while (i >= 0) {
        /* the hidden root pad is transparent:
         * it must not hide its whole tree */
        if (pkind[i] != K_ROOT && !pvis[i])
            return 0;
        i = pparent[i];
    }
    return 1;
}
int td_effx(int i)
{
    int x;
    x = 0;
    while (i >= 0) {
        x += px[i];
        i = pparent[i];
    }
    return x;
}



/* Render {NAME} / {NAME.slot} references. */
int td_render(char *tmpl, char *out, int cap)
{
    int o;
    int i;
    int j;
    int ok;
    static char ref[32];
    static char sub[TEXTLEN];
    o = 0;
    while (*tmpl && o < cap - 1) {
        if (*tmpl == '{') {
            tmpl++;
            i = 0;
            while (*tmpl && *tmpl != '}' &&
                   i < 31) {
                ref[i] = *tmpl;
                i++;
                tmpl++;
            }
            ref[i] = 0;
            if (*tmpl != '}')
                return -1;
            tmpl++;
            /* split NAME.slot */
            i = 0;
            while (ref[i] && ref[i] != '.')
                i++;
            if (ref[i] == '.') {
                ref[i] = 0;
                j = td_find(ref);
                if (j < 0)
                    return -1;
                if (td_slotstr(j, &ref[i + 1],
                               sub, TEXTLEN) < 0)
                    return -1;
            } else {
                j = td_find(ref);
                if (j < 0)
                    return -1;
                if (pkind[j] == K_LABEL ||
                    pkind[j] == K_TEXTIN ||
                    pkind[j] == K_BASE ||
                    pkind[j] == K_BUTTON) {
                    if (td_render(ptext[j], sub,
                                  TEXTLEN) < 0)
                        td_ncpy(sub, ptext[j],
                                TEXTLEN);
                } else {
                    td_itoa(td_numval(j, &ok),
                              sub, TEXTLEN);
                    if (!ok)
                        return -1;
                }
            }
            i = 0;
            while (sub[i] && o < cap - 1) {
                out[o] = sub[i];
                o++;
                i++;
            }
        } else {
            out[o] = *tmpl;
            o++;
            tmpl++;
        }
    }
    out[o] = 0;
    return o;
}

/* One-line content shown for a pad in text
 * mode rendering and list output. */
void td_content(int i, char *out, int cap)
{
    static char buf[TEXTLEN];
    if (pkind[i] == K_ROOT ||
        pkind[i] == K_BASE ||
        pkind[i] == K_LABEL ||
        pkind[i] == K_BUTTON) {
        if (td_render(ptext[i], buf,
                      TEXTLEN) < 0)
            td_ncpy(buf, ptext[i], TEXTLEN);
        td_ncpy(out, buf, cap);
    } else if (pkind[i] == K_TEXTIN) {
        td_ncpy(out, ptext[i], cap);
    } else if (pkind[i] == K_DICT) {
        {
            int j;
            int n;
            n = 0;
            for (j = 0; j < ndict; j++)
                if (dpad[j] == i)
                    n++;
            td_itoa(n, out, cap);
        }
    } else if (pkind[i] == K_CODE) {
        td_ncpy(out, ptext[i], cap);
    } else {
        td_itoa(pval[i], out, cap);
    }
}

void td_showpad(int i)
{
    static char buf[TEXTLEN];
    td_out(pname[i]);
    td_out(" ");
    td_out(td_kindname(pkind[i]));
    td_out(" id=");
    td_outi(i + 1);
    td_out(" x=");
    td_outi(px[i]);
    td_out(" y=");
    td_outi(py[i]);
    td_out(" w=");
    td_outi(pw[i]);
    td_out(" h=");
    td_outi(ph[i]);
    td_out(" visible=");
    td_outi(pvis[i]);
    td_out(" parent=");
    td_out(pparent[i] >= 0 ?
           pname[pparent[i]] : "-");
    td_out(" children=");
    {
        int j;
        int n;
        n = 0;
        for (j = 0; j < npad; j++)
            if (pparent[j] == i)
                n++;
        td_outi(n);
    }
    td_content(i, buf, TEXTLEN);
    td_out(" [");
    td_out(buf);
    td_out("]");
    td_nl();
}

