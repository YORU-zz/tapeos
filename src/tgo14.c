/* tgo14.c - Tiny Go package builtins. */
#include "tgo.h"
void do_pkg(int arg)
{
    int argc, c, at[8], av[8], i, n;
    argc = arg / 256;
    c = arg % 256;
    n = argc > 8 ? 8 : argc;
    for (i = argc - 1; i >= 0; i--) {
        int t, v;
        popv(&t, &v);
        if (i < 8) { at[i] = t; av[i] = v; }
    }
    if (c == 1) push(VT_BOOL, str_find(str_of(av[0]),
                        str_of(av[1])) != 0);
    else if (c == 2) {
        char *a, *b; int ok;
        a = str_of(av[0]); b = str_of(av[1]); ok = 1;
        for (i = 0; b[i]; i++) if (a[i] != b[i]) ok = 0;
        push(VT_BOOL, ok);
    } else if (c == 3) {
        char *a, *b; int la, lb, ok;
        a = str_of(av[0]); b = str_of(av[1]);
        la = s_len(a); lb = s_len(b); ok = la >= lb;
        if (ok) for (i = 0; i < lb; i++)
            if (a[la - lb + i] != b[i]) ok = 0;
        push(VT_BOOL, ok);
    } else if (c == 4 || c == 5) {
        char buf[256]; char *a;
        a = str_of(av[0]);
        for (i = 0; a[i] && i < 255; i++) {
            int ch;
            ch = a[i] & 255;
            if (c == 4 && ch >= 'a' && ch <= 'z') ch -= 32;
            if (c == 5 && ch >= 'A' && ch <= 'Z') ch += 32;
            buf[i] = ch;
        }
        buf[i] = 0;
        push(VT_STR, intern_str(buf, i));
    } else if (c == 6) {
        char buf[256]; char *a; int k, m;
        a = str_of(av[0]); m = 0;
        for (k = 0; k < av[1]; k++)
            for (i = 0; a[i] && m < 255; i++) buf[m++] = a[i];
        buf[m] = 0;
        push(VT_STR, intern_str(buf, m));
    } else if (c == 7) {
        char *p;
        p = str_find(str_of(av[0]), str_of(av[1]));
        push(VT_INT, p ? (int)(p - str_of(av[0])) : -1);
    } else if (c == 8) { /* Join(slice, sep) */
        char buf[256]; int m, j;
        m = 0;
        for (i = 0; i < sl_len[av[0]]; i++) {
            char *s;
            if (i) {
                s = str_of(av[1]);
                for (j = 0; s[j] && m < 255; j++) buf[m++] = s[j];
            }
            s = str_of(sl_v[av[0]][i]);
            for (j = 0; s[j] && m < 255; j++) buf[m++] = s[j];
        }
        buf[m] = 0;
        push(VT_STR, intern_str(buf, m));
    } else if (c == 9) { /* Split(s, sep) */
        int si, start, j;
        char *a, *sep;
        si = new_slice();
        a = str_of(av[0]); sep = str_of(av[1]);
        start = 0;
        for (i = 0;; i++) {
            int match;
            match = sep[0] && a[i] == sep[0];
            if (match) {
                for (j = 0; sep[j]; j++)
                    if (a[i + j] != sep[j]) match = 0;
            }
            if (match || a[i] == 0) {
                if (sl_len[si] < SLICECAP) {
                    sl_t[si][sl_len[si]] = VT_STR;
                    sl_v[si][sl_len[si]] =
                        intern_str(a + start, i - start);
                    sl_len[si]++;
                }
                if (a[i] == 0) break;
                i += s_len(sep) - 1;
                start = i + 1;
            }
        }
        push(VT_SLICE, si);
    } else if (c == 10) {
        char *a; int lo, hi;
        a = str_of(av[0]);
        lo = 0; hi = s_len(a);
        while (lo < hi && (a[lo] == ' ' || a[lo] == '\t' ||
               a[lo] == '\n' || a[lo] == '\r')) lo++;
        while (hi > lo && (a[hi-1] == ' ' || a[hi-1] == '\t' ||
               a[hi-1] == '\n' || a[hi-1] == '\r')) hi--;
        push(VT_STR, intern_str(a + lo, hi - lo));
    } else if (c == 11) { /* ReplaceAll */
        char buf[256]; char *a, *o, *nw;
        int m, j;
        a = str_of(av[0]); o = str_of(av[1]); nw = str_of(av[2]);
        m = 0;
        for (i = 0; a[i] && m < 255; i++) {
            int match;
            match = o[0] && a[i] == o[0];
            if (match) for (j = 0; o[j]; j++)
                if (a[i + j] != o[j]) match = 0;
            if (match) {
                for (j = 0; nw[j] && m < 255; j++) buf[m++] = nw[j];
                i += s_len(o) - 1;
            } else buf[m++] = a[i];
        }
        buf[m] = 0;
        push(VT_STR, intern_str(buf, m));
    } else if (c == 12) { /* Itoa */
        char buf[12]; int v, neg, m;
        v = av[0]; neg = v < 0; m = 0;
        if (v == 0) buf[m++] = '0';
        if (v == -32768) { push(VT_STR,
            intern_str("-32768", 6)); return; }
        if (neg) v = -v;
        {
            char rev[12]; int r;
            r = 0;
            while (v > 0) { rev[r++] = '0' + v % 10; v /= 10; }
            if (neg) buf[m++] = '-';
            while (r > 0) buf[m++] = rev[--r];
        }
        buf[m] = 0;
        push(VT_STR, intern_str(buf, m));
    } else if (c == 13) { /* Atoi: single value
                             (error return dropped) */
        char *a; int v, neg;
        a = str_of(av[0]); v = 0; neg = 0; i = 0;
        if (a[i] == '-') { neg = 1; i++; }
        for (; a[i] >= '0' && a[i] <= '9'; i++)
            v = v * 10 + a[i] - '0';
        push(VT_INT, neg ? -v : v);
    } else if (c == 14) { /* Sqrt int */
        int v, r;
        v = av[0]; r = 0;
        while ((r + 1) * (r + 1) <= v && r < 200) r++;
        push(VT_INT, r);
    } else if (c == 15) push(VT_INT, av[0] < 0 ? -av[0] : av[0]);
    else if (c == 16) push(VT_INT, av[0] > av[1] ? av[0] : av[1]);
    else if (c == 17) push(VT_INT, av[0] < av[1] ? av[0] : av[1]);
    else if (c == 18) {
        int r, k;
        r = 1;
        for (k = 0; k < av[1]; k++) r = wrap16(r * av[0]);
        push(VT_INT, r);
    } else if (c == 19) { /* sort.Ints in place */
        int si, j, tmp_t, tmp_v;
        si = av[0];
        for (i = 0; i < sl_len[si]; i++)
            for (j = i + 1; j < sl_len[si]; j++)
                if (sl_v[si][j] < sl_v[si][i]) {
                    tmp_t = sl_t[si][i]; tmp_v = sl_v[si][i];
                    sl_t[si][i] = sl_t[si][j];
                    sl_v[si][i] = sl_v[si][j];
                    sl_t[si][j] = tmp_t; sl_v[si][j] = tmp_v;
                }
        push(VT_NIL, 0);
    } else if (c == 20) { /* Sprintf: reuse print
                             into stdout is wrong;
                             simple %d/%s build */
        char buf[256]; char *f; int m, ai;
        f = str_of(av[0]); m = 0; ai = 1;
        for (i = 0; f[i] && m < 255; i++) {
            if (f[i] == '%' && f[i+1] && ai < n) {
                i++;
                if (f[i] == 's' || f[i] == 'v') {
                    char *s;
                    if (at[ai] == VT_STR) {
                        s = str_of(av[ai]);
                        while (*s && m < 255) buf[m++] = *s++;
                    } else if (at[ai] == VT_BOOL) {
                        s = av[ai] ? "true" : "false";
                        while (*s && m < 255) buf[m++] = *s++;
                    } else {
                        char nb[12]; int v, r;
                        v = av[ai]; r = 0;
                        if (v == 0) nb[r++] = '0';
                        if (v < 0) { buf[m++] = '-'; v = -v; }
                        {
                            char rev[12]; int q;
                            q = 0;
                            while (v > 0) {
                                rev[q++] = '0' + v % 10;
                                v /= 10;
                            }
                            while (q > 0) nb[r++] = rev[--q];
                        }
                        nb[r] = 0;
                        for (r = 0; nb[r] && m < 255; r++)
                            buf[m++] = nb[r];
                    }
                    ai++;
                } else if (f[i] == '%') buf[m++] = '%';
                else { buf[m++] = '%'; buf[m++] = f[i]; }
            } else buf[m++] = f[i];
        }
        buf[m] = 0;
        push(VT_STR, intern_str(buf, m));
    } else if (c == 21) { /* copy(dst, src) */
        int cnt;
        cnt = sl_len[av[0]] < sl_len[av[1]] ?
            sl_len[av[0]] : sl_len[av[1]];
        for (i = 0; i < cnt; i++) {
            sl_t[av[0]][i] = sl_t[av[1]][i];
            sl_v[av[0]][i] = sl_v[av[1]][i];
        }
        push(VT_INT, cnt);
    } else push(VT_NIL, 0);
    (void)at;
}

