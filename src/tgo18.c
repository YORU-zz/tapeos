/* tgo18.c - Tiny Go VM slice ops. */
#include "tgo.h"
int exec_slice(int op, int arg, int t, int fr)
{
    int at, av, bt, bv;
    switch (op) {
        case OP_LEN:
            popv(&at, &av);
            if (at == VT_STR) push(VT_INT, s_len(str_of(av)));
            else if (at == VT_SLICE) push(VT_INT, sl_len[av]);
            else if (at == VT_CHAN) push(VT_INT, ch_len[av]);
            else push(VT_INT, 0);
            fr_pc[t][fr]++; break;
        case OP_CAP:
            popv(&at, &av);
            if (at == VT_SLICE) push(VT_INT, SLICECAP);
            else if (at == VT_CHAN) push(VT_INT, ch_cap[av]);
            else push(VT_INT, 0);
            fr_pc[t][fr]++; break;
        case OP_MKSLICE: {
            int si, i, aat[SLICECAP], aav[SLICECAP];
            for (i = arg - 1; i >= 0; i--) {
                popv(&at, &av);
                if (i < SLICECAP) { aat[i] = at; aav[i] = av; }
            }
            si = new_slice();
            sl_len[si] = arg > SLICECAP ? SLICECAP : arg;
            for (i = 0; i < sl_len[si]; i++) {
                sl_t[si][i] = aat[i];
                sl_v[si][i] = aav[i];
            }
            push(VT_SLICE, si);
            fr_pc[t][fr]++; break;
        }
        case OP_MKSLICEN: {
            int si, i, len;
            popv(&bt, &bv); /* cap, ignored beyond cap */
            popv(&at, &av); /* len */
            len = av;
            if (len < 0) len = 0;
            if (len > SLICECAP) len = SLICECAP;
            si = new_slice();
            sl_len[si] = len;
            for (i = 0; i < len; i++) {
                sl_t[si][i] = VT_INT;
                sl_v[si][i] = 0;
            }
            push(VT_SLICE, si);
            fr_pc[t][fr]++; break;
        }
        case OP_APPEND: {
            int aat[8], aav[8], i, si, n;
            n = arg - 1;
            for (i = n - 1; i >= 0; i--) {
                popv(&at, &av);
                if (i < 8) { aat[i] = at; aav[i] = av; }
            }
            popv(&at, &av);
            if (at == VT_NIL) {
                si = new_slice();
            } else if (at == VT_SLICE &&
                       sl_len[av] + n <= SLICECAP) {
                si = av;
            } else if (at == VT_SLICE) {
                si = new_slice();
                sl_len[si] = sl_len[av] > SLICECAP ?
                    SLICECAP : sl_len[av];
                for (i = 0; i < sl_len[si]; i++) {
                    sl_t[si][i] = sl_t[av][i];
                    sl_v[si][i] = sl_v[av][i];
                }
            } else {
                seterr("append to non-slice");
                si = new_slice();
            }
            for (i = 0; i < n && sl_len[si] < SLICECAP; i++) {
                /* appending a slice with ... is not
                 * distinguished; elements appended */
                sl_t[si][sl_len[si]] = aat[i];
                sl_v[si][sl_len[si]] = aav[i];
                sl_len[si]++;
            }
            push(VT_SLICE, si);
            fr_pc[t][fr]++; break;
        }
        case OP_INDEX:
            popv(&bt, &bv); popv(&at, &av);
            if (at == VT_SLICE) {
                if (bv < 0 || bv >= sl_len[av])
                    seterr("panic: index out of range");
                else push(sl_t[av][bv], sl_v[av][bv]);
            } else if (at == VT_STR) {
                char *s;
                s = str_of(av);
                if (bv < 0 || bv >= s_len(s))
                    seterr("panic: index out of range");
                else push(VT_INT, s[bv] & 255);
            } else seterr("index of non-slice");
            fr_pc[t][fr]++; break;
        case OP_STOREIDX: {
            int vt, vv;
            popv(&vt, &vv);
            popv(&bt, &bv);
            popv(&at, &av);
            if (at == VT_SLICE && bv >= 0 && bv < sl_len[av]) {
                sl_t[av][bv] = vt;
                sl_v[av][bv] = vv;
            } else seterr("panic: index out of range");
            fr_pc[t][fr]++; break;
        }
        case OP_SLICE: {
            int hi, lo;
            popv(&bt, &hi);
            popv(&bt, &lo);
            popv(&at, &av);
            if (at == VT_SLICE) {
                int si, i, len;
                len = sl_len[av];
                if (hi < 0 || hi > len) hi = len;
                if (lo < 0) lo = 0;
                if (lo > hi) lo = hi;
                si = new_slice();
                sl_len[si] = hi - lo;
                for (i = 0; i < sl_len[si]; i++) {
                    sl_t[si][i] = sl_t[av][lo + i];
                    sl_v[si][i] = sl_v[av][lo + i];
                }
                push(VT_SLICE, si);
            } else if (at == VT_STR) {
                char *s;
                int len;
                s = str_of(av);
                len = s_len(s);
                if (hi < 0 || hi > len) hi = len;
                if (lo < 0) lo = 0;
                if (lo > hi) lo = hi;
                push(VT_STR, intern_str(s + lo, hi - lo));
            } else seterr("slice of non-slice");
            fr_pc[t][fr]++; break;
        }
        default: return 0;
    }
    return 1;
}
