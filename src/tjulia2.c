/* tjulia2.c - Tiny Julia expression parser/eval */
#include "tjulia.h"

int lastident;
int inindex;
int curlen;
int norange;
int gen_forbidden;
int lastwasnum;

void state_save(int *st, char *ss)
{
    st[0] = spos;
    st[1] = tok;
    st[2] = tokval;
    st[3] = tokname;
    st[4] = brdepth;
    st[5] = tokstart;
    s_copy(ss, tokstr, 32);
}
void state_restore(char *srcp, int *st, char *ss)
{
    src = srcp;
    spos = st[0];
    tok = st[1];
    tokval = st[2];
    tokname = st[3];
    brdepth = st[4];
    tokstart = st[5];
    s_copy(tokstr, ss, 32);
}
int is_block_kw(void)
{
    return is_kw("function") || is_kw("if") ||
           is_kw("for") || is_kw("while") ||
           is_kw("begin") || is_kw("let") ||
           is_kw("try") || is_kw("struct") ||
           is_kw("module") || is_kw("quote");
}
int is_reserved(void)
{
    return is_block_kw() || is_kw("end") ||
           is_kw("else") || is_kw("elseif") ||
           is_kw("return") || is_kw("break") ||
           is_kw("continue") || is_kw("in") ||
           is_kw("isa") || is_kw("where") ||
           is_kw("catch") || is_kw("finally") ||
           is_kw("do") || is_kw("local") ||
           is_kw("global") || is_kw("const") ||
           is_kw("mutable") || is_kw("import") ||
           is_kw("using") || is_kw("export") ||
           is_kw("abstract") || is_kw("primitive") ||
           is_kw("macro");
}
int method_exists(int nameid)
{
    int i;
    for (i = 0; i < nmeth; i++)
        if (mname[i] == nameid) return 1;
    return 0;
}
int builtin_exists(int nameid);
void make_range(int start, int step, int stop)
{
    int arr;
    arr = new_array(4);
    arr_push(arr, V_INT, start, 0);
    arr_push(arr, V_INT, step, 0);
    arr_push(arr, V_INT, stop, 0);
    push_val(V_RANGE, arr, 0);
}
int range_len(int arr)
{
    int start, step, stop, n;
    start = aea[arr][0];
    step = aea[arr][1];
    stop = aea[arr][2];
    if (step == 0) return 0;
    if (step > 0) {
        if (stop < start) return 0;
        n = (stop - start) / step + 1;
    } else {
        if (stop > start) return 0;
        n = (start - stop) / (-step) + 1;
    }
    return n;
}
int coll_len(int t, int a, int b)
{
    (void)b;
    if (t == V_ARR || t == V_TUPLE || t == V_DICT ||
        t == V_STRUCT)
        return t == V_DICT ? alen[a] / 2 : alen[a];
    if (t == V_STR) return s_len(&spool[a]);
    if (t == V_RANGE) return range_len(a);
    return -1;
}
/* push element idx (1-based) of collection */
void index_value(int ct, int ca, int cb,
                 int it, int ia, int ib, int eval)
{
    int idx, i, arr;
    (void)cb;
    (void)ib;
    if (!eval) { push_nothing(); return; }
    if (ct == V_DICT) {
        for (i = 0; i + 1 < alen[ca]; i += 2) {
            if (aet[ca][i] == it &&
                ((it == V_STR &&
                  s_eq(&spool[aea[ca][i]],
                       &spool[ia])) ||
                 (it != V_STR && aea[ca][i] == ia))) {
                push_val(aet[ca][i + 1],
                         aea[ca][i + 1],
                         aeb[ca][i + 1]);
                return;
            }
        }
        setpending("KeyError: key not found");
        push_nothing();
        return;
    }
    if (it == V_RANGE) {
        int start, step, stop, n, k;
        start = aea[ia][0];
        step = aea[ia][1];
        stop = aea[ia][2];
        n = range_len(ia);
        if (ct == V_STR) {
            char buf[64];
            int m;
            m = 0;
            for (k = 0; k < n && m < 62; k++) {
                idx = start + k * step;
                if (idx < 1 ||
                    idx > s_len(&spool[ca])) {
                    setpending("BoundsError");
                    break;
                }
                buf[m] = spool[ca + idx - 1];
                m++;
            }
            buf[m] = 0;
            push_str(buf);
            return;
        }
        arr = new_array(0);
        for (k = 0; k < n; k++) {
            idx = start + k * step;
            if (ct == V_RANGE) {
                int rl;
                rl = range_len(ca);
                if (idx < 1 || idx > rl) {
                    setpending("BoundsError");
                    break;
                }
                arr_push(arr, V_INT,
                         aea[ca][0] +
                         (idx - 1) * aea[ca][1], 0);
            } else if (ct == V_ARR || ct == V_TUPLE) {
                if (idx < 1 || idx > alen[ca]) {
                    setpending("BoundsError");
                    break;
                }
                arr_push(arr, aet[ca][idx - 1],
                         aea[ca][idx - 1],
                         aeb[ca][idx - 1]);
            } else {
                seterr("not indexable");
                break;
            }
        }
        push_val(V_ARR, arr, 0);
        return;
    }
    idx = to_int(it, ia, ib);
    if (ct == V_STR) {
        char buf[2];
        if (idx < 1 || idx > s_len(&spool[ca])) {
            setpending("BoundsError");
            push_nothing();
            return;
        }
        buf[0] = spool[ca + idx - 1];
        buf[1] = 0;
        push_str(buf);
        return;
    }
    if (ct == V_RANGE) {
        if (idx < 1 || idx > range_len(ca)) {
            setpending("BoundsError");
            push_nothing();
            return;
        }
        push_int(aea[ca][0] + (idx - 1) * aea[ca][1]);
        return;
    }
    if (ct == V_ARR || ct == V_TUPLE ||
        ct == V_STRUCT) {
        if (idx < 1 || idx > alen[ca]) {
            setpending("BoundsError");
            push_nothing();
            return;
        }
        push_val(aet[ca][idx - 1], aea[ca][idx - 1],
                 aeb[ca][idx - 1]);
        return;
    }
    seterr("not indexable");
    push_nothing();
}
