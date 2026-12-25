/* toz11.c - Tiny Oz frame returns 2
 * (resident). */
#include "toz.h"
void frame_return_b(int p)
{
    int f, kind, node, env, v;
    f = tfp[p] - 1;
    kind = fkind[p][f];
    node = fnode[p][f];
    env = fenv[p][f];
    v = tresult[p];
    if (kind == F_CALL) {
        if (fstate[p][f] == 0) {
            int d;
            d = deref(v);
            if (vtype[d] == V_VAR) {
                suspend_thread(p); return;
            }
            fval[p][f] = v;
            fstate[p][f] = 1;
            fidx[p][f] = nb[node];
            fval2[p][f] = mknil();
            /* argc kept in farg via count node:
             * reuse fidx chain + state; argc is
             * recomputed from collected marker */
            if (fidx[p][f] >= 0)
                start_eval(p, fidx[p][f], env);
            else fstate[p][f] = 2;
            if (fstate[p][f] == 2) {
                /* fall through to apply below */
                goto apply_call;
            }
        } else if (fstate[p][f] == 1) {
            int argc, nxt;
            argc = 0;
            {
                int t;
                for (t = nb[node]; t >= 0;
                     t = nnext[t]) {
                    if (t == fidx[p][f]) break;
                    argc++;
                }
            }
            if (argc >= MAXARG) {
                seterr("too many arguments");
                raise_atom(p, atom_error);
                return;
            }
            farg[p][f][argc] = v;
            nxt = nnext[fidx[p][f]];
            fidx[p][f] = nxt;
            if (nxt >= 0) {
                start_eval(p, nxt, env);
                return;
            }
            fstate[p][f] = 2;
            goto apply_call;
        } else if (fstate[p][f] == 3) {
            /* Delay finished sleeping */
            tfp[p]--;
            start_return(p, mkunit());
            return;
        } else {
            goto apply_call;
        }
        return;
apply_call:
        {
            int d, argc, t, args[MAXARG], i;
            d = deref(fval[p][f]);
            if (vtype[d] == V_VAR) {
                suspend_thread(p); return;
            }
            argc = 0;
            for (t = nb[node]; t >= 0; t = nnext[t])
                argc++;
            for (i = 0; i < argc; i++)
                args[i] = farg[p][f][i];
            if (vtype[d] == V_BUILTIN) {
                int out, r;
                r = builtin_call(p, vx[d], args,
                                 argc, &out);
                if (r == 1) {
                    tfp[p]--;
                    start_return(p, out);
                } else if (r == 0) {
                    suspend_thread(p);
                } else if (r == 2) {
                    int id;
                    id = vx[d];
                    tfp[p]--;
                    listop_init(p, id, args, argc);
                } else if (r == 3) {
                    fstate[p][f] = 3;
                    /* status already TS_SLEEP */
                }
                return;
            }
            tfp[p]--;
            apply_value(p, fval[p][f], args, argc);
        }
    } else if (kind == F_UNIFY) {
        if (fstate[p][f] == 0) {
            fval[p][f] = v;
            fstate[p][f] = 1;
            start_eval(p, nb[node], env);
        } else {
            if (!unify(fval[p][f], v)) {
                raise_atom(p, atom_failure);
                return;
            }
            tfp[p]--;
            start_return(p, mkunit());
        }
    } else if (kind == F_ASSIGN) {
        if (fstate[p][f] == 0) {
            fval[p][f] = v;
            fstate[p][f] = 1;
            start_eval(p, nb[node], env);
        } else {
            int d;
            d = deref(fval[p][f]);
            if (vtype[d] == V_VAR) {
                suspend_thread(p); return;
            }
            if (vtype[d] != V_CELL) {
                raise_atom(p, atom_error);
                return;
            }
            vx[d] = v;
            tfp[p]--;
            start_return(p, mkunit());
        }
    } else if (kind == F_IF) {
        int d;
        d = deref(v);
        if (vtype[d] == V_VAR) { suspend_thread(p); return; }
        if (vtype[d] != V_ATOM ||
            (vx[d] != atom_true &&
             vx[d] != atom_false)) {
            raise_atom(p, atom_error);
            return;
        }
        tfp[p]--;
        start_eval(p, vx[d] == atom_true
                      ? nb[node] : nc[node], env);
    } else if (kind == F_CASE) {
        int clause, benv, r;
        if (fstate[p][f] == 0) {
            fval[p][f] = v;
            fstate[p][f] = 1;
        }
        r = match_case(node, fval[p][f], env,
                       &clause, &benv);
        if (r < 0) { suspend_thread(p); return; }
        if (r == 0) {
            raise_atom(p, atom_failure);
            return;
        }
        tfp[p]--;
        start_eval(p, nb[clause], benv);
    } else if (kind == F_FEAT) {
        int d, r;
        d = deref(v);
        if (vtype[d] == V_VAR) { suspend_thread(p); return; }
        if (vtype[d] == V_REC) {
            r = rec_field(d, nb[node], nc[node]);
            if (r < 0) {
                raise_atom(p, atom_error);
                return;
            }
            tfp[p]--;
            start_return(p, r);
        } else if (vtype[d] == V_CONS &&
                   !nc[node] && nb[node] == 1) {
            tfp[p]--;
            start_return(p, vx[d]);
        } else if (vtype[d] == V_CONS &&
                   !nc[node] && nb[node] == 2) {
            tfp[p]--;
            start_return(p, vy[d]);
        } else {
            raise_atom(p, atom_error);
            return;
        }
    } else if (kind == F_RAISE) {
        tfp[p]--;
        raise_exc(p, v);
    } else if (kind == F_WHILE) {
        if (fstate[p][f] == 0) {
            int d;
            d = deref(v);
            if (vtype[d] == V_VAR) {
                suspend_thread(p); return;
            }
            if (!truthy(v)) {
                tfp[p]--;
                start_return(p, mkunit());
            } else {
                fstate[p][f] = 1;
                start_eval(p, nb[node], env);
            }
        } else {
            fstate[p][f] = 0;
            start_eval(p, na[node], env);
        }
    } else if (kind == F_FOR) {
        int spec;
        spec = nb[node];
        if (ntype[spec] == N_RANGE) {
            if (fstate[p][f] == 0) {
                int lo;
                if (need_int(p, v, &lo) <= 0)
                    return;
                farg[p][f][0] = lo;
                fstate[p][f] = 1;
                start_eval(p, nb[spec], env);
            } else if (fstate[p][f] == 1) {
                int hi;
                if (need_int(p, v, &hi) <= 0)
                    return;
                farg[p][f][1] = hi;
                if (nc[spec] >= 0) {
                    fstate[p][f] = 2;
                    start_eval(p, nc[spec], env);
                } else {
                    farg[p][f][2] = 1;
                    fstate[p][f] = 3;
                    goto for_range_iter;
                }
            } else if (fstate[p][f] == 2) {
                int st;
                if (need_int(p, v, &st) <= 0)
                    return;
                farg[p][f][2] = st == 0 ? 1 : st;
                fstate[p][f] = 3;
                goto for_range_iter;
            } else {
                goto for_range_iter;
            }
            return;
for_range_iter:
            {
                int curi, hi, st;
                curi = farg[p][f][0];
                hi = farg[p][f][1];
                st = farg[p][f][2];
                if ((st > 0 && curi > hi) ||
                    (st < 0 && curi < hi)) {
                    tfp[p]--;
                    start_return(p, mkunit());
                } else {
                    int cell, env2;
                    farg[p][f][0] = curi + st;
                    cell = mkvar();
                    vx[cell] = mkint(curi);
                    env2 = env_extend(na[node],
                                      cell, env);
                    start_eval(p, nc[node], env2);
                }
            }
        } else {
            /* for X in ListOrStream do ... */
            int d;
            if (fstate[p][f] == 0) {
                fval[p][f] = v;
                fstate[p][f] = 1;
            }
            d = deref(fval[p][f]);
            if (vtype[d] == V_VAR) {
                suspend_thread(p); return;
            }
            if (vtype[d] == V_NIL) {
                tfp[p]--;
                start_return(p, mkunit());
            } else if (vtype[d] == V_CONS) {
                int cell, env2;
                fval[p][f] = vy[d];
                cell = mkvar();
                vx[cell] = vx[d];
                env2 = env_extend(na[node], cell,
                                  env);
                start_eval(p, nc[node], env2);
            } else {
                raise_atom(p, atom_error);
                return;
            }
        }
    } else if (kind == F_LISTOP) {
        listop_step(p, f);
    } else {
        tfp[p]--;
        start_return(p, v);
    }
}
