/* tiad.c - TIAD data layer: pads, slots,
 * expression evaluation, template rendering,
 * update propagation, app file load/save.
 * See src/tiad.h and docs/programs/tiad.md.
 * CC defect avoidance (measured 2026-12-18):
 * no local array over 40 bytes, no pointer
 * addition on local arrays (use &b[i]), and
 * subscript increment is separated. */
#include "tiad.h"

int npad;
int pkind[MAXPAD];
char pname[MAXPAD][NAMELEN];
int px[MAXPAD];
int py[MAXPAD];
int pw[MAXPAD];
int ph[MAXPAD];
int pvis[MAXPAD];
int pparent[MAXPAD];
int pval[MAXPAD];
int pmin[MAXPAD];
int pmax[MAXPAD];
int pstep[MAXPAD];
int pflag[MAXPAD];
char ptext[MAXPAD][TEXTLEN];
char plines[MAXPAD][TEXTLEN];
char paction[MAXPAD][NAMELEN];

int ndict;
int dpad[MAXDICT];
char dkey[MAXDICT][NAMELEN];
char dval[MAXDICT][VALLEN];

char appfile[32];
int appdirty;


int td_len(char *s)
{
    int n;
    n = 0;
    while (s[n])
        n++;
    return n;
}
int td_eq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return a[i] == b[i];
}
void td_cpy(char *d, char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
void td_ncpy(char *d, char *s, int n)
{
    int i;
    i = 0;
    while (i < n - 1 && s[i]) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
int td_atoi(char *s)
{
    int v;
    int neg;
    v = 0;
    neg = 0;
    while (*s == ' ' || *s == '\t')
        s++;
    if (*s == '-') {
        neg = 1;
        s++;
    }
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s - '0');
        s++;
    }
    return neg ? -v : v;
}
void td_out(char *s)
{
    int i;
    for (i = 0; s[i]; i++)
        __cc_conout(s[i]);
}
void td_nl(void)
{
    td_out("\r\n");
}
void td_outi(int v)
{
    static char b[16];
    td_itoa(v, b, 16);
    td_out(b);
}
void td_itoa(int v, char *out, int cap)
{
    static char b[16];
    int i;
    int neg;
    neg = 0;
    if (v < 0) { neg = 1; v = -v; }
    i = 15;
    b[i] = 0;
    if (v == 0) {
        i--;
        b[i] = '0';
    }
    while (v > 0) {
        i--;
        b[i] = '0' + v % 10;
        v = v / 10;
    }
    if (neg) {
        i--;
        b[i] = '-';
    }
    td_ncpy(out, &b[i], cap);
}

