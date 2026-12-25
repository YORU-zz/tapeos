/* trust7.c - bindings, borrow creation, patterns. */
#include "trust.h"
int bind_new(int name, int val, int ismut)
{
    int i, b;
    /* same-scope shadow of a reference releases
     * its borrow (lexical NLL approximation) */
    for (i = nbinding - 1; i >= frame_base; i--) {
        if (bactive[i] && bname[i] == name) {
            if (bscope[i] == scope_depth) {
                release_ref_binding(i);
                bactive[i] = 0;
            }
            break;
        }
    }
    if (nbinding >= MAXBIND) {
        seterr("binding pool full");
        return 0;
    }
    b = nbinding++;
    bname[b] = name;
    bkind[b] = vk[val]; bx[b] = vx[val];
    by[b] = vy[val]; bz[b] = vz[val];
    bmut[b] = ismut; bstate[b] = 0;
    bshared[b] = 0; bmutb[b] = 0;
    bscope[b] = scope_depth; bactive[b] = 1;
    brefcounted[b] = 0;
    if (vk[val] == V_REF) {
        bz[b] = vz[val] > 100 ? vz[val] - 100
                : vz[val] > 0 ? vz[val] : 0;
        if (vz[val] == -1 || vz[val] > 100) {
            brefcounted[b] = 1;
            vz[val] = bz[b];
        } else {
            if (vy[val]) bmutb[vx[val]]++;
            else bshared[vx[val]]++;
            brefcounted[b] = 1;
        }
    }
    return b;
}
void store_binding(int b, int val)
{
    release_ref_binding(b);
    bkind[b] = vk[val]; bx[b] = vx[val];
    by[b] = vy[val]; bz[b] = vz[val];
    bstate[b] = 0; brefcounted[b] = 0;
    if (vk[val] == V_REF) {
        bz[b] = vz[val] > 100 ? vz[val] - 100
                : vz[val] > 0 ? vz[val] : 0;
        if (vz[val] == -1 || vz[val] > 100) {
            brefcounted[b] = 1;
            vz[val] = bz[b];
        } else {
            if (vy[val]) bmutb[vx[val]]++;
            else bshared[vx[val]]++;
            brefcounted[b] = 1;
        }
    }
}
int read_var(int name, int move_it,
                    int node)
{
    int b, i;
    b = find_binding(name);
    if (b < 0) {
        if (s_eq(namebuf[name], "None"))
            return newval(V_OPTION, 0, 0);
        for (i = 0; i < nenum; i++)
            if (ename[i] == name)
                return intval(eval_[i]);
        i = find_fn(name);
        if (i >= 0) return newval(V_CLOSURE, i, -1);
        errline = nline[node];
        err_name("error[E0425]: cannot find value ",
                 name, " in this scope");
        return unitval();
    }
    if (bstate[b] == 1) {
        errline = nline[node];
        err_name("error[E0382]: use of moved "
                 "value: ", name,
                 " (value was moved earlier; "
                 "String/Vec do not implement "
                 "Copy - use .clone() before "
                 "the move, or borrow with &)");
        return unitval();
    }
    if (bstate[b] == 2) {
        errline = nline[node];
        err_name("error[E0381]: use of possibly "
                 "uninitialized variable: ", name,
                 " (assign a value first)");
        return unitval();
    }
    if (bmutb[b] > 0) {
        errline = nline[node];
        err_name("error[E0502]: cannot use ",
                 name, " because it is mutably "
                 "borrowed (the &mut borrow is "
                 "still alive)");
        return unitval();
    }
    if (move_it && is_owned_kind(bkind[b])) {
        if (bshared[b] > 0 || bmutb[b] > 0) {
            errline = nline[node];
            err_name("error[E0505]: cannot move "
                     "out of ", name, " because "
                     "it is borrowed");
            return unitval();
        }
        bstate[b] = 1;
    }
    i = newval(bkind[b], bx[b], by[b]);
    if (bkind[b] == V_REF) vz[i] = bz[b];
    return i;
}
int make_ref(int node, int mut)
{
    int target, b, v, idx;
    target = nb[node];
    idx = 0;
    if (ntype[target] == N_UN &&
        na[target] == U_DEREF &&
        ntype[nb[target]] == N_VAR) {
        /* reborrow &*r / &mut *r */
        b = find_binding(na[nb[target]]);
        if (b < 0 || bkind[b] != V_REF) {
            seterr("error: reborrow needs a "
                   "reference variable");
            return unitval();
        }
        if (mut && !by[b]) {
            errline = nline[node];
            err_name("error[E0596]: cannot borrow ",
                     na[nb[target]], " as mutable, "
                     "as it is not declared as "
                     "mutable (shared & cannot "
                     "become &mut)");
            return unitval();
        }
        v = newval(V_REF, bx[b], mut);
        vz[v] = bz[b];
        return v;
    }
    if (ntype[target] == N_INDEX &&
        ntype[na[target]] == N_VAR) {
        int iv, o;
        b = find_binding(na[na[target]]);
        if (b < 0) {
            seterr("error[E0425]: cannot find "
                   "value in this scope");
            return unitval();
        }
        iv = eval(nb[target], 0);
        o = bx[b];
        if (vk[iv] != V_INT || vx[iv] < 0 ||
            vx[iv] >= olen[o]) {
            seterr("panic: index out of bounds");
            return unitval();
        }
        idx = vx[iv] + 1;
        goto check_borrow;
    }
    if (ntype[target] != N_VAR) {
        seterr("error: Tiny Rust borrows named "
               "variables (let x = value; &x)");
        return unitval();
    }
    b = find_binding(na[target]);
    if (b < 0) {
        errline = nline[node];
        err_name("error[E0425]: cannot find value ",
                 na[target], " in this scope");
        return unitval();
    }
check_borrow:
    if (bstate[b] == 1) {
        errline = nline[node];
        err_name("error[E0382]: borrow of moved "
                 "value: ", bname[b],
                 " (it was moved earlier)");
        return unitval();
    }
    if (mut) {
        if (!bmut[b] && bkind[b] != V_REF) {
            errline = nline[node];
            err_name("error[E0596]: cannot borrow ",
                     bname[b], " as mutable, as "
                     "it is not declared as "
                     "mutable (help: let mut)");
            return unitval();
        }
        if (bshared[b] > 0) {
            errline = nline[node];
            err_name("error[E0502]: cannot borrow ",
                     bname[b], " as mutable "
                     "because it is also borrowed "
                     "as immutable");
            return unitval();
        }
        if (bmutb[b] > 0) {
            errline = nline[node];
            err_name("error[E0499]: cannot borrow ",
                     bname[b], " as mutable more "
                     "than once at a time");
            return unitval();
        }
        bmutb[b]++;
    } else {
        if (bmutb[b] > 0) {
            errline = nline[node];
            err_name("error[E0502]: cannot borrow ",
                     bname[b], " as immutable "
                     "because it is also borrowed "
                     "as mutable");
            return unitval();
        }
        bshared[b]++;
    }
    v = newval(V_REF, b, mut);
    vz[v] = idx ? idx + 100 : -1;
    return v;
}
int eval_receiver(int node, int *bind_out,
                  int *mutref_out)
{
    int b, v;
    *bind_out = -1; *mutref_out = 0;
    if (ntype[node] == N_VAR) {
        b = find_binding(na[node]);
        *bind_out = b;
        return read_var(na[node], 0, node);
    }
    if (ntype[node] == N_UN &&
        na[node] == U_DEREF &&
        ntype[nb[node]] == N_VAR) {
        b = find_binding(na[nb[node]]);
        if (b >= 0 && bkind[b] == V_REF) {
            *bind_out = bx[b];
            *mutref_out = by[b];
            v = newval(V_REF, bx[b], by[b]);
            vz[v] = bz[b];
            return v;
        }
    }
    return eval(node, 0);
}
void check_mutable_receiver(int node, int bind,
                            int mutref)
{
    if (mutref) return;
    if (bind < 0) return; /* temporary */
    if (!bmut[bind]) {
        errline = nline[node];
        err_name("error[E0596]: cannot borrow ",
                 bname[bind], " as mutable, as "
                 "it is not declared as mutable "
                 "(help: let mut)");
        return;
    }
    if (bshared[bind] > 0 || bmutb[bind] > 0) {
        errline = nline[node];
        err_name("error[E0502]: cannot borrow ",
                 bname[bind], " as mutable "
                 "because it is borrowed");
    }
}
int match_pattern(int pat, int val, int bind_it)
{
    int kind, inner;
    kind = na[pat];
    if (kind == P_WILD) return 1;
    if (kind == P_OR)
        return match_pattern(nb[pat], val, bind_it) ||
               match_pattern(nc[pat], val, bind_it);
    if (kind == P_BIND) {
        if (bind_it)
            bind_new(nb[pat], val, nc[pat]);
        return 1;
    }
    if (kind == P_PATH) {
        int i;
        val = deref_val(val);
        for (i = 0; i < nenum; i++)
            if (ename[i] == nb[pat])
                return vk[val] == V_INT &&
                       vx[val] == eval_[i];
        return 0;
    }
    if (kind == P_LIT) {
        int lit;
        lit = eval(nb[pat], 0);
        return val_eq(val, lit);
    }
    if (kind == P_RANGE) {
        val = deref_val(val);
        return vk[val] == V_INT &&
               vx[val] >= nb[pat] &&
               vx[val] <= nc[pat];
    }
    if (kind == P_TUPLE) {
        int p, idx, o;
        val = deref_val(val);
        if (vk[val] != V_VEC) return 0;
        o = vx[val]; p = nb[pat]; idx = 0;
        while (p >= 0) {
            if (idx >= olen[o]) return 0;
            if (!match_pattern(p,
                    elem_val(o, idx), bind_it))
                return 0;
            idx++; p = nnext[p];
        }
        return idx == olen[o];
    }
    val = deref_val(val);
    if (kind == P_NONE)
        return vk[val] == V_OPTION && vy[val] == 0;
    if (kind == P_SOME) {
        if (vk[val] != V_OPTION || vy[val] == 0)
            return 0;
        inner = elem_val(vx[val], 0);
        return match_pattern(nb[pat], inner, bind_it);
    }
    if (kind == P_OK) {
        if (vk[val] != V_RESULT || vy[val] == 0)
            return 0;
        inner = elem_val(vx[val], 0);
        return match_pattern(nb[pat], inner, bind_it);
    }
    if (kind == P_ERR) {
        if (vk[val] != V_RESULT || vy[val] != 0)
            return 0;
        inner = elem_val(vx[val], 0);
        return match_pattern(nb[pat], inner, bind_it);
    }
    return 0;
}
void bind_pattern(int pat, int val, int move_it)
{
    (void)move_it;
    if (!match_pattern(pat, val, 1) && !err)
        seterr("error: pattern does not match "
               "value (irrefutable pattern "
               "required in let)");
}
int pattern_binds(int pat)
{
    int kind;
    kind = na[pat];
    if (kind == P_BIND) return 1;
    if (kind == P_OR)
        return pattern_binds(nb[pat]) ||
               pattern_binds(nc[pat]);
    if (kind == P_SOME || kind == P_OK ||
        kind == P_ERR)
        return pattern_binds(nb[pat]);
    if (kind == P_TUPLE) {
        int p;
        p = nb[pat];
        while (p >= 0) {
            if (pattern_binds(p)) return 1;
            p = nnext[p];
        }
    }
    return 0;
}
