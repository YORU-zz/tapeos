/* trust8.c - statements, blocks, assignment. */
#include "trust.h"
int exec_block(int node);
int exec_stmt(int node)
{
    int v, mark, pat, init;
    if (err || flow != F_NORMAL) return unitval();
    mark = vtop;
    if (ntype[node] == N_FNDEF)
        return unitval();
    if (ntype[node] == N_LET) {
        pat = na[node]; init = nb[node];
        if (init < 0) {
            int b;
            if (na[pat] != P_BIND) {
                seterr("error: uninitialised "
                       "binding needs a name");
                return unitval();
            }
            v = unitval();
            b = bind_new(nb[pat], v, nc[node] == 1);
            bstate[b] = 2;
            if (nc[node] == 2) bmut[b] = 0;
            return unitval();
        }
        v = eval(init, 1);
        if (err) return unitval();
        if (vk[v] == V_REF && na[pat] == P_BIND) {
            bind_new(nb[pat], v, nc[pat]);
        } else {
            bind_pattern(pat, v, 1);
            /* let mut on a plain binding */
            if (na[pat] == P_BIND && nc[pat])
                bmut[nbinding - 1] = 1;
        }
        release_temps(mark);
        vtop = mark;
        return unitval();
    }
    if (ntype[node] == N_RETURN) {
        if (na[node] >= 0) flow_val = eval(na[node], 1);
        else flow_val = unitval();
        flow = F_RETURN;
        return flow_val;
    }
    if (ntype[node] == N_BREAK) {
        if (na[node] >= 0) flow_val = eval(na[node], 1);
        else flow_val = unitval();
        flow = F_BREAK;
        return flow_val;
    }
    if (ntype[node] == N_CONTINUE) {
        flow = F_CONTINUE;
        return unitval();
    }
    if (ntype[node] == N_ASSIGN) {
        v = eval(node, 0);
        release_temps(mark);
        vtop = mark;
        return v;
    }
    if (ntype[node] == N_EXPR) {
        if (na[node] < 0) return unitval();
        v = eval(na[node], nc[node] == 0);
        if (nc[node] != 0) {
            release_temps(mark);
            vtop = mark;
            return unitval();
        }
        return v;
    }
    v = eval(node, 0);
    return v;
}
int exec_block(int node)
{
    int stmt, mark, result, last;
    mark = nbinding;
    scope_depth++;
    result = unitval();
    stmt = na[node];
    while (stmt >= 0 && !err &&
           flow == F_NORMAL) {
        last = nnext[stmt] < 0;
        if (ntype[stmt] == N_EXPR &&
            nc[stmt] == 0 && !last) {
            errline = nline[stmt];
            seterr("error: expected `;` after "
                   "expression");
            break;
        }
        if (last && ntype[stmt] == N_EXPR &&
            nc[stmt] == 2)
            result = eval(na[stmt], 1);
        else
            result = exec_stmt(stmt);
        stmt = nnext[stmt];
    }
    scope_depth--;
    scope_pop(mark);
    return result;
}
int do_assign(int node)
{
    int target, rhs, b, op, cur, nv, idx, o;
    target = na[node]; op = nc[node];
    if (ntype[target] == N_VAR) {
        b = find_binding(na[target]);
        if (b < 0) {
            errline = nline[node];
            err_name("error[E0425]: cannot find "
                     "value ", na[target],
                     " in this scope");
            return unitval();
        }
        if (bstate[b] != 2 && !bmut[b]) {
            errline = nline[node];
            err_name("error[E0384]: cannot assign "
                     "twice to immutable variable ",
                     na[target],
                     " (help: declare it with "
                     "let mut, or shadow it with "
                     "a new let)");
            return unitval();
        }
        if (bshared[b] > 0 || bmutb[b] > 0) {
            errline = nline[node];
            err_name("error[E0506]: cannot assign "
                     "to ", na[target], " because "
                     "it is borrowed");
            return unitval();
        }
        if (op) {
            cur = read_var(na[target], 0, node);
            rhs = eval(nb[node], 0);
            nv = eval_binop(op, cur, rhs, node);
            store_binding(b, nv);
        } else {
            rhs = eval(nb[node], 1);
            if (!err) store_binding(b, rhs);
        }
        return unitval();
    }
    if (ntype[target] == N_UN &&
        na[target] == U_DEREF &&
        ntype[nb[target]] == N_VAR) {
        int rb, t;
        rb = find_binding(na[nb[target]]);
        if (rb < 0 || bkind[rb] != V_REF) {
            seterr("error[E0614]: type cannot be "
                   "dereferenced");
            return unitval();
        }
        if (!by[rb]) {
            errline = nline[node];
            err_name("error[E0594]: cannot assign "
                     "to ", na[nb[target]],
                     ", which is behind a & "
                     "reference (help: use &mut)");
            return unitval();
        }
        t = bx[rb];
        rhs = eval(nb[node], op ? 0 : 1);
        if (op) {
            cur = newval(bkind[t], bx[t], by[t]);
            nv = eval_binop(op, cur, rhs, node);
            store_binding(t, nv);
        } else if (bz[rb] > 0) {
            o = bx[t];
            set_elem(o, bz[rb] - 1, rhs);
        } else {
            store_binding(t, rhs);
        }
        return unitval();
    }
    if (ntype[target] == N_INDEX) {
        int bind, mutref, base, iv;
        base = eval_receiver(na[target], &bind,
                             &mutref);
        check_mutable_receiver(node, bind, mutref);
        if (err) return unitval();
        base = deref_val(base);
        iv = eval(nb[target], 0);
        rhs = eval(nb[node], op ? 0 : 1);
        if (vk[base] != V_VEC ||
            vx[iv] < 0 || vx[iv] >= olen[vx[base]]) {
            seterr("panic: index out of bounds");
            return unitval();
        }
        o = vx[base]; idx = vx[iv];
        if (op) {
            cur = elem_val(o, idx);
            nv = eval_binop(op, cur, rhs, node);
            set_elem(o, idx, nv);
        } else {
            set_elem(o, idx, rhs);
        }
        return unitval();
    }
    if (ntype[target] == N_FIELD) {
        int bind, mutref, base, f, fi;
        base = eval_receiver(na[target], &bind,
                             &mutref);
        check_mutable_receiver(node, bind, mutref);
        if (err) return unitval();
        base = deref_val(base);
        if (vk[base] != V_STRUCT) {
            seterr("error[E0609]: no field on "
                   "this type");
            return unitval();
        }
        f = sfields[otype[vx[base]]]; fi = 0;
        while (f >= 0 && na[f] != nb[target]) {
            fi++; f = nnext[f];
        }
        if (f < 0) {
            seterr("error[E0609]: no such field");
            return unitval();
        }
        rhs = eval(nb[node], op ? 0 : 1);
        o = vx[base];
        if (op) {
            cur = elem_val(o, fi);
            nv = eval_binop(op, cur, rhs, node);
            set_elem(o, fi, nv);
        } else {
            set_elem(o, fi, rhs);
        }
        return unitval();
    }
    seterr("error[E0070]: invalid left-hand "
           "side of assignment");
    return unitval();
}
