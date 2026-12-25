/* terl10.c - Tiny Erlang binops, listop,
 * scheduler. */
#include "terl.h"
static int term_rank(int v)
{
    if (vtype[v] == V_INT) return 0;
    if (vtype[v] == V_ATOM) return 1;
    if (vtype[v] == V_PID) return 3;
    if (vtype[v] == V_FUN) return 4;
    if (vtype[v] == V_TUPLE) return 5;
    return 7; /* nil and cons: list */
}
int term_cmp(int a, int b)
{
    int ra, rb;
    if (val_eq(a, b)) return 0;
    ra = term_rank(a); rb = term_rank(b);
    if (ra != rb) return ra < rb ? -1 : 1;
    if (vtype[a] == V_INT)
        return vx[a] < vx[b] ? -1 : 1;
    if (vtype[a] == V_ATOM) {
        int i;
        i = 0;
        while (atomname[vx[a]][i] &&
               atomname[vx[a]][i] ==
               atomname[vx[b]][i]) i++;
        return atomname[vx[a]][i] <
               atomname[vx[b]][i] ? -1 : 1;
    }
    if (vtype[a] == V_TUPLE) {
        if (vy[a] != vy[b])
            return vy[a] < vy[b] ? -1 : 1;
        return term_cmp(vx[a], vx[b]);
    }
    if (vtype[a] == V_CONS && vtype[b] == V_CONS) {
        int c;
        c = term_cmp(vx[a], vx[b]);
        if (c) return c;
        return term_cmp(vy[a], vy[b]);
    }
    if (vtype[a] == V_NIL) return -1;
    if (vtype[b] == V_NIL) return 1;
    return vx[a] < vx[b] ? -1 : 1;
}
int list_append(int a, int b)
{
    int v;
    if (vtype[a] == V_NIL) return b;
    if (vtype[a] != V_CONS) {
        seterr("badarg append");
        return b;
    }
    rpush(a); rpush(b);
    v = list_append(vy[a], b);
    v = mkcons(vx[a], v);
    rpop(); rpop();
    return v;
}
static int list_remove_one(int v, int x)
{
    int r;
    if (vtype[v] != V_CONS) return v;
    if (val_eq(vx[v], x)) return vy[v];
    rpush(v); rpush(x);
    r = list_remove_one(vy[v], x);
    r = mkcons(vx[v], r);
    rpop(); rpop();
    return r;
}
int binop_eval(int op, int a, int b)
{
    int x, y;
    if (op == OP_EQ)
        return mkatom(val_eq(a, b) ?
                      atom_true : atom_false);
    if (op == OP_NE)
        return mkatom(val_eq(a, b) ?
                      atom_false : atom_true);
    if (op == OP_LT || op == OP_LE ||
        op == OP_GT || op == OP_GE) {
        int c, r;
        c = term_cmp(a, b);
        r = (op == OP_LT) ? c < 0 :
            (op == OP_LE) ? c <= 0 :
            (op == OP_GT) ? c > 0 : c >= 0;
        return mkatom(r ? atom_true : atom_false);
    }
    if (op == OP_ANDALSO || op == OP_ORELSE)
        return mkatom(truthy(b) ?
                      atom_true : atom_false);
    if (op == OP_AND)
        return mkatom(truthy(a) && truthy(b) ?
                      atom_true : atom_false);
    if (op == OP_OR)
        return mkatom(truthy(a) || truthy(b) ?
                      atom_true : atom_false);
    if (op == OP_XOR)
        return mkatom(truthy(a) != truthy(b) ?
                      atom_true : atom_false);
    if (op == OP_APPEND) return list_append(a, b);
    if (op == OP_SUBTRACT) {
        int v;
        v = a;
        rpush(v); rpush(b);
        while (vtype[b] == V_CONS) {
            v = list_remove_one(v, vx[b]);
            rootstk_update(v);
            b = vy[b];
        }
        rpop(); rpop();
        return v;
    }
    if (vtype[a] != V_INT || vtype[b] != V_INT) {
        seterr("badarith");
        return mknil();
    }
    x = vx[a]; y = vx[b];
    if (op == OP_ADD) return mkint(x + y);
    if (op == OP_SUB) return mkint(x - y);
    if (op == OP_MUL) return mkint(x * y);
    if (op == OP_DIV) {
        if (y == 0) { seterr("badarith"); return mknil(); }
        return mkint(x / y);
    }
    if (op == OP_REM) {
        if (y == 0) { seterr("badarith"); return mknil(); }
        return mkint(x % y);
    }
    if (op == OP_BAND) return mkint(x & y);
    if (op == OP_BOR) return mkint(x | y);
    if (op == OP_BXOR) return mkint(x ^ y);
    if (op == OP_BSL) return mkint(x << y);
    if (op == OP_BSR) return mkint(x >> y);
    seterr("bad operator");
    return mknil();
}
void listop_step(int p, int f)
{
    int op, funv, lst;
    op = fidx[p][f];
    if (op == 99) {
        int args[MAXARG], arity, i;
        arity = vx[fval2[p][f]];
        funv = presult[p];
        for (i = 0; i < arity; i++)
            args[i] = farg[p][f][i];
        pfp[p]--;
        apply_value(p, funv, args, arity);
        return;
    }
    funv = farg[p][f][0];
    lst = fval[p][f];
    if (fstate[p][f] == 1) {
        /* fun result arrived */
        if (op == 1) { /* map */
            fval2[p][f] = mkcons(presult[p],
                                 fval2[p][f]);
        } else if (op == 2) { /* filter */
            if (truthy(presult[p]))
                fval2[p][f] = mkcons(farg[p][f][1],
                                     fval2[p][f]);
        } else if (op == 4) { /* foldl/foldr */
            fval2[p][f] = presult[p];
        }
        fstate[p][f] = 0;
        lst = vy[lst];
        fval[p][f] = lst;
    }
    if (vtype[lst] != V_CONS) {
        int r;
        if (op == 1 || op == 2)
            r = list_reverse_into(fval2[p][f],
                                  mknil());
        else if (op == 3)
            r = mkatom(atom_ok);
        else
            r = fval2[p][f];
        pfp[p]--;
        start_return(p, r);
        return;
    }
    fstate[p][f] = 1;
    farg[p][f][1] = vx[lst];
    if (op == 4) {
        int args[2];
        args[0] = vx[lst];
        args[1] = fval2[p][f];
        apply_value(p, funv, args, 2);
    } else {
        int args[1];
        args[0] = vx[lst];
        apply_value(p, funv, args, 1);
    }
}
