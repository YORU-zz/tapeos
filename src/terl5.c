/* terl5.c - Tiny Erlang values 2: equality,
 * printing, script load. */
#include "terl.h"
int val_eq(int a, int b)
{
    if (vtype[a] != vtype[b]) return 0;
    if (vtype[a] == V_CONS)
        return val_eq(vx[a], vx[b]) &&
               val_eq(vy[a], vy[b]);
    if (vtype[a] == V_TUPLE)
        return vy[a] == vy[b] && val_eq(vx[a], vx[b]);
    if (vtype[a] == V_FUN)
        return vx[a] == vx[b] && vy[a] == vy[b];
    return vx[a] == vx[b];
}
int truthy(int v)
{
    return vtype[v] == V_ATOM && vx[v] == atom_true;
}
static int printable_str(int v)
{
    int n;
    n = 0;
    while (vtype[v] == V_CONS) {
        int c;
        if (vtype[vx[v]] != V_INT) return 0;
        c = vx[vx[v]];
        if (c < 32 || c > 126) return 0;
        n++; v = vy[v];
    }
    return vtype[v] == V_NIL && n > 0;
}
void print_val(int v, int depth)
{
    int i, t;
    if (depth > 12) { out_s("..."); return; }
    if (vtype[v] == V_INT) out_n(vx[v]);
    else if (vtype[v] == V_ATOM)
        out_s(atomname[vx[v]]);
    else if (vtype[v] == V_NIL) out_s("[]");
    else if (vtype[v] == V_PID) {
        out_s("<0."); out_n(vx[v]); out_s(".0>");
    } else if (vtype[v] == V_FUN) out_s("#Fun<terl>");
    else if (vtype[v] == V_TUPLE) {
        out_s("{");
        t = vx[v];
        for (i = 0; i < vy[v]; i++) {
            if (i) out_s(",");
            print_val(vx[t], depth + 1);
            t = vy[t];
        }
        out_s("}");
    } else if (vtype[v] == V_CONS) {
        if (printable_str(v)) {
            out_s("\"");
            t = v;
            while (vtype[t] == V_CONS) {
                __cc_conout(vx[vx[t]]);
                t = vy[t];
            }
            out_s("\"");
            return;
        }
        out_s("[");
        t = v;
        i = 0;
        while (vtype[t] == V_CONS) {
            if (i) out_s(",");
            print_val(vx[t], depth + 1);
            i++;
            t = vy[t];
            if (i > 40) { out_s(",..."); break; }
        }
        if (vtype[t] != V_NIL && i <= 40) {
            out_s("|");
            print_val(t, depth + 1);
        }
        out_s("]");
    }
}
int load_file(char *file, char *buf, int cap);
