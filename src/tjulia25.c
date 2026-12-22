/* tjulia25.c - Tiny Julia value printing */
#include "tjulia.h"

void print_val(int t, int a, int b, int repr)
{
    int i;
    if (t == V_NOTHING) { out_s("nothing"); return; }
    if (t == V_BOOL) {
        out_s(a ? "true" : "false");
        return;
    }
    if (t == V_INT) { out_n(a); return; }
    if (t == V_STR) {
        if (repr) out_c('"');
        out_s(&spool[a]);
        if (repr) out_c('"');
        return;
    }
    if (t == V_SYM) {
        out_c(':');
        out_s(name_str(a));
        return;
    }
    if (t == V_RANGE) {
        /* a = backing array [start, step, stop] */
        out_n(aea[a][0]);
        out_c(':');
        if (aea[a][1] != 1) {
            out_n(aea[a][1]);
            out_c(':');
        }
        out_n(aea[a][2]);
        return;
    }
    if (t == V_FUNC) {
        if (b == 1) {
            out_s("#");
            out_n(a);
            out_s(" (anonymous function)");
        } else {
            out_s(name_str(a));
            out_s(" (generic function)");
        }
        return;
    }
    if (t == V_ARR || t == V_TUPLE || t == V_DICT ||
        t == V_STRUCT) {
        if (t == V_STRUCT) {
            out_s(name_str(stname[atype[a]]));
            out_c('(');
            for (i = 0; i < alen[a]; i++) {
                if (i) out_s(", ");
                print_val(aet[a][i], aea[a][i],
                          aeb[a][i], 1);
            }
            out_c(')');
            return;
        }
        if (t == V_DICT) {
            out_s("Dict(");
            for (i = 0; i + 1 < alen[a]; i += 2) {
                if (i) out_s(", ");
                print_val(aet[a][i], aea[a][i],
                          aeb[a][i], 1);
                out_s(" => ");
                print_val(aet[a][i + 1], aea[a][i + 1],
                          aeb[a][i + 1], 1);
            }
            out_c(')');
            return;
        }
        out_c(t == V_TUPLE ? '(' : '[');
        for (i = 0; i < alen[a]; i++) {
            if (i) out_s(", ");
            print_val(aet[a][i], aea[a][i], aeb[a][i], 1);
        }
        if (t == V_TUPLE && alen[a] == 1) out_c(',');
        out_c(t == V_TUPLE ? ')' : ']');
        return;
    }
    out_s("nothing");
}
void val_to_str(int t, int a, int b, char *buf, int cap,
                int repr)
{
    int save_mode, save_len, save_cap;
    char *save_buf;
    save_mode = outmode;
    save_buf = outbuf;
    save_cap = outcap;
    save_len = outlen;
    outmode = 1;
    outbuf = buf;
    outcap = cap;
    outlen = 0;
    buf[0] = 0;
    print_val(t, a, b, repr);
    outmode = save_mode;
    outbuf = save_buf;
    outcap = save_cap;
    outlen = save_len;
}

/* ---- variables ---- */
