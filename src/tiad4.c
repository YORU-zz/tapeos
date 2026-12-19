/* tiad4.c - TIAD slot access, template
 * rendering and pad display.  Split from
 * tiad.c for CC's per-file relocation cap.
 * See src/tiad.h. */
#include "tiad.h"

/* ---- slot access ---- */
static int dict_find(int i, char *key)
{
    int j;
    for (j = 0; j < ndict; j++)
        if (dpad[j] == i && td_eq(dkey[j], key))
            return j;
    return -1;
}
static void children_str(int i, char *out,
                         int cap)
{
    int j;
    int o;
    int k;
    o = 0;
    out[0] = 0;
    for (j = 0; j < npad; j++) {
        if (pparent[j] != i)
            continue;
        if (o > 0 && o < cap - 1) {
            out[o] = ',';
            o++;
        }
        k = 0;
        while (pname[j][k] && o < cap - 1) {
            out[o] = pname[j][k];
            o++;
            k++;
        }
    }
    out[o] = 0;
}

/* Slot value as a string.  Returns 0, or -1
 * when the pad has no such slot.  Dict pads
 * accept any key as a slot. */
int td_slotstr(int i, char *slot, char *out,
               int cap)
{
    int j;
    if (td_eq(slot, "id")) {
        td_itoa(i + 1, out, cap);
    } else if (td_eq(slot, "name")) {
        td_ncpy(out, pname[i], cap);
    } else if (td_eq(slot, "kind")) {
        td_ncpy(out, td_kindname(pkind[i]), cap);
    } else if (td_eq(slot, "x")) {
        td_itoa(px[i], out, cap);
    } else if (td_eq(slot, "y")) {
        td_itoa(py[i], out, cap);
    } else if (td_eq(slot, "w")) {
        td_itoa(pw[i], out, cap);
    } else if (td_eq(slot, "h")) {
        td_itoa(ph[i], out, cap);
    } else if (td_eq(slot, "visible")) {
        td_itoa(pvis[i], out, cap);
    } else if (td_eq(slot, "children")) {
        children_str(i, out, cap);
    } else if (td_eq(slot, "parent")) {
        if (pparent[i] >= 0)
            td_ncpy(out, pname[pparent[i]], cap);
        else
            out[0] = 0;
    } else if (td_eq(slot, "depth")) {
        td_itoa(td_depth(i), out, cap);
    } else if (td_eq(slot, "descendants")) {
        td_itoa(td_descendants(i), out, cap);
    } else if (td_eq(slot, "updates")) {
        if (pkind[i] != K_BASE)
            return -1;
        td_itoa(pval[i], out, cap);
    } else if (td_eq(slot, "value")) {
        if (pkind[i] == K_TEXTIN ||
            pkind[i] == K_LABEL ||
            pkind[i] == K_ROOT ||
            pkind[i] == K_DICT)
            return -1;
        td_itoa(pval[i], out, cap);
    } else if (td_eq(slot, "text")) {
        if (pkind[i] != K_LABEL &&
            pkind[i] != K_BUTTON &&
            pkind[i] != K_TEXTIN)
            return -1;
        td_ncpy(out, ptext[i], cap);
    } else if (td_eq(slot, "title")) {
        if (pkind[i] != K_BASE)
            return -1;
        td_ncpy(out, ptext[i], cap);
    } else if (td_eq(slot, "expr")) {
        if (pkind[i] != K_CALC)
            return -1;
        td_ncpy(out, ptext[i], cap);
    } else if (td_eq(slot, "source")) {
        if (pkind[i] != K_CODE)
            return -1;
        td_ncpy(out, ptext[i], cap);
    } else if (td_eq(slot, "action")) {
        if (pkind[i] != K_BUTTON &&
            pkind[i] != K_TIMER)
            return -1;
        td_ncpy(out, paction[i], cap);
    } else if (td_eq(slot, "min")) {
        if (pkind[i] != K_NUMIN &&
            pkind[i] != K_COUNTER)
            return -1;
        td_itoa(pmin[i], out, cap);
    } else if (td_eq(slot, "max")) {
        if (pkind[i] != K_NUMIN &&
            pkind[i] != K_COUNTER)
            return -1;
        td_itoa(pmax[i], out, cap);
    } else if (td_eq(slot, "max-lines")) {
        if (pkind[i] != K_TEXTIN)
            return -1;
        td_itoa(pmax[i], out, cap);
    } else if (td_eq(slot, "step")) {
        if (pkind[i] != K_COUNTER)
            return -1;
        td_itoa(pstep[i], out, cap);
    } else if (td_eq(slot, "interval")) {
        if (pkind[i] != K_TIMER)
            return -1;
        td_itoa(pstep[i], out, cap);
    } else if (td_eq(slot, "ime-on")) {
        if (pkind[i] != K_TEXTIN)
            return -1;
        td_itoa(pflag[i], out, cap);
    } else if (td_eq(slot, "running")) {
        if (pkind[i] != K_TIMER)
            return -1;
        td_itoa(pflag[i], out, cap);
    } else if (td_eq(slot, "count")) {
        if (pkind[i] != K_TIMER)
            return -1;
        td_itoa(pval[i], out, cap);
    } else if (td_eq(slot, "pressed")) {
        if (pkind[i] != K_BUTTON)
            return -1;
        td_itoa(pval[i], out, cap);
    } else if (td_eq(slot, "runs")) {
        if (pkind[i] != K_CODE)
            return -1;
        td_itoa(pval[i], out, cap);
    } else if (td_eq(slot, "lines")) {
        if (pkind[i] != K_TEXTIN)
            return -1;
        td_ncpy(out, plines[i], cap);
    } else if (pkind[i] == K_DICT) {
        j = dict_find(i, slot);
        if (j < 0)
            return -1;
        td_ncpy(out, dval[j], cap);
    } else {
        return -1;
    }
    return 0;
}

