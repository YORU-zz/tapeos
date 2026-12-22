/* tjulia36.c - Tiny Julia index assign */
#include "tjulia.h"

extern int lastident;
void set_index(int ct, int ca, int cb,
               int it, int ia, int ib,
               int vt, int va, int vb)
{
    int idx, i;
    (void)cb;
    (void)ib;
    if (ct == V_DICT) {
        for (i = 0; i + 1 < alen[ca]; i += 2) {
            if (aet[ca][i] == it &&
                ((it == V_STR &&
                  s_eq(&spool[aea[ca][i]],
                       &spool[ia])) ||
                 (it != V_STR && aea[ca][i] == ia))) {
                aet[ca][i + 1] = vt;
                aea[ca][i + 1] = va;
                aeb[ca][i + 1] = vb;
                return;
            }
        }
        arr_push(ca, it, ia, ib);
        arr_push(ca, vt, va, vb);
        return;
    }
    if (ct == V_ARR) {
        idx = to_int(it, ia, ib);
        if (idx < 1 || idx > alen[ca]) {
            setpending("BoundsError");
            return;
        }
        aet[ca][idx - 1] = vt;
        aea[ca][idx - 1] = va;
        aeb[ca][idx - 1] = vb;
        return;
    }
    seterr("not indexable for assignment");
}
void field_value(int ct, int ca, int cb, int fname,
                 int eval)
{
    int i, st;
    (void)cb;
    if (!eval) { push_nothing(); return; }
    if (ct == V_STRUCT) {
        st = atype[ca];
        for (i = 0; i < stnfield[st]; i++) {
            if (stfield[st][i] == fname) {
                push_val(aet[ca][i], aea[ca][i],
                         aeb[ca][i]);
                return;
            }
        }
        seterr2("no field ", name_str(fname));
        push_nothing();
        return;
    }
    if (ct == V_TUPLE) {
        /* named-tuple flavour: field by position
           name is not tracked; error */
        seterr("tuple has no named fields here");
        push_nothing();
        return;
    }
    seterr2("no field ", name_str(fname));
    push_nothing();
}
int val_equal(int t1, int a1, int b1,
              int t2, int a2, int b2)
{
    int i;
    if (t1 == V_INT && t2 == V_BOOL) t2 = V_INT;
    if (t1 == V_BOOL && t2 == V_INT) t1 = V_INT;
    if (t1 != t2) return 0;
    if (t1 == V_STR)
        return s_eq(&spool[a1], &spool[a2]);
    if (t1 == V_ARR || t1 == V_TUPLE ||
        t1 == V_DICT || t1 == V_STRUCT) {
        if (alen[a1] != alen[a2]) return 0;
        for (i = 0; i < alen[a1]; i++)
            if (!val_equal(aet[a1][i], aea[a1][i],
                           aeb[a1][i], aet[a2][i],
                           aea[a2][i], aeb[a2][i]))
                return 0;
        return 1;
    }
    if (t1 == V_RANGE)
        return aea[a1][0] == aea[a2][0] &&
               aea[a1][1] == aea[a2][1] &&
               aea[a1][2] == aea[a2][2];
    (void)b1;
    (void)b2;
    return a1 == a2;
}
