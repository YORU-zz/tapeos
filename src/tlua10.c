/* tlua10.c - Tiny Lua builtin helpers */
#include "tlua.h"

Val *tl_ret1(Val *v)
{
    mn = 1;
    mvals[0] = *v;
    return mk(v->t, v->n, v->s);
}
int tl_arg_int(Val *args, int nargs, int i, int def)
{
    int ok;
    if (i >= nargs)
        return def;
    return to_int(&args[i], &ok);
}
void tl_arg_str(Val *args, int nargs, int i,
                    char *buf, int cap)
{
    if (i >= nargs) {
        buf[0] = 0;
        return;
    }
    val_str(&args[i], buf, cap);
}
int tl_norm_index(int i, int len, int def)
{
    if (i == 0)
        return def;
    if (i < 0)
        i = len + i + 1;
    return i;
}
Val *tl_do_print(Val *args, int nargs, int newline)
{
    char buf[64];
    int i;
    for (i = 0; i < nargs; i++) {
        if (i > 0 && newline)
            __cc_conout('\t');
        if (args[i].t == T_STR) {
            out_s(args[i].s);
        } else {
            val_str(&args[i], buf, 64);
            out_s(buf);
        }
    }
    if (newline)
        out_s("\r\n");
    mn = 0;
    return mknil();
}
Val *tl_str_format(Val *args, int nargs)
{
    char fmt[128];
    char out[256];
    char piece[128];
    int i;
    int j;
    int ai;
    tl_arg_str(args, nargs, 0, fmt, 128);
    i = 0;
    j = 0;
    ai = 1;
    while (fmt[i] && j < 250) {
        int width;
        int left;
        int zero;
        int plen;
        int pad;
        if (fmt[i] != '%') {
            out[j] = fmt[i];
            j++;
            i++;
            continue;
        }
        i++;
        if (fmt[i] == '%') {
            out[j] = '%';
            j++;
            i++;
            continue;
        }
        left = 0;
        zero = 0;
        width = 0;
        if (fmt[i] == '-') {
            left = 1;
            i++;
        }
        if (fmt[i] == '0') {
            zero = 1;
            i++;
        }
        while (fmt[i] >= '0' && fmt[i] <= '9') {
            width = width * 10 + fmt[i] - '0';
            i++;
        }
        piece[0] = 0;
        if (fmt[i] == 'd' || fmt[i] == 'i') {
            int_str(tl_arg_int(args, nargs, ai, 0), piece);
            ai++;
        } else if (fmt[i] == 's') {
            tl_arg_str(args, nargs, ai, piece, 128);
            ai++;
        } else if (fmt[i] == 'c') {
            piece[0] = tl_arg_int(args, nargs, ai, 32);
            piece[1] = 0;
            ai++;
        } else if (fmt[i] == 'q') {
            char inner[120];
            int k;
            int w;
            tl_arg_str(args, nargs, ai, inner, 120);
            ai++;
            w = 0;
            piece[w] = '"';
            w++;
            for (k = 0; inner[k] && w < 150; k++) {
                if (inner[k] == '"' || inner[k] == '\\') {
                    piece[w] = '\\';
                    w++;
                }
                piece[w] = inner[k];
                w++;
            }
            piece[w] = '"';
            piece[w+1] = 0;
        } else if (fmt[i] == 'x' || fmt[i] == 'X') {
            int v;
            int k;
            char rev[16];
            v = tl_arg_int(args, nargs, ai, 0);
            ai++;
            k = 0;
            if (v == 0)
                rev[k++] = '0';
            while (v > 0) {
                int d;
                d = v % 16;
                rev[k] = d < 10 ? '0' + d :
                    (fmt[i] == 'x' ? 'a' : 'A') + d - 10;
                k++;
                v = v / 16;
            }
            plen = 0;
            while (k > 0) {
                k--;
                piece[plen] = rev[k];
                plen++;
            }
            piece[plen] = 0;
        } else {
            piece[0] = fmt[i];
            piece[1] = 0;
        }
        if (fmt[i])
            i++;
        plen = s_len(piece);
        pad = width > plen ? width - plen : 0;
        if (!left) {
            while (pad > 0 && j < 250) {
                out[j] = zero ? '0' : ' ';
                j++;
                pad--;
            }
        }
        {
            int k;
            for (k = 0; piece[k] && j < 250; k++) {
                out[j] = piece[k];
                j++;
            }
        }
        if (left) {
            while (pad > 0 && j < 250) {
                out[j] = ' ';
                j++;
                pad--;
            }
        }
    }
    out[j] = 0;
    return tl_ret1(tl_mkstr(out));
}
int tl_find_sub(char *s, char *pat, int start)
{
    int i;
    int j;
    int ls;
    int lp;
    ls = s_len(s);
    lp = s_len(pat);
    if (lp == 0)
        return start <= ls + 1 ? start : -1;
    for (i = start - 1; i + lp <= ls; i++) {
        for (j = 0; j < lp; j++) {
            if (s[i+j] != pat[j])
                break;
        }
        if (j == lp)
            return i + 1;
    }
    return -1;
}
