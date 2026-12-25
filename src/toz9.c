/* toz9.c - Tiny Oz node evaluation
 * dispatch (resident). */
#include "toz.h"
void eval_node(int p)
{
    int node, env, kind, f;
    node = tnode[p];
    env = tenv[p];
    kind = ntype[node];
    if (kind == N_INT) {
        start_return(p, mkint(na[node]));
    } else if (kind == N_ATOM) {
        start_return(p, mkatom(na[node]));
    } else if (kind == N_NIL) {
        start_return(p, mknil());
    } else if (kind == N_STR) {
        start_return(p, mkstrval(na[node]));
    } else if (kind == N_ANON) {
        start_return(p, mkvar());
    } else if (kind == N_VAR) {
        int v;
        v = env_lookup(env, na[node]);
        if (v < 0 && repl_mode) {
            v = mkvar();
            repl_env = env_extend(na[node], v,
                                  repl_env);
            global_env = repl_env;
            tenv[p] = env_extend(na[node], v, env);
        }
        if (v < 0) {
            seterr("unbound variable");
            raise_atom(p, atom_error);
        } else start_return(p, v);
    } else if (kind == N_SKIP) {
        start_return(p, mkunit());
    } else if (kind == N_SEQ) {
        if (na[node] < 0) {
            start_return(p, mkunit());
            return;
        }
        f = push_frame(p, F_SEQ, node, env);
        if (f < 0) return;
        fidx[p][f] = nnext[na[node]];
        start_eval(p, na[node], env);
    } else if (kind == N_LOCAL) {
        int d, env2;
        env2 = env;
        erpush(env2);
        for (d = na[node]; d >= 0; d = nnext[d]) {
            int cell;
            cell = mkvar();
            env2 = env_extend(na[d], cell, env2);
        }
        erpop();
        start_eval(p, nb[node], env2);
    } else if (kind == N_THREAD) {
        if (spawn_thread(na[node], env) < 0) {
            seterr("too many threads");
            raise_atom(p, atom_error);
        } else start_return(p, mkunit());
    } else if (kind == N_FUN) {
        int name, funv;
        name = nc[node] / 2 - 2;
        funv = val_alloc(V_FUN, node, env);
        if (name >= 0) {
            int v;
            v = env_lookup(env, name);
            if (v < 0 && repl_mode) {
                v = mkvar();
                repl_env = env_extend(name, v,
                                      repl_env);
            }
            if (v < 0) {
                seterr("unbound variable");
                raise_atom(p, atom_error);
            } else if (!unify(v, funv)) {
                raise_atom(p, atom_failure);
            } else start_return(p, mkunit());
        } else start_return(p, funv);
    } else if (kind == N_BIN) {
        f = push_frame(p, F_BIN, node, env);
        if (f >= 0) start_eval(p, nb[node], env);
    } else if (kind == N_UN) {
        f = push_frame(p, F_UN, node, env);
        if (f >= 0) start_eval(p, nb[node], env);
    } else if (kind == N_CONS) {
        f = push_frame(p, F_CONS, node, env);
        if (f >= 0) start_eval(p, na[node], env);
    } else if (kind == N_LIST) {
        f = push_frame(p, F_LIST, node, env);
        if (f < 0) return;
        fidx[p][f] = na[node];
        fval[p][f] = mknil();
        if (na[node] >= 0)
            start_eval(p, na[node], env);
        else if (nb[node] >= 0) {
            fstate[p][f] = 1;
            start_eval(p, nb[node], env);
        } else start_return(p, mknil());
    } else if (kind == N_REC) {
        f = push_frame(p, F_REC, node, env);
        if (f < 0) return;
        fidx[p][f] = na[node] >= 0 ? nb[node] : -1;
        fidx[p][f] = nb[node];
        fval[p][f] = mknil();
        if (nb[node] >= 0)
            start_eval(p, nb[nb[node]], env);
        else {
            int rec;
            rec = val_alloc(V_REC, mknil(),
                            na[node]);
            tfp[p]--;
            start_return(p, rec);
        }
    } else if (kind == N_CALL) {
        f = push_frame(p, F_CALL, node, env);
        if (f >= 0) start_eval(p, na[node], env);
    } else if (kind == N_UNIFY) {
        f = push_frame(p, F_UNIFY, node, env);
        if (f >= 0) start_eval(p, na[node], env);
    } else if (kind == N_ASSIGN) {
        f = push_frame(p, F_ASSIGN, node, env);
        if (f >= 0) start_eval(p, na[node], env);
    } else if (kind == N_IF) {
        f = push_frame(p, F_IF, node, env);
        if (f >= 0) start_eval(p, na[node], env);
    } else if (kind == N_CASE) {
        f = push_frame(p, F_CASE, node, env);
        if (f >= 0) start_eval(p, na[node], env);
    } else if (kind == N_FOR) {
        int spec;
        spec = nb[node];
        f = push_frame(p, F_FOR, node, env);
        if (f >= 0) start_eval(p, na[spec], env);
    } else if (kind == N_WHILE) {
        f = push_frame(p, F_WHILE, node, env);
        if (f >= 0) start_eval(p, na[node], env);
    } else if (kind == N_TRY) {
        f = push_frame(p, F_TRY, node, env);
        if (f >= 0) start_eval(p, na[node], env);
    } else if (kind == N_RAISE) {
        f = push_frame(p, F_RAISE, node, env);
        if (f >= 0) start_eval(p, na[node], env);
    } else if (kind == N_FEAT) {
        f = push_frame(p, F_FEAT, node, env);
        if (f >= 0) start_eval(p, na[node], env);
    } else {
        seterr("bad node");
        raise_atom(p, atom_error);
    }
}
