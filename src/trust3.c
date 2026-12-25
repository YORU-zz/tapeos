/* trust3.c - Tiny Rust evaluator and dynamic
 * borrow checker.  Ownership rules enforced:
 * String/Vec/struct/Option/Result move on
 * assignment, argument passing and return;
 * i32/bool/&T are Copy.  &T and &mut T follow
 * the usual rule: many shared XOR one mutable,
 * no move or mutation while borrowed, no use
 * while mutably borrowed.  Checking is lexical
 * and dynamic (Tiny Rust approximation of the
 * real compile-time checker); errors carry
 * Rust error codes and the reason. */
#include "trust.h"

char vk[MAXVAL];
int vx[MAXVAL], vy[MAXVAL];
int vz[MAXVAL], vtop;
char okind[MAXOBJ], olen[MAXOBJ];
char otype[MAXOBJ];
char ekind[MAXOBJ][MAXELEM];
int ex[MAXOBJ][MAXELEM], ey[MAXOBJ][MAXELEM];
char charpool[CHARPOOL];
int nobj;
int char_used;
int flow, flow_val, frame_base;
int capture_obj;

/* bindings */
int bname[MAXBIND], bkind[MAXBIND];
int bx[MAXBIND], by[MAXBIND], bz[MAXBIND];
char bmut[MAXBIND], bstate[MAXBIND];
char bshared[MAXBIND], bmutb[MAXBIND];
char bscope[MAXBIND], bactive[MAXBIND];
char brefcounted[MAXBIND];
int nbinding, scope_depth;
/* state: 0 ok, 1 moved, 2 uninitialised */

/* functions, structs, enum variants */
int fname[MAXFN], fparams[MAXFN];
int fbody[MAXFN], nfn;
int sname[MAXSTRUCT], sfields[MAXSTRUCT];
int nstruct;
int ename[64], eval_[64], nenum;

