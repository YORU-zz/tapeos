/* tgo13.c - Tiny Go print/package builtins. */
#include "tgo.h"
void do_print(int argc, int newline, int isfmt)
{
    int at[16], av[16], i, n;
    n = argc > 16 ? 16 : argc;
    for (i = argc - 1; i >= 0; i--) {
        int t, v;
        popv(&t, &v);
        if (i < 16) { at[i] = t; av[i] = v; }
    }
    if (isfmt) {
        char *f;
        int ai;
        if (n == 0) return;
        f = str_of(av[0]);
        ai = 1;
        for (i = 0; f[i]; i++) {
            if (f[i] != '%') { __cc_conout(f[i] & 255); continue; }
            i++;
            if (f[i] == '%') { __cc_conout('%'); continue; }
            /* skip width/flags */
            while ((f[i] >= '0' && f[i] <= '9') || f[i] == '-' ||
                   f[i] == '+' || f[i] == ' ' || f[i] == '.')
                i++;
            if (ai >= n) { out_s("%!"); continue; }
            if (f[i] == 'd' || f[i] == 'v' || f[i] == 's' ||
                f[i] == 't' || f[i] == 'q' || f[i] == 'c') {
                if (f[i] == 'c') __cc_conout(av[ai] & 255);
                else if (f[i] == 'q') {
                    __cc_conout('"');
                    print_val(at[ai], av[ai]);
                    __cc_conout('"');
                } else print_val(at[ai], av[ai]);
                ai++;
            } else {
                __cc_conout('%');
                if (f[i]) __cc_conout(f[i] & 255);
            }
        }
        return;
    }
    for (i = 0; i < n; i++) {
        if (i > 0 && (newline || (at[i] != VT_STR &&
                                 at[i - 1] != VT_STR)))
            out_s(" ");
        print_val(at[i], av[i]);
    }
    if (newline) out_s("\r\n");
}

