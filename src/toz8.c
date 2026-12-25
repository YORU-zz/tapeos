/* toz8.c - Tiny Oz dataflow variables,
 * unification, printing, init (resident). */
#include "toz.h"
/* Follow bound/alias chains.  Returns the
 * determined value, or the unbound V_VAR cell
 * itself when not yet bound. */
int deref(int v)
{
    while (v >= 0 && vtype[v] == V_VAR) {
        if (vy[v] >= 0) v = vy[v];
        else if (vx[v] >= 0) v = vx[v];
        else return v;
    }
    return v;
}
int is_det(int v)
{
    v = deref(v);
    return !(v >= 0 && vtype[v] == V_VAR);
}
/* Bind an unbound var cell (after deref) to a
 * value; wakes every suspended thread. */
static void bind_var(int cell, int val)
{
    vx[cell] = val;
    wake_all();
}
/* Unification: 1 ok, 0 failure.  Never suspends:
 * binding an unbound variable to a partial
 * structure is exactly the dataflow step, and
 * structure-vs-structure recurses so unbound
 * parts inside get bound. */
int unify(int a, int b)
{
    int da, db;
    da = deref(a);
    db = deref(b);
    if (da == db) return 1;
    if (vtype[da] == V_VAR) {
        if (vtype[db] == V_VAR) vy[da] = db;
        else bind_var(da, db);
        wake_all();
        return 1;
    }
    if (vtype[db] == V_VAR) {
        bind_var(db, da);
        return 1;
    }
    if (vtype[da] != vtype[db]) return 0;
    if (vtype[da] == V_CONS)
        return unify(vx[da], vx[db]) &&
               unify(vy[da], vy[db]);
    if (vtype[da] == V_REC) {
        int fa, fb;
        if (vy[da] != vy[db]) return 0;
        fa = vx[da]; fb = vx[db];
        while (vtype[fa] == V_CONS &&
               vtype[fb] == V_CONS) {
            int pa, pb;
            pa = vx[fa]; pb = vx[fb];
            /* pair = cons(key, cons(val, nil)) */
            if (!unify(vx[pa], vx[pb])) return 0;
            if (!unify(vx[vy[pa]], vx[vy[pb]]))
                return 0;
            fa = vy[fa]; fb = vy[fb];
        }
        return vtype[fa] == V_NIL &&
               vtype[fb] == V_NIL;
    }
    if (vtype[da] == V_FUN ||
        vtype[da] == V_BUILTIN ||
        vtype[da] == V_CELL ||
        vtype[da] == V_PORT)
        return da == db;
    return vx[da] == vx[db];
}
/* Determined equality for ==: caller ensures
 * both sides are determined at the top; nested
 * unbound parts compare by identity only. */
int val_eq_det(int a, int b)
{
    int da, db;
    da = deref(a); db = deref(b);
    if (da == db) return 1;
    if (vtype[da] == V_VAR || vtype[db] == V_VAR)
        return 0;
    if (vtype[da] != vtype[db]) return 0;
    if (vtype[da] == V_CONS)
        return val_eq_det(vx[da], vx[db]) &&
               val_eq_det(vy[da], vy[db]);
    if (vtype[da] == V_REC) {
        int fa, fb;
        if (vy[da] != vy[db]) return 0;
        fa = vx[da]; fb = vx[db];
        while (vtype[fa] == V_CONS &&
               vtype[fb] == V_CONS) {
            int pa, pb;
            pa = vx[fa]; pb = vx[fb];
            if (!val_eq_det(vx[pa], vx[pb]))
                return 0;
            if (!val_eq_det(vx[vy[pa]], vx[vy[pb]]))
                return 0;
            fa = vy[fa]; fb = vy[fb];
        }
        return vtype[fa] == V_NIL &&
               vtype[fb] == V_NIL;
    }
    if (vtype[da] == V_FUN ||
        vtype[da] == V_CELL ||
        vtype[da] == V_PORT ||
        vtype[da] == V_BUILTIN)
        return 0;
    return vx[da] == vx[db];
}
int env_lookup(int env, int var)
{
    while (env >= 0) {
        if (envvar[env] == var) return envval[env];
        env = envnext[env];
    }
    return -1;
}
int env_extend(int var, int val, int env)
{
    int i;
    rpush(val); erpush(env);
    if (efree < 0) gc_collect();
    rpop(); erpop();
    if (efree < 0) {
        seterr("env heap full");
        return env;
    }
    i = efree;
    efree = envnext[i];
    envvar[i] = var;
    envval[i] = val;
    envnext[i] = env;
    return i;
}
/* Record field lookup: key is atom id when
 * isatom, else integer feature.  -1 absent. */
