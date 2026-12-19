/* tiad6.c - TIAD template rendering and pad
 * display.  Split from tiad4.c for CC's
 * per-file relocation cap.  See src/tiad.h. */
#include "tiad.h"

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
    if (pkind[i] == K_BASE ||
        pkind[i] == K_LABEL ||
        pkind[i] == K_BUTTON) {
        if (td_render(ptext[i], buf,
                      TEXTLEN) < 0)
            td_ncpy(buf, ptext[i], TEXTLEN);
        td_ncpy(out, buf, cap);
    } else if (pkind[i] == K_TEXTIN) {
        td_ncpy(out, ptext[i], cap);
    } else if (pkind[i] == K_DICT) {
        td_itoa(0, out, cap);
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
    td_content(i, buf, TEXTLEN);
    td_out(" [");
    td_out(buf);
    td_out("]");
    td_nl();
}