char *td_kindname(int kind)
{
    static char *kindnames[NKIND];
    kindnames[K_BASE] = "base";
    kindnames[K_LABEL] = "label";
    kindnames[K_NUMIN] = "numin";
    kindnames[K_TEXTIN] = "textin";
    kindnames[K_BUTTON] = "button";
    kindnames[K_CALC] = "calc";
    kindnames[K_DICT] = "dict";
    kindnames[K_TIMER] = "timer";
    kindnames[K_COUNTER] = "counter";
    kindnames[K_CODE] = "code";
    kindnames[K_ROOT] = "root";
    if (kind < 0 || kind >= NKIND)
        return "?";
    return kindnames[kind];
}
int td_kindof(char *s)
{
    int k;
    for (k = 0; k < NKIND; k++)
        if (td_eq(td_kindname(k), s))
            return k;
    return -1;
}
static int upc(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
/* Pad names match case-insensitively, so
 * commands can be typed in lower case. */
int td_find(char *name)
{
    int i;
    int j;
    for (i = 0; i < npad; i++) {
        j = 0;
        while (pname[i][j] &&
               upc(pname[i][j]) == upc(name[j]))
            j++;
        if (pname[i][j] == 0 && name[j] == 0)
            return i;
    }
    return -1;
}

int td_addpad(int kind, char *name, int x,
              int y, int w, int h, int vis)
{
    int i;
    if (npad >= MAXPAD || name[0] == 0)
        return -1;
    if (kind == K_ROOT && td_root() >= 0)
        return -1;
    if (td_find(name) >= 0)
        return -1;
    i = npad;
    npad++;
    pkind[i] = kind;
    td_ncpy(pname[i], name, NAMELEN);
    px[i] = x < 0 ? 0 : x;
    py[i] = y < 0 ? 0 : y;
    pw[i] = w < 1 ? 1 : w;
    ph[i] = h < 1 ? 1 : h;
    pvis[i] = vis ? 1 : 0;
    pparent[i] = -1;
    pval[i] = 0;
    pmin[i] = -32767;
    pmax[i] = 32767;
    pstep[i] = 1;
    pflag[i] = 0;
    ptext[i][0] = 0;
    plines[i][0] = 0;
    paction[i][0] = 0;
    if (kind == K_TIMER)
        pstep[i] = 10;
    if (kind == K_TEXTIN)
        pmax[i] = 4;
    appdirty = 1;
    return i;
}

/* Duplicate a pad under a new name: kind,
 * geometry, slots and dict entries copy;
 * children are not copied (the copy joins
 * the same parent).  Root cannot duplicate. */
int td_duppad(int i, char *name)
{
    int j;
    int k;
    if (i < 0 || i >= npad ||
        pkind[i] == K_ROOT)
        return -1;
    j = td_addpad(pkind[i], name, px[i],
                  py[i], pw[i], ph[i],
                  pvis[i]);
    if (j < 0)
        return -1;
    pparent[j] = pparent[i];
    pval[j] = pval[i];
    pmin[j] = pmin[i];
    pmax[j] = pmax[i];
    pstep[j] = pstep[i];
    pflag[j] = pflag[i];
    td_cpy(ptext[j], ptext[i]);
    td_cpy(plines[j], plines[i]);
    td_cpy(paction[j], paction[i]);
    for (k = 0; k < ndict; k++) {
        if (dpad[k] != i ||
            ndict >= MAXDICT)
            continue;
        dpad[ndict] = j;
        td_cpy(dkey[ndict], dkey[k]);
        td_cpy(dval[ndict], dval[k]);
        ndict++;
    }
    appdirty = 1;
    return j;
}

int td_delpad(int i)
{
    int j;
    int k;
    if (i < 0 || i >= npad ||
        i == td_root())
        return -1;
    /* children move up to the deleted pad's
     * parent (or the root pad, via
     * td_normalize), never to parentless */
    for (j = 0; j < npad; j++)
        if (pparent[j] == i)
            pparent[j] = pparent[i];
    for (j = ndict - 1; j >= 0; j--) {
        if (dpad[j] == i) {
            for (k = j; k < ndict - 1; k++) {
                dpad[k] = dpad[k + 1];
                td_cpy(dkey[k], dkey[k + 1]);
                td_cpy(dval[k], dval[k + 1]);
            }
            ndict--;
        } else if (dpad[j] > i) {
            dpad[j]--;
        }
    }
    for (j = i; j < npad - 1; j++) {
        pkind[j] = pkind[j + 1];
        td_cpy(pname[j], pname[j + 1]);
        px[j] = px[j + 1];
        py[j] = py[j + 1];
        pw[j] = pw[j + 1];
        ph[j] = ph[j + 1];
        pvis[j] = pvis[j + 1];
        pparent[j] = pparent[j + 1];
        pval[j] = pval[j + 1];
        pmin[j] = pmin[j + 1];
        pmax[j] = pmax[j + 1];
        pstep[j] = pstep[j + 1];
        pflag[j] = pflag[j + 1];
        td_cpy(ptext[j], ptext[j + 1]);
        td_cpy(plines[j], plines[j + 1]);
        td_cpy(paction[j], paction[j + 1]);
    }
    npad--;
    for (j = 0; j < npad; j++)
        if (pparent[j] > i)
            pparent[j]--;
    td_normalize();
    appdirty = 1;
    return 0;
}

/* Numeric value a pad contributes to an
 * expression or a {NAME} template reference. */
int td_numval(int i, int *ok)
{
    *ok = 1;
    if (pkind[i] == K_BASE ||
        pkind[i] == K_NUMIN ||
        pkind[i] == K_COUNTER ||
        pkind[i] == K_CALC ||
        pkind[i] == K_TIMER ||
        pkind[i] == K_BUTTON ||
        pkind[i] == K_CODE)
        return pval[i];
    *ok = 0;
    return 0;
}

/* ---- expression evaluation ---- */
static char *ep;
static int eerr;

static int is_ns(int c)
{
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') || c == '_';
}
static int is_nc(int c)
{
    return is_ns(c) || (c >= '0' && c <= '9');
}
static void skip_ws(void)
{
    while (*ep == ' ' || *ep == '\t')
        ep++;
}
static int parse_expr(void);

static int parse_atom(void)
{
    int v;
    int i;
    int ok;
    static char name[NAMELEN];
    skip_ws();
    if (*ep == '(') {
        ep++;
        v = parse_expr();
        skip_ws();
        if (*ep != ')')
            eerr = 1;
        else
            ep++;
        return v;
    }
    if (*ep == '-') {
        ep++;
        return -parse_atom();
    }
    if (*ep == '+') {
        ep++;
        return parse_atom();
    }
    if (*ep >= '0' && *ep <= '9') {
        v = 0;
        while (*ep >= '0' && *ep <= '9') {
            v = v * 10 + (*ep - '0');
            ep++;
        }
        return v;
    }
    if (is_ns(*ep)) {
        i = 0;
        while (is_nc(*ep) && i < NAMELEN - 1) {
            name[i] = *ep;
            i++;
            ep++;
        }
        name[i] = 0;
        i = td_find(name);
        if (i < 0) {
            eerr = 1;
            return 0;
        }
        v = td_numval(i, &ok);
        if (!ok)
            eerr = 1;
        return v;
    }
    eerr = 1;
    return 0;
}
static int parse_term(void)
{
    int v;
    int r;
    int op;
    v = parse_atom();
    for (;;) {
        skip_ws();
        op = *ep;
        if (op != '*' && op != '/' && op != '%')
            return v;
        ep++;
        r = parse_atom();
        if (op == '*')
            v = v * r;
        else if (r == 0) {
            eerr = 1;
            return 0;
        } else if (op == '/')
            v = v / r;
        else
            v = v % r;
    }
}
static int parse_expr(void)
{
    int v;
    int op;
    v = parse_term();
    for (;;) {
        skip_ws();
        op = *ep;
        if (op != '+' && op != '-')
            return v;
        ep++;
        if (op == '+')
            v = v + parse_term();
        else
            v = v - parse_term();
    }
}
int td_eval(char *s, int *ok)
{
    int v;
    ep = s;
    eerr = 0;
    v = parse_expr();
    skip_ws();
    if (*ep != 0)
        eerr = 1;
    *ok = !eerr;
    return v;
}

int td_loading;

/* Recompute calc pads until stable; a cycle
 * never stabilises and is an error.  Each
 * changed calc is distributed through its
 * base-pad ancestors: the base pad is the
 * distribution point for its subtree, and
 * its updates slot counts the calc
 * recomputations distributed through it
 * (load-time recomputation is not counted). */
int td_propagate(void)
{
    int round;
    int i;
    int v;
    int ok;
    int moved;
    for (round = 0; round < npad + 2; round++) {
        moved = 0;
        for (i = 0; i < npad; i++) {
            if (pkind[i] != K_CALC)
                continue;
            if (ptext[i][0] == 0)
                continue;
            v = td_eval(ptext[i], &ok);
            if (!ok)
                return -1;
            if (v != pval[i]) {
                int j;
                pval[i] = v;
                moved = 1;
                if (!td_loading) {
                    j = pparent[i];
                    while (j >= 0) {
                        if (pkind[j] == K_BASE)
                            pval[j]++;
                        j = pparent[j];
                    }
                }
            }
        }
        if (!moved)
            return 0;
    }
    return -1;
}

