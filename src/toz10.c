/* toz10.c - Tiny Oz frame returns 1
 * (resident). */
#include "toz.h"
int need_int(int p, int v, int *out)
{
    int d;
    d = deref(v);
    if (vtype[d] == V_VAR) { suspend_thread(p); return 0; }
    if (vtype[d] != V_INT) {
        raise_atom(p, atom_error);
        return -1;
    }
    *out = vx[d];
    return 1;
}
/* A value returned to the top frame. */
int frame_return_a(int p)
{
    int f, kind, node, env, v;
    f = tfp[p] - 1;
    kind = fkind[p][f];
    node = fnode[p][f];
    env = fenv[p][f];
    v = tresult[p];
    if (kind == F_SEQ) {
        if (fidx[p][f] < 0) {
            tfp[p]--;
            start_return(p, v);
        } else {
            int nxt;
            nxt = fidx[p][f];
            fidx[p][f] = nnext[nxt];
            start_eval(p, nxt, env);
        }
    } else if (kind == F_TRY) {
        tfp[p]--;
        start_return(p, v);
    } else if (kind == F_BIN) {
        if (fstate[p][f] == 0) {
            int op, d;
            op = na[node];
            if (op == OP_AND || op == OP_OR) {
                d = deref(v);
                if (vtype[d] == V_VAR) {
                    suspend_thread(p); return 1;
                }
                if (vtype[d] != V_ATOM ||
                    (vx[d] != atom_true &&
                     vx[d] != atom_false)) {
                    raise_atom(p, atom_error);
                    return 1;
                }
                if ((op == OP_AND &&
                     vx[d] == atom_false) ||
                    (op == OP_OR &&
                     vx[d] == atom_true)) {
                    tfp[p]--;
                    start_return(p, v);
                    return 1;
                }
            }
            fval[p][f] = v;
            fstate[p][f] = 1;
            start_eval(p, nc[node], env);
        } else {
            int op, a, b, r, da, db;
            op = na[node];
            if (op == OP_AND || op == OP_OR) {
                db = deref(v);
                if (vtype[db] == V_VAR) {
                    suspend_thread(p); return 1;
                }
                tfp[p]--;
                start_return(p, mkbool(truthy(v)));
                return 1;
            }
            if (op == OP_EQ || op == OP_NE) {
                da = deref(fval[p][f]);
                db = deref(v);
                if (vtype[da] == V_VAR ||
                    vtype[db] == V_VAR) {
                    suspend_thread(p); return 1;
                }
                r = val_eq_det(da, db);
                if (op == OP_NE) r = !r;
                tfp[p]--;
                start_return(p, mkbool(r));
                return 1;
            }
            if (need_int(p, fval[p][f], &a) <= 0)
                return 1;
            if (need_int(p, v, &b) <= 0) return 1;
            r = 0;
            if (op == OP_ADD) r = a + b;
            else if (op == OP_SUB) r = a - b;
            else if (op == OP_MUL) r = a * b;
            else if (op == OP_DIV) {
                if (b == 0) {
                    raise_atom(p, atom_error);
                    return 1;
                }
                r = a / b;
            } else if (op == OP_MOD) {
                if (b == 0) {
                    raise_atom(p, atom_error);
                    return 1;
                }
                r = a % b;
                if (r != 0 && ((r < 0) != (b < 0)))
                    r += b;
            } else if (op == OP_LT) r = a < b;
            else if (op == OP_LE) r = a <= b;
            else if (op == OP_GT) r = a > b;
            else if (op == OP_GE) r = a >= b;
            tfp[p]--;
            if (op >= OP_LT && op <= OP_GE)
                start_return(p, mkbool(r));
            else start_return(p, mkint(r));
        }
    } else if (kind == F_UN) {
        int op, d, a;
        op = na[node];
        d = deref(v);
        if (vtype[d] == V_VAR) { suspend_thread(p); return 1; }
        if (op == OP_AT) {
            if (vtype[d] != V_CELL) {
                raise_atom(p, atom_error);
                return 1;
            }
            tfp[p]--;
            start_return(p, vx[d]);
        } else if (op == OP_NOT) {
            tfp[p]--;
            start_return(p, mkbool(!truthy(v)));
        } else {
            if (need_int(p, v, &a) <= 0) return 1;
            tfp[p]--;
            start_return(p, mkint(-a));
        }
    } else if (kind == F_CONS) {
        if (fstate[p][f] == 0) {
            fval[p][f] = v;
            fstate[p][f] = 1;
            start_eval(p, nb[node], env);
        } else {
            int c;
            c = mkcons(fval[p][f], v);
            tfp[p]--;
            start_return(p, c);
        }
    } else if (kind == F_LIST) {
        if (fstate[p][f] == 0) {
            int nxt;
            fval[p][f] = mkcons(v, fval[p][f]);
            nxt = nnext[fidx[p][f]];
            fidx[p][f] = nxt;
            if (nxt >= 0) start_eval(p, nxt, env);
            else if (nb[node] >= 0) {
                fstate[p][f] = 1;
                start_eval(p, nb[node], env);
            } else {
                int acc, t;
                acc = mknil();
                t = fval[p][f];
                rpush(acc);
                while (vtype[t] == V_CONS) {
                    acc = mkcons(vx[t], acc);
                    rootstk_update(acc);
                    t = vy[t];
                }
                rpop();
                tfp[p]--;
                start_return(p, acc);
            }
        } else {
            int acc, t;
            acc = v;
            t = fval[p][f];
            rpush(acc);
            while (vtype[t] == V_CONS) {
                acc = mkcons(vx[t], acc);
                rootstk_update(acc);
                t = vy[t];
            }
            rpop();
            tfp[p]--;
            start_return(p, acc);
        }
    } else if (kind == F_REC) {
        int field, nxt, pair, kv;
        field = fidx[p][f];
        kv = nc[field] ? mkatom(na[field])
                       : mkint(na[field]);
        rpush(kv); rpush(v);
        pair = mkcons(v, mknil());
        pair = mkcons(kv, pair);
        fval[p][f] = mkcons(pair, fval[p][f]);
        rpop(); rpop();
        nxt = nnext[field];
        fidx[p][f] = nxt;
        if (nxt >= 0) start_eval(p, nb[nxt], env);
        else {
            int acc, t, rec;
            acc = mknil();
            t = fval[p][f];
            rpush(acc);
            while (vtype[t] == V_CONS) {
                acc = mkcons(vx[t], acc);
                rootstk_update(acc);
                t = vy[t];
            }
            rpop();
            rpush(acc);
            rec = val_alloc(V_REC, acc, na[node]);
            rpop();
            tfp[p]--;
            start_return(p, rec);
        }
    } else return 0;
    return 1;
}
void frame_return(int p)
{
    if (!frame_return_a(p))
        frame_return_b(p);
}