int td_clamp(int i, int v)
{
    if (pkind[i] == K_NUMIN ||
        pkind[i] == K_COUNTER) {
        if (v < pmin[i])
            v = pmin[i];
        if (v > pmax[i])
            v = pmax[i];
    }
    return v;
}

/* Set a slot from a string.  id and calc
 * value are read-only.  move-* are action
 * slots: the value is a step count. */
int td_setslot(int i, char *slot, char *val)
{
    int j;
    int v;
    static char nm[NAMELEN];
    v = td_atoi(val);
    if (td_eq(slot, "id") || td_eq(slot, "kind"))
        return -1;
    /* the root pad is fixed and hidden: only
     * its children[] may be set (parent set
     * is refused by attach/detach) */
    if (pkind[i] == K_ROOT &&
        !td_eq(slot, "children") &&
        !td_eq(slot, "parent"))
        return -1;
    if (td_eq(slot, "name")) {
        td_ncpy(nm, val, NAMELEN);
        if (nm[0] == 0)
            return -1;
        j = td_find(nm);
        if (j >= 0 && j != i)
            return -1;
        td_cpy(pname[i], nm);
    } else if (td_eq(slot, "x")) {
        px[i] = v < 0 ? 0 : v;
    } else if (td_eq(slot, "y")) {
        py[i] = v < 0 ? 0 : v;
    } else if (td_eq(slot, "w")) {
        pw[i] = v < 1 ? 1 : v;
    } else if (td_eq(slot, "h")) {
        ph[i] = v < 1 ? 1 : v;
    } else if (td_eq(slot, "visible")) {
        pvis[i] = v ? 1 : 0;
    } else if (td_eq(slot, "move-left")) {
        px[i] -= v;
        if (px[i] < 0)
            px[i] = 0;
    } else if (td_eq(slot, "move-right")) {
        px[i] += v;
    } else if (td_eq(slot, "move-up")) {
        py[i] -= v;
        if (py[i] < 0)
            py[i] = 0;
    } else if (td_eq(slot, "move-down")) {
        py[i] += v;
    } else if (td_eq(slot, "parent")) {
        if (val[0] == 0 || td_eq(val, "-") ||
            td_eq(val, "none")) {
            if (td_detach(i) < 0)
                return -1;
        } else if (td_attach(i,
                             td_find(val)) < 0) {
            return -1;
        }
    } else if (td_eq(slot, "children")) {
        /* comma separated child names; every
         * name is validated before anything
         * moves, and children dropped from the
         * list return to the root pad */
        static char buf[TEXTLEN];
        static int kids[MAXPAD];
        int nk;
        char *p;
        char *q;
        nk = 0;
        td_ncpy(buf, val, TEXTLEN);
        p = buf;
        while (*p) {
            q = p;
            while (*q && *q != ',')
                q++;
            if (*q == ',') {
                *q = 0;
                q++;
            }
            if (*p) {
                int a;
                j = td_find(p);
                if (j < 0 || j == i ||
                    j == td_root() ||
                    nk >= MAXPAD)
                    return -1;
                /* attaching j under i must
                 * not make a cycle */
                a = i;
                while (a >= 0) {
                    if (a == j)
                        return -1;
                    a = pparent[a];
                }
                kids[nk] = j;
                nk++;
            }
            p = q;
        }
        for (j = 0; j < npad; j++)
            if (pparent[j] == i)
                td_detach(j);
        for (j = 0; j < nk; j++)
            pparent[kids[j]] = i;
    } else if (td_eq(slot, "depth") ||
               td_eq(slot, "descendants")) {
        return -1;
    } else if (td_eq(slot, "updates")) {
        if (pkind[i] != K_BASE)
            return -1;
        pval[i] = v < 0 ? 0 : v;
    } else if (td_eq(slot, "value")) {
        if (pkind[i] == K_CALC ||
            pkind[i] == K_TEXTIN ||
            pkind[i] == K_LABEL ||
            pkind[i] == K_ROOT ||
            pkind[i] == K_BASE ||
            pkind[i] == K_DICT)
            return -1;
        pval[i] = td_clamp(i, v);
    } else if (td_eq(slot, "text") ||
               td_eq(slot, "title") ||
               td_eq(slot, "expr") ||
               td_eq(slot, "source")) {
        td_ncpy(ptext[i], val, TEXTLEN);
    } else if (td_eq(slot, "action")) {
        td_ncpy(paction[i], val, NAMELEN);
    } else if (td_eq(slot, "min")) {
        pmin[i] = v;
        pval[i] = td_clamp(i, pval[i]);
    } else if (td_eq(slot, "max") ||
               td_eq(slot, "max-lines")) {
        pmax[i] = v;
        pval[i] = td_clamp(i, pval[i]);
    } else if (td_eq(slot, "step") ||
               td_eq(slot, "interval")) {
        pstep[i] = v < 1 ? 1 : v;
    } else if (td_eq(slot, "ime-on") ||
               td_eq(slot, "running")) {
        pflag[i] = v ? 1 : 0;
    } else if (td_eq(slot, "count") ||
               td_eq(slot, "pressed") ||
               td_eq(slot, "runs")) {
        pval[i] = v;
    } else if (td_eq(slot, "lines")) {
        td_ncpy(plines[i], val, TEXTLEN);
    } else if (pkind[i] == K_DICT) {
        j = dict_find(i, slot);
        if (j < 0) {
            if (ndict >= MAXDICT)
                return -1;
            j = ndict;
            ndict++;
            dpad[j] = i;
            td_ncpy(dkey[j], slot, NAMELEN);
        }
        td_ncpy(dval[j], val, VALLEN);
    } else {
        return -1;
    }
    appdirty = 1;
    return td_propagate();
}

