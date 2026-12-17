#include "tperl.h"
Val *do_sprintf(Val *fmt, Val **args, int n)
{
    SBuf b;
    int i, ai = 0;
    sb_init(&b);
    if (!fmt) return sb_val(&b);
    for (i = 0; i < fmt->len; i++) {
        int c = (unsigned char)fmt->s[i];
        int left = 0, zero = 0, width = 0;
        int prec = -1;
        char spec;
        Val *a;
        char tmp[64];
        int tlen;
        if (c != '%') { sb_ch(&b, c); continue; }
        i++;
        if (i >= fmt->len) break;
        if (fmt->s[i] == '%') {
            sb_ch(&b, '%');
            continue;
        }
        while (i < fmt->len &&
               (fmt->s[i] == '-' || fmt->s[i] == '0' ||
                fmt->s[i] == '+' || fmt->s[i] == ' ')) {
            if (fmt->s[i] == '-') left = 1;
            if (fmt->s[i] == '0') zero = 1;
            i++;
        }
        while (i < fmt->len && isdig(fmt->s[i]))
            width = width * 10 + (fmt->s[i++] - '0');
        if (i < fmt->len && fmt->s[i] == '.') {
            i++;
            prec = 0;
            while (i < fmt->len && isdig(fmt->s[i]))
                prec = prec * 10 +
                       (fmt->s[i++] - '0');
        }
        if (i >= fmt->len) break;
        spec = fmt->s[i];
        a = ai < n ? args[ai++] : 0;
        tmp[0] = 0;
        if (spec == 's') {
            int j, m = a ? a->len : 0;
            if (prec >= 0 && m > prec) m = prec;
            if (m > 63) m = 63;
            for (j = 0; j < m; j++)
                tmp[j] = a->s[j];
            tmp[m] = 0;
        } else if (spec == 'c') {
            tmp[0] = a ? (char)a->num : 0;
            tmp[1] = 0;
        } else if (spec == 'f' || spec == 'e' ||
                   spec == 'g') {
            long m = a ? v_milli(a) : 0;
            int pr = prec < 0 ? 6 : prec;
            long ip = m / 1000;
            long fp = m % 1000;
            char *q;
            if (fp < 0) fp = -fp;
            if (m < 0 && ip == 0) {
                tmp[0] = '-'; tmp[1] = '0';
                tmp[2] = 0;
            } else fmt_long(ip, tmp);
            q = tmp + slen(tmp);
            if (pr > 0) {
                int j;
                long scale = 1;
                *q++ = '.';
                for (j = 0; j < pr; j++) {
                    scale *= 10;
                }
                /* fp is milli; scale to pr digits */
                {
                    long f = fp;
                    int digits = 3;
                    while (digits < pr) {
                        f *= 10; digits++;
                    }
                    while (digits > pr) {
                        f /= 10; digits--;
                    }
                    /* print with leading zeros */
                    {
                        char ftmp[16];
                        int fl;
                        fmt_long(f, ftmp);
                        fl = slen(ftmp);
                        for (j = fl; j < pr; j++)
                            *q++ = '0';
                        scpy(q, ftmp);
                        q += fl;
                    }
                }
                *q = 0;
            }
            if (spec == 'g') {
                /* trim trailing zeros */
                q = tmp + slen(tmp);
                while (q > tmp && q[-1] == '0')
                    *--q = 0;
                if (q > tmp && q[-1] == '.')
                    *--q = 0;
            }
        } else if (spec == 'x' || spec == 'X' ||
                   spec == 'o' || spec == 'b') {
            unsigned long u = a ?
                (unsigned long)(a->flg & 1 ?
                    a->num / 1000 : a->num) : 0;
            int base = spec == 'o' ? 8 :
                       spec == 'b' ? 2 : 16;
            char rev[40];
            int j = 0, k = 0;
            if (u == 0) rev[j++] = '0';
            while (u) {
                int d = (int)(u % base);
                rev[j++] = d < 10 ? '0' + d :
                    (spec == 'X' ? 'A' : 'a') +
                    d - 10;
                u /= base;
            }
            while (j) tmp[k++] = rev[--j];
            tmp[k] = 0;
        } else {
            /* d i u */
            long v = a ? (a->flg & 1 ?
                          a->num / 1000 : a->num) : 0;
            if (spec == 'u' && v < 0)
                fmt_long(v & 0x7fffffffL, tmp);
            else fmt_long(v, tmp);
        }
        tlen = slen(tmp);
        if (!left && width > tlen) {
            int pad = width - tlen;
            if (zero && spec != 's' &&
                tmp[0] == '-') {
                sb_ch(&b, '-');
                while (pad--) sb_ch(&b, '0');
                sb_add(&b, tmp + 1);
                continue;
            }
            while (pad--)
                sb_ch(&b, zero && spec != 's' ?
                      '0' : ' ');
        }
        sb_add(&b, tmp);
        if (left && width > tlen) {
            int pad = width - tlen;
            while (pad--) sb_ch(&b, ' ');
        }
    }
    return sb_val(&b);
}

char *block_end(char *body)
{
    char *save = p;
    char *end;
    p = body;
    /* scan to matching } */
    {
        int depth = 1;
        while (*p && depth > 0) {
            int c = (unsigned char)*p;
            if (c == '\'' || c == '"' ||
                c == '`') {
                int len;
                char *s;
                p++;
                s = read_delimited(c, &len);
                hfree(s);
                continue;
            }
            if (c == '#') {
                while (*p && *p != '\n') p++;
                continue;
            }
            if (c == '{') depth++;
            else if (c == '}') depth--;
            p++;
        }
        end = p;
    }
    p = save;
    return end;
}