int rec_field(int rec, int key, int isatom)
{
    int f;
    rec = deref(rec);
    if (vtype[rec] != V_REC) return -1;
    f = vx[rec];
    while (vtype[f] == V_CONS) {
        int pair, k;
        pair = vx[f];
        k = deref(vx[pair]);
        if (isatom && vtype[k] == V_ATOM &&
            vx[k] == key)
            return vx[vy[pair]];
        if (!isatom && vtype[k] == V_INT &&
            vx[k] == key)
            return vx[vy[pair]];
        f = vy[f];
    }
    return -1;
}
int list_len_det(int v)
{
    int n;
    n = 0;
    v = deref(v);
    while (vtype[v] == V_CONS) {
        n++;
        v = deref(vy[v]);
    }
    if (vtype[v] != V_NIL) return -1;
    return n;
}
int truthy(int v)
{
    v = deref(v);
    return vtype[v] == V_ATOM && vx[v] == atom_true;
}
static int printable_str(int v)
{
    int n;
    n = 0;
    v = deref(v);
    while (vtype[v] == V_CONS) {
        int c;
        c = deref(vx[v]);
        if (vtype[c] != V_INT) return 0;
        if (vx[c] < 32 || vx[c] > 126) return 0;
        n++;
        v = deref(vy[v]);
    }
    return vtype[v] == V_NIL && n > 0;
}
void print_val(int v, int depth)
{
    int t, i;
    if (depth > 12) { out_s("..."); return; }
    v = deref(v);
    if (vtype[v] == V_VAR) out_s("_");
    else if (vtype[v] == V_INT) out_n(vx[v]);
    else if (vtype[v] == V_ATOM)
        out_s(atomname[vx[v]]);
    else if (vtype[v] == V_NIL) out_s("[]");
    else if (vtype[v] == V_CELL) out_s("<cell>");
    else if (vtype[v] == V_PORT) out_s("<port>");
    else if (vtype[v] == V_FUN ||
             vtype[v] == V_BUILTIN) out_s("<fun>");
    else if (vtype[v] == V_REC) {
        int f, tuple, expect;
        out_s(atomname[vy[v]]);
        out_s("(");
        f = vx[v];
        tuple = 1; expect = 1;
        t = f;
        while (vtype[t] == V_CONS) {
            int k;
            k = deref(vx[vx[t]]);
            if (vtype[k] != V_INT ||
                vx[k] != expect) tuple = 0;
            expect++;
            t = vy[t];
        }
        i = 0;
        while (vtype[f] == V_CONS) {
            int pair, k;
            pair = vx[f];
            k = deref(vx[pair]);
            if (i) out_s(" ");
            if (!tuple) {
                print_val(k, depth + 1);
                out_s(":");
            }
            print_val(vx[vy[pair]], depth + 1);
            i++;
            f = vy[f];
            if (i > 24) { out_s(" ..."); break; }
        }
        out_s(")");
    } else if (vtype[v] == V_CONS) {
        if (printable_str(v)) {
            out_s("\"");
            t = v;
            while (vtype[t] == V_CONS) {
                __cc_conout(vx[deref(vx[t])]);
                t = deref(vy[t]);
            }
            out_s("\"");
            return;
        }
        out_s("[");
        t = v; i = 0;
        while (vtype[t] == V_CONS) {
            if (i) out_s(" ");
            print_val(vx[t], depth + 1);
            i++;
            t = deref(vy[t]);
            if (i > 40) { out_s(" ..."); break; }
        }
        if (vtype[t] == V_VAR) out_s("|_");
        else if (vtype[t] != V_NIL && i <= 40) {
            out_s("|");
            print_val(t, depth + 1);
        }
        out_s("]");
    }
}
/* Show: a printable character list prints bare
 * (Oz strings), anything else in Oz syntax. */
void print_show(int v)
{
    int t;
    t = deref(v);
    if (vtype[t] == V_CONS && printable_str(t)) {
        while (vtype[t] == V_CONS) {
            __cc_conout(vx[deref(vx[t])]);
            t = deref(vy[t]);
        }
        return;
    }
    print_val(v, 0);
}
static void add_builtin(char *name, int id)
{
    int var, val;
    var = intern_var(name, s_len(name));
    val = val_alloc(V_BUILTIN, id, 0);
    global_env = env_extend(var, val, global_env);
}
void toz_init(void)
{
    atom_true = intern_atom("true", 4);
    atom_false = intern_atom("false", 5);
    atom_unit = intern_atom("unit", 4);
    atom_nil = intern_atom("nil", 3);
    atom_failure = intern_atom("failure", 7);
    atom_error = intern_atom("error", 5);
    global_env = -1;
    repl_env = -1;
    quit_flag = 0;
    repl_mode = 0;
    gc_collect();
    mknil();
    mkunit();
    add_builtin("Show", 1);
    add_builtin("Browse", 2);
    add_builtin("Length", 3);
    add_builtin("Append", 4);
    add_builtin("Map", 5);
    add_builtin("FoldL", 6);
    add_builtin("Filter", 7);
    add_builtin("Reverse", 8);
    add_builtin("Member", 9);
    add_builtin("Nth", 10);
    add_builtin("Head", 31);
    add_builtin("Tail", 32);
    add_builtin("IsDet", 11);
    add_builtin("Wait", 12);
    add_builtin("Delay", 13);
    add_builtin("NewPort", 14);
    add_builtin("Send", 15);
    add_builtin("NewCell", 16);
    add_builtin("Access", 17);
    add_builtin("Assign", 18);
    add_builtin("Abs", 19);
    add_builtin("Min", 20);
    add_builtin("Max", 21);
    add_builtin("IsInt", 22);
    add_builtin("IsAtom", 23);
    add_builtin("IsList", 24);
    add_builtin("IsRecord", 25);
    add_builtin("IsCell", 26);
    add_builtin("IsPort", 27);
    add_builtin("IsFun", 28);
    add_builtin("IsBool", 29);
    add_builtin("Label", 33);
    add_builtin("Arity", 34);
    add_builtin("ClosePort", 35);
    add_builtin("Quit", 30);
    repl_env = global_env;
}
