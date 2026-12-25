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
static int upcase1(int c)
{ return (c >= 'a' && c <= 'z') ? c - 32 : c; }
static char secbuf[256];
int load_file(char *file, char *buf, int cap)
{
#ifdef TE_HOST
    FILE *f; int n;
    f = fopen(file, "rb");
    if (!f) return -1;
    n = (int)fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;
    return n;
#else
    char name10[10];
    int drv, old, ent, rec, left, len, i, c;
    drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    if (file[0] && upcase1(file[1] & 255) == 'D' &&
        file[2] >= '0' && file[2] <= '9' &&
        file[3] == ':') {
        if (upcase1(file[0] & 255) == 'F' &&
            file[2] == '0') drv = 0;
        else if (upcase1(file[0] & 255) == 'R' &&
                 file[2] == '0') drv = 1;
        else return -1;
        file += 4;
    }
    if (file[0] == '/') file++;
    i = 0;
    while (file[i]) {
        c = file[i] & 255;
        if (i >= 10 || c <= 32 || c == '/' ||
            c == ':') return -1;
        name10[i] = (char)upcase1(c);
        i++;
    }
    if (i == 0) return -1;
    while (i < 10) name10[i++] = ' ';
    old = __cc_peek(K_CURDRV);
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, name10[i] & 255);
    __cc_poke(K_CURDRV, drv);
    ent = 0;
    if (__cc_fs_begin() == 0) ent = __cc_fs_find();
    __cc_poke(K_CURDRV, old);
    if (ent == 0) return -1;
    rec = __cc_peek16(ent + 10);
    left = __cc_peek16(ent + 12);
    len = 0;
    while (left > 0 && len < cap - 1) {
        int n;
        if (__cc_blk_read(drv, rec, secbuf) != 0)
            break;
        rec++;
        n = left > 256 ? 256 : left;
        if (n > cap - 1 - len) n = cap - 1 - len;
        for (i = 0; i < n; i++) {
            buf[len] = secbuf[i]; len++;
        }
        left -= n;
    }
    buf[len] = 0;
    return len;
#endif
}
