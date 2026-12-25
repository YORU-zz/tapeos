/* trust17.c - value printing/equality, binding lookup. */
#include "trust.h"
void print_val(int v, int debug)
{
    int i, o, len;
    char *s;
    if (vk[v] == V_REF) {
        print_val(deref_val(v), debug);
        return;
    }
    if (vk[v] == V_UNIT) { out_s("()"); return; }
    if (vk[v] == V_INT) { out_n(vx[v]); return; }
    if (vk[v] == V_BOOL) {
        out_s(vx[v] ? "true" : "false"); return;
    }
    if (vk[v] == V_STRLIT || vk[v] == V_STRING) {
        s = str_chars(v, &len);
        if (debug) out_s("\"");
        for (i = 0; i < len; i++)
            __cc_conout(s[i] & 255);
        if (debug) out_s("\"");
        return;
    }
    if (vk[v] == V_OPTION) {
        if (vy[v] == 0) { out_s("None"); return; }
        out_s("Some(");
        print_val(elem_val(vx[v], 0), 1);
        out_s(")");
        return;
    }
    if (vk[v] == V_RESULT) {
        out_s(vy[v] ? "Ok(" : "Err(");
        print_val(elem_val(vx[v], 0), 1);
        out_s(")");
        return;
    }
    if (vk[v] == V_VEC) {
        o = vx[v];
        out_s(vy[v] ? "(" : "[");
        for (i = 0; i < olen[o]; i++) {
            if (i) out_s(", ");
            print_val(elem_val(o, i), 1);
        }
        if (vy[v] && olen[o] == 1) out_s(",");
        out_s(vy[v] ? ")" : "]");
        return;
    }
    if (vk[v] == V_STRUCT) {
        int f, idx;
        o = vx[v];
        out_s(namebuf[sname[otype[o]]]);
        out_s(" { ");
        f = sfields[otype[o]]; idx = 0;
        while (f >= 0) {
            if (idx) out_s(", ");
            out_s(namebuf[na[f]]);
            out_s(": ");
            print_val(elem_val(o, idx), 1);
            idx++; f = nnext[f];
        }
        out_s(" }");
        return;
    }
    if (vk[v] == V_CLOSURE) {
        out_s("<closure>"); return;
    }
    if (vk[v] == V_RANGE) {
        out_n(vx[v]); out_s(".."); out_n(vy[v]);
        return;
    }
    out_s("?");
}
int val_truthy(int v)
{
    v = deref_val(v);
    if (vk[v] == V_BOOL || vk[v] == V_INT)
        return vx[v] != 0;
    seterr("error[E0308]: mismatched types: "
           "expected bool");
    return 0;
}
int val_eq(int a, int b)
{
    int i, la, lb;
    char *sa, *sb;
    a = deref_val(a); b = deref_val(b);
    if ((vk[a] == V_STRLIT || vk[a] == V_STRING) &&
        (vk[b] == V_STRLIT || vk[b] == V_STRING)) {
        sa = str_chars(a, &la);
        sb = str_chars(b, &lb);
        if (la != lb) return 0;
        for (i = 0; i < la; i++)
            if (sa[i] != sb[i]) return 0;
        return 1;
    }
    if (vk[a] != vk[b]) {
        if ((vk[a] == V_INT || vk[a] == V_BOOL) &&
            (vk[b] == V_INT || vk[b] == V_BOOL))
            return vx[a] == vx[b];
        return 0;
    }
    if (vk[a] == V_UNIT) return 1;
    if (vk[a] == V_INT || vk[a] == V_BOOL)
        return vx[a] == vx[b];
    if (vk[a] == V_OPTION || vk[a] == V_RESULT) {
        if (vy[a] != vy[b]) return 0;
        if (vk[a] == V_OPTION && vy[a] == 0)
            return 1;
        return val_eq(elem_val(vx[a], 0),
                      elem_val(vx[b], 0));
    }
    if (vk[a] == V_VEC || vk[a] == V_STRUCT) {
        if (olen[vx[a]] != olen[vx[b]]) return 0;
        for (i = 0; i < olen[vx[a]]; i++)
            if (!val_eq(elem_val(vx[a], i),
                        elem_val(vx[b], i)))
                return 0;
        return 1;
    }
    return vx[a] == vx[b];
}
void swap_bindings(int a, int b)
{
    int tk, tx, ty, tz;
    tk = bkind[a]; tx = bx[a]; ty = by[a];
    tz = bz[a];
    bkind[a] = bkind[b]; bx[a] = bx[b];
    by[a] = by[b]; bz[a] = bz[b];
    bkind[b] = tk; bx[b] = tx; by[b] = ty;
    bz[b] = tz;
    bstate[a] = 0; bstate[b] = 0;
}
int find_binding(int name)
{
    int i;
    for (i = nbinding - 1; i >= frame_base; i--)
        if (bactive[i] && bname[i] == name)
            return i;
    if (capture_obj >= 0) {
        for (i = 0; i < olen[capture_obj]; i++)
            if (ekind[capture_obj][i] == name)
                return ex[capture_obj][i];
    }
    return -1;
}
int binding_count(void) { return nbinding; }
void release_ref_binding(int b)
{
    if (bkind[b] == V_REF && brefcounted[b]) {
        int t;
        t = bx[b];
        if (by[b]) { if (bmutb[t] > 0) bmutb[t]--; }
        else if (bshared[t] > 0) bshared[t]--;
        brefcounted[b] = 0;
    }
}
void scope_pop(int mark)
{
    int i;
    for (i = nbinding - 1; i >= mark; i--)
        if (bactive[i]) release_ref_binding(i);
    nbinding = mark;
}
void release_temps(int mark)
{
    int i, t;
    for (i = mark; i < vtop; i++) {
        if (vk[i] == V_REF &&
            (vz[i] == -1 || vz[i] > 100)) {
            t = vx[i];
            if (vy[i]) { if (bmutb[t] > 0) bmutb[t]--; }
            else if (bshared[t] > 0) bshared[t]--;
            vz[i] = 0;
        }
    }
}
