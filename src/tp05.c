#include "tperl.h"
void rx_piece(void)
{
    char *save_pat = rx_pat;
    int start = rx_atom();
    int end = rx_n;
    int c = (unsigned char)*rx_pat;
    int greedy = 1, mn = -1, mx = -1;
    if (c == '*') { mn = 0; mx = -1; rx_pat++; }
    else if (c == '+') { mn = 1; mx = -1; rx_pat++; }
    else if (c == '?') { mn = 0; mx = 1; rx_pat++; }
    else if (c == '{') {
        char *q = rx_pat + 1;
        int a = 0, b = -2, any = 0;
        while (isdig(*q)) {
            a = a * 10 + (*q - '0'); q++; any = 1;
        }
        if (*q == ',') {
            q++;
            if (isdig(*q)) {
                b = 0;
                while (isdig(*q)) {
                    b = b * 10 + (*q - '0'); q++;
                }
            } else b = -1;
        } else b = a;
        if (any && *q == '}') {
            mn = a; mx = b;
            rx_pat = q + 1;
        }
    }
    if (mn < 0) return;
    if (*rx_pat == '?') { greedy = 0; rx_pat++; }
    if (*rx_pat == '+') rx_pat++; /* possessive: ignore */
    if (mx == 1 && mn == 0) {
        /* ? : SPLIT over atom */
        int i;
        /* shift code [start,end) right by 1 */
        for (i = rx_n; i > start; i--)
            rx_code[i] = rx_code[i-1];
        rx_n++;
        end++;
        for (i = start + 1; i < rx_n; i++) {
            if (rx_code[i].op == 8 ||
                rx_code[i].op == 9) {
                if (rx_code[i].a >= start)
                    rx_code[i].a++;
                if (rx_code[i].op == 8 &&
                    rx_code[i].b >= start)
                    rx_code[i].b++;
            }
        }
        rx_code[start].op = 8;
        rx_code[start].a = greedy ? start + 1 : end;
        rx_code[start].b = greedy ? end : start + 1;
        return;
    }
    if (mn == 0 && mx == -1) {
        /* * : L: SPLIT body,next ; body ; JMP L */
        int i, split_pc = start;
        for (i = rx_n; i > start; i--)
            rx_code[i] = rx_code[i-1];
        rx_n++;
        end++;
        for (i = start + 1; i < rx_n; i++) {
            if (rx_code[i].op == 8 ||
                rx_code[i].op == 9) {
                if (rx_code[i].a >= start)
                    rx_code[i].a++;
                if (rx_code[i].op == 8 &&
                    rx_code[i].b >= start)
                    rx_code[i].b++;
            }
        }
        rx_code[split_pc].op = 8;
        rx_code[split_pc].a = greedy ? start + 1
                                     : end + 1;
        rx_code[split_pc].b = greedy ? end + 1
                                     : start + 1;
        rx_emit(9, split_pc, 0);
        return;
    }
    if (mn == 1 && mx == -1) {
        /* + : body ; SPLIT body,next */
        int sp = rx_emit(8, 0, 0);
        rx_code[sp].a = greedy ? start : sp + 1;
        rx_code[sp].b = greedy ? sp + 1 : start;
        return;
    }
    /* {n,m}: atom already compiled once.
     * Recompile copies from save_pat. */
    {
        int i, total = mx < 0 ? mn : mx;
        if (total > 32) total = 32;
        if (mn == 0) {
            /* make the first copy optional by
             * wrapping whole thing: simplest is
             * to treat as ?-chain below */
        }
        /* copies 2..total */
        for (i = 1; i < total; i++) {
            char *after = rx_pat;
            rx_pat = save_pat;
            if (i >= mn) {
                /* optional copy: SPLIT */
                int sp = rx_emit(8, 0, 0);
                int body = rx_n;
                rx_atom();
                rx_code[sp].a = greedy ? body : rx_n;
                rx_code[sp].b = greedy ? rx_n : body;
            } else {
                rx_atom();
            }
            rx_pat = after;
        }
        if (mn == 0 && total >= 1) {
            /* first copy must become optional:
             * insert SPLIT at start shifting
             * everything; fix absolute targets
             * >= start by +1 (only SPLIT/JMP
             * operands in the shifted region and
             * the copies just made). */
            int i2;
            for (i2 = rx_n; i2 > start; i2--)
                rx_code[i2] = rx_code[i2-1];
            rx_n++;
            for (i2 = start + 1; i2 < rx_n; i2++) {
                if (rx_code[i2].op == 8 ||
                    rx_code[i2].op == 9) {
                    if (rx_code[i2].a >= start)
                        rx_code[i2].a++;
                    if (rx_code[i2].op == 8 &&
                        rx_code[i2].b >= start)
                        rx_code[i2].b++;
                }
            }
            rx_code[start].op = 8;
            rx_code[start].a = greedy ? start + 1
                                      : rx_n;
            rx_code[start].b = greedy ? rx_n
                                      : start + 1;
        }
        if (mx < 0) {
            /* {n,} : after n copies, star loop
             * over one more copy */
            char *after = rx_pat;
            int sp = rx_emit(8, 0, 0);
            int body = rx_n;
            rx_pat = save_pat;
            rx_atom();
            rx_pat = after;
            rx_emit(9, sp, 0);
            rx_code[sp].a = greedy ? body : rx_n;
            rx_code[sp].b = greedy ? rx_n : body;
        }
    }
    (void)end;
}