void trust_init(void)
{
    nname = 0; nstr = 0; strpool_used = 0;
    nnode = 0; vtop = 0; nobj = 0; char_used = 0;
    nbinding = 0; scope_depth = 0; frame_base = 0;
    nfn = 0; nstruct = 0; nenum = 0;
    err = 0; errmsg = 0; flow = F_NORMAL;
    capture_obj = -1; nargvals = 0;
}
void reg_fn(int node)
{
    int i;
    for (i = 0; i < nfn; i++) {
        if (fname[i] == na[node]) {
            fparams[i] = nb[node];
            fbody[i] = nc[node];
            return;
        }
    }
    if (nfn >= MAXFN) { seterr("too many fn"); return; }
    fname[nfn] = na[node];
    fparams[nfn] = nb[node];
    fbody[nfn] = nc[node];
    nfn++;
}
int find_fn(int name)
{
    int i;
    for (i = 0; i < nfn; i++)
        if (fname[i] == name) return i;
    return -1;
}
void reg_struct(int name, int fields)
{
    int i;
    for (i = 0; i < nstruct; i++) {
        if (sname[i] == name) {
            sfields[i] = fields; return;
        }
    }
    if (nstruct >= MAXSTRUCT) {
        seterr("too many struct"); return;
    }
    sname[nstruct] = name;
    sfields[nstruct] = fields;
    nstruct++;
}
int is_struct_name(int name)
{
    int i;
    for (i = 0; i < nstruct; i++)
        if (sname[i] == name) return 1;
    return 0;
}
int find_struct(int name)
{
    int i;
    for (i = 0; i < nstruct; i++)
        if (sname[i] == name) return i;
    return -1;
}
void reg_enum_variant(int name, int val)
{
    int i;
    for (i = 0; i < nenum; i++)
        if (ename[i] == name) { eval_[i] = val; return; }
    if (nenum < 64) {
        ename[nenum] = name;
        eval_[nenum] = val;
        nenum++;
    }
}
int newval(int kind, int x, int y)
{
    int i;
    if (vtop >= MAXVAL) {
        seterr("value pool full (expression "
               "too large)");
        return 0;
    }
    i = vtop++;
    vk[i] = kind; vx[i] = x; vy[i] = y; vz[i] = 0;
    return i;
}
int unitval(void) { return newval(V_UNIT, 0, 0); }
int intval(int v) { return newval(V_INT, v, 0); }
int boolval(int v)
{ return newval(V_BOOL, v ? 1 : 0, 0); }
int copyval(int v)
{
    int i;
    i = newval(vk[v], vx[v], vy[v]);
    vz[i] = vz[v];
    return i;
}
int is_owned_kind(int kind)
{
    return kind == V_STRING || kind == V_VEC ||
           kind == V_STRUCT || kind == V_OPTION ||
           kind == V_RESULT;
}
int newobj(int kind, int type)
{
    int i, j;
    if (nobj >= MAXOBJ) {
        seterr("heap pool full (too many "
               "String/Vec values)");
        return 0;
    }
    i = nobj++;
    okind[i] = kind; olen[i] = 0; otype[i] = type;
    for (j = 0; j < MAXELEM; j++) {
        ekind[i][j] = V_UNIT;
        ex[i][j] = 0; ey[i][j] = 0; 
    }
    return i;
}
int make_string(char *s, int len)
{
    int o, i;
    o = newobj(O_STRING, -1);
    if (char_used + len + 1 > CHARPOOL) {
        seterr("string heap full");
        len = CHARPOOL - char_used - 1;
        if (len < 0) len = 0;
    }
    ex[o][0] = char_used;
    olen[o] = len;
    for (i = 0; i < len; i++)
        charpool[char_used + i] = s[i];
    charpool[char_used + len] = 0;
    char_used += len + 1;
    return newval(V_STRING, o, 0);
}
int make_box(int inner)
{
    int o;
    o = newobj(O_BOX, -1);
    olen[o] = 1;
    ekind[o][0] = vk[inner];
    ex[o][0] = vx[inner];
    ey[o][0] = vy[inner];
    return o;
}
int elem_val(int o, int idx)
{
    int i;
    i = newval(ekind[o][idx], ex[o][idx],
               ey[o][idx]);
    return i;
}
void set_elem(int o, int idx, int v)
{
    ekind[o][idx] = vk[v];
    ex[o][idx] = vx[v];
    ey[o][idx] = vy[v];
}
int clone_val(int v)
{
    int o, o2, i, inner, c;
    v = deref_val(v);
    if (vk[v] == V_STRLIT) {
        int len; char *s;
        s = str_chars(v, &len);
        return make_string(s, len);
    }
    if (vk[v] == V_STRING) {
        int len; char *s;
        s = str_chars(v, &len);
        return make_string(s, len);
    }
    if (vk[v] == V_VEC || vk[v] == V_STRUCT) {
        o = vx[v];
        o2 = newobj(okind[o], otype[o]);
        olen[o2] = olen[o];
        for (i = 0; i < olen[o]; i++) {
            inner = elem_val(o, i);
            c = clone_val(inner);
            set_elem(o2, i, c);
        }
        return newval(vk[v], o2, vy[v]);
    }
    if (vk[v] == V_OPTION || vk[v] == V_RESULT) {
        if (vy[v] == 0 && vk[v] == V_OPTION)
            return newval(V_OPTION, 0, 0);
        inner = elem_val(vx[v], 0);
        c = clone_val(inner);
        return newval(vk[v], make_box(c), vy[v]);
    }
    return copyval(v);
}
char *str_chars(int v, int *len)
{
    v = deref_val(v);
    if (vk[v] == V_STRLIT) {
        *len = s_len(strpool + strtab[vx[v]]);
        return strpool + strtab[vx[v]];
    }
    if (vk[v] == V_STRING) {
        *len = olen[vx[v]];
        return charpool + ex[vx[v]][0];
    }
    *len = 0;
    return "";
}
int deref_val(int v)
{
    int b;
    while (vk[v] == V_REF) {
        b = vx[v];
        if (vz[v] > 0) {
            int o, idx;
            o = bx[b];
            idx = vz[v] > 100 ? vz[v] - 101
                              : vz[v] - 1;
            v = elem_val(o, idx);
        } else {
            int i;
            i = newval(bkind[b], bx[b], by[b]);
            vz[i] = bz[b];
            v = i;
        }
    }
    return v;
}
