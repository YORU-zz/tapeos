/* tclasb.c - Tiny Pascal REAL (milli fixed
 * point) and set expressions, split from
 * tclas4.c for CC's per-file caps (B37).
 * REAL values are milliunits in the integer
 * core; sets are bitmasks over elements
 * 0..14 (so the mask stays positive in a
 * 16-bit int). */
#include "tclas.h"
void pas_skip_sep(void);
int pas_pkw(char *w);
int pas_ppeek(char *w);

int pas_parse_real_expr(void);
static int parse_real_atom(void)
{
    char name[NAMELEN];
    pas_skip_sep();
    if (*ep >= '0' && *ep <= '9') {
        int v;
        int frac;
        int scale;
        v = 0;
        while (*ep >= '0' && *ep <= '9') {
            v = v * 10 + (*ep - '0');
            ep++;
        }
        v = v * 1000;
        if (*ep == '.' && ep[1] >= '0' &&
            ep[1] <= '9') {
            ep++;
            frac = 0;
            scale = 100;
            while (*ep >= '0' && *ep <= '9') {
                if (scale > 0)
                    frac = frac +
                        (*ep - '0') * scale;
                scale = scale / 10;
                ep++;
            }
            v = v + frac;
        }
        return v;
    }
    if (*ep == '-') {
        ep++;
        return -parse_real_atom();
    }
    if (*ep == '+') {
        ep++;
        return parse_real_atom();
    }
    if (*ep == '(') {
        int v;
        ep++;
        v = pas_parse_real_expr();
        pas_skip_sep();
        if (*ep == ')')
            ep++;
        return v;
    }
    read_name(name);
    if (name[0]) {
        int i;
        pas_skip_sep();
        if (*ep == '.' && ep[1] != '.') {
            char fld[NAMELEN];
            int j;
            int k;
            ep++;
            read_name(fld);
            j = s_len(name);
            if (j < NAMELEN - 2) {
                name[j] = '.';
                j++;
                k = 0;
                while (fld[k] &&
                       j < NAMELEN - 1) {
                    name[j] = fld[k];
                    j++;
                    k++;
                }
                name[j] = 0;
            }
        }
        i = find_var(name);
        if (i >= 0 && vtype[i] == 3)
            return vival[i];
        return get_ival(name, -1) * 1000;
    }
    return 0;
}
static int parse_real_mul(void)
{
    int v;
    v = parse_real_atom();
    for (;;) {
        pas_skip_sep();
        if (*ep == '*') {
            ep++;
            v = v * parse_real_atom() / 1000;
        } else if (*ep == '/') {
            int d;
            ep++;
            d = parse_real_atom();
            v = d ? v * 1000 / d : 0;
        } else
            break;
    }
    return v;
}
int pas_parse_real_expr(void)
{
    int v;
    v = parse_real_mul();
    for (;;) {
        pas_skip_sep();
        if (*ep == '+') {
            ep++;
            v = v + parse_real_mul();
        } else if (*ep == '-') {
            ep++;
            v = v - parse_real_mul();
        } else
            break;
    }
    return v;
}
void pas_out_real(int milli, int w, int d)
{
    char buf[24];
    int i;
    int neg;
    int ip;
    int fp;
    int l;
    neg = milli < 0;
    if (neg)
        milli = -milli;
    ip = milli / 1000;
    fp = milli % 1000;
    if (d >= 0) {
        int div;
        int k;
        div = 1;
        for (k = d; k < 3; k++)
            div = div * 10;
        fp = (fp + div / 2) / div;
        if (fp * div >= 1000) {
            ip++;
            fp = 0;
        }
    }
    i = 0;
    if (neg)
        buf[i++] = '-';
    {
        char nb[12];
        int j;
        j = 11;
        nb[j] = 0;
        if (ip == 0)
            nb[--j] = '0';
        while (ip > 0) {
            nb[--j] = '0' + ip % 10;
            ip = ip / 10;
        }
        while (nb[j])
            buf[i++] = nb[j++];
    }
    if (d < 0) {
        if (fp) {
            char fb[4];
            int fl;
            int k;
            fb[0] = '0' + fp / 100;
            fb[1] = '0' + (fp / 10) % 10;
            fb[2] = '0' + fp % 10;
            fb[3] = 0;
            fl = 3;
            while (fl > 0 && fb[fl - 1] == '0')
                fl--;
            buf[i++] = '.';
            for (k = 0; k < fl; k++)
                buf[i++] = fb[k];
        }
    } else if (d > 0) {
        int k;
        int div;
        buf[i++] = '.';
        div = 1;
        for (k = 1; k < d; k++)
            div = div * 10;
        for (k = 0; k < d; k++) {
            buf[i++] = '0' + (fp / div) % 10;
            div = div / 10;
        }
    }
    buf[i] = 0;
    l = s_len(buf);
    while (l < w) {
        out_c(' ');
        l++;
    }
    out_s(buf);
}

int pas_parse_set_expr(void);
static int parse_set_atom(void)
{
    char name[NAMELEN];
    pas_skip_sep();
    if (*ep == '[') {
        int mask;
        mask = 0;
        ep++;
        for (;;) {
            int lo;
            int hi;
            int k;
            pas_skip_sep();
            if (*ep == ']' || *ep == 0)
                break;
            lo = parse_expr();
            hi = lo;
            pas_skip_sep();
            if (*ep == '.' && ep[1] == '.') {
                ep++;
                ep++;
                hi = parse_expr();
            }
            for (k = lo; k <= hi; k++)
                if (k >= 0 && k <= 14)
                    mask = mask | (1 << k);
            pas_skip_sep();
            if (*ep == ',') {
                ep++;
                continue;
            }
            break;
        }
        pas_skip_sep();
        if (*ep == ']')
            ep++;
        return mask;
    }
    if (*ep == '(') {
        int v;
        ep++;
        v = pas_parse_set_expr();
        pas_skip_sep();
        if (*ep == ')')
            ep++;
        return v;
    }
    read_name(name);
    if (name[0])
        return get_ival(name, -1);
    return 0;
}
static int parse_set_mul(void)
{
    int v;
    v = parse_set_atom();
    for (;;) {
        pas_skip_sep();
        if (*ep == '*') {
            ep++;
            v = v & parse_set_atom();
        } else
            break;
    }
    return v;
}
int pas_parse_set_expr(void)
{
    int v;
    v = parse_set_mul();
    for (;;) {
        pas_skip_sep();
        if (*ep == '+') {
            ep++;
            v = v | parse_set_mul();
        } else if (*ep == '-') {
            ep++;
            v = v & ~parse_set_mul();
        } else
            break;
    }
    return v;
}
void pas_out_set(int mask)
{
    int i;
    int first;
    first = 1;
    out_c('[');
    for (i = 0; i <= 14; i++) {
        if (mask & (1 << i)) {
            if (!first)
                out_s(", ");
            first = 0;
            out_i(i);
        }
    }
    out_c(']');
}
