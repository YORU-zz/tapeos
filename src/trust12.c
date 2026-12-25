/* trust12.c - call/macro/field/index/method eval. */
#include "trust.h"
int eval_rest2(int node, int move_it)
{
    int v, a, b, i, o;
    (void)a; (void)b; (void)i; (void)o;
    if (ntype[node] == N_CALL) {
        int fidx, args_head;
        v = builtin_call(na[node], nb[node]);
        if (v >= 0) return v;
        if (err) return unitval();
        fidx = find_fn(na[node]);
        if (fidx >= 0) {
            args_head = eval_args(nb[node],
                                  fparams[fidx], -1);
            if (err) return unitval();
            return call_fn(fidx, args_head, 0, -1,
                           args_head >= 0 ?
                           args_head : vtop);
        }
        b = find_binding(na[node]);
        if (b >= 0) {
            v = read_var(na[node], 0, node);
            if (vk[v] == V_CLOSURE) {
                args_head = eval_args(nb[node],
                                      -1, -1);
                if (vy[v] == -1) {
                    return call_fn(vx[v], args_head,
                                   0, -1, args_head);
                }
                return call_closure(v, args_head);
            }
        }
        errline = nline[node];
        err_name("error[E0425]: cannot find "
                 "function ", na[node],
                 " in this scope");
        return unitval();
    }
    if (ntype[node] == N_MACRO)
        return macro_call(na[node], nb[node]);
    if (ntype[node] == N_FIELD) {
        int recv;
        recv = deref_val(eval(na[node], 0));
        if (vk[recv] == V_STRUCT) {
            int f, fi;
            f = sfields[otype[vx[recv]]]; fi = 0;
            while (f >= 0 && na[f] != nb[node]) {
                fi++; f = nnext[f];
            }
            if (f < 0) {
                seterr("error[E0609]: no such "
                       "field");
                return unitval();
            }
            v = elem_val(vx[recv], fi);
            if (move_it && is_owned_kind(vk[v]) &&
                ntype[na[node]] == N_VAR) {
                seterr("error[E0507]: cannot "
                       "move out of struct field "
                       "(clone it instead)");
                return unitval();
            }
            return v;
        }
        if (vk[recv] == V_VEC && vy[recv]) {
            i = namebuf[nb[node]][0] - '0';
            if (i < 0 || i >= olen[vx[recv]]) {
                seterr("error[E0609]: no such "
                       "field");
                return unitval();
            }
            return elem_val(vx[recv], i);
        }
        seterr("error[E0609]: no field on "
               "this type");
        return unitval();
    }
    if (ntype[node] == N_INDEX) {
        int base, iv;
        base = deref_val(eval(na[node], 0));
        iv = deref_val(eval(nb[node], 0));
        if (vk[base] == V_STRING ||
            vk[base] == V_STRLIT) {
            seterr("error[E0277]: the type str "
                   "cannot be indexed by usize "
                   "(use .chars() / bytes in "
                   "real Rust; empty cell here)");
            return unitval();
        }
        if (vk[base] != V_VEC) {
            seterr("error[E0608]: cannot index "
                   "into this type");
            return unitval();
        }
        if (vx[iv] < 0 || vx[iv] >= olen[vx[base]]) {
            errline = nline[node];
            seterr("panic: index out of bounds: "
                   "the len is smaller than the "
                   "index");
            return unitval();
        }
        v = elem_val(vx[base], vx[iv]);
        if (move_it && is_owned_kind(vk[v])) {
            seterr("error[E0507]: cannot move "
                   "out of index of Vec "
                   "(clone it, or use .remove() "
                   "in real Rust)");
            return unitval();
        }
        return v;
    }
    if (ntype[node] == N_METHOD) {
        int bind, mutref, recv, si, fidx;
        char full[48]; int j, k;
        recv = eval_receiver(na[node], &bind,
                             &mutref);
        if (err) return unitval();
        v = deref_val(recv);
        if (vk[v] == V_STRUCT) {
            si = otype[vx[v]];
            j = 0;
            for (k = 0; namebuf[sname[si]][k]; k++)
                full[j++] = namebuf[sname[si]][k];
            full[j++] = '.';
            for (k = 0; namebuf[nb[node]][k] &&
                 j < 46; k++)
                full[j++] = namebuf[nb[node]][k];
            full[j] = 0;
            fidx = find_fn(intern_name(full, j));
            if (fidx >= 0) {
                int args_head, self_val;
                args_head = eval_args(nc[node],
                                      fparams[fidx],
                                      recv);
                if (err) return unitval();
                if (fparams[fidx] >= 0 &&
                    nb[fparams[fidx]] == 5) {
                    if (bind >= 0 &&
                        is_owned_kind(bkind[bind])) {
                        if (bshared[bind] > 0 ||
                            bmutb[bind] > 0) {
                            seterr("error[E0505]: "
                                   "cannot move "
                                   "borrowed value");
                            return unitval();
                        }
                        bstate[bind] = 1;
                    }
                    self_val = v;
                } else if (fparams[fidx] >= 0 &&
                           nb[fparams[fidx]] == 4) {
                    check_mutable_receiver(node,
                                           bind,
                                           mutref);
                    if (err) return unitval();
                    if (bind >= 0 && !mutref) {
                        /* implicit &mut self */
                        bmutb[bind]++;
                        self_val = newval(V_REF,
                                          bind, 1);
                        vz[self_val] = -1;
                        return call_fn(fidx,
                                       args_head, 0,
                                       self_val,
                                       args_head >= 0 ?
                                       args_head :
                                       self_val);
                    }
                    self_val = recv;
                } else if (fparams[fidx] >= 0 &&
                           nb[fparams[fidx]] == 3) {
                    if (bind >= 0 && !mutref &&
                        bmutb[bind] > 0) {
                        seterr("error[E0502]: "
                               "cannot borrow as "
                               "immutable because "
                               "mutably borrowed");
                        return unitval();
                    }
                    if (bind >= 0 && !mutref) {
                        bshared[bind]++;
                        self_val = newval(V_REF,
                                          bind, 0);
                        vz[self_val] = -1;
                        return call_fn(fidx,
                                       args_head, 0,
                                       self_val,
                                       args_head >= 0 ?
                                       args_head :
                                       self_val);
                    }
                    self_val = recv;
                } else {
                    self_val = recv;
                }
                return call_fn(fidx, args_head, 0,
                               self_val,
                               args_head >= 0 ?
                               args_head : self_val);
            }
        }
        return builtin_method(na[node], recv,
                              nb[node], nc[node]);
    }
    return unitval();
}
