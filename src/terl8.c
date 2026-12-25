/* terl8.c - Tiny Erlang step: eval mode. */
#include "terl.h"
void step_return(int p);
void step(int p)
{
    int node, env, f;
    cur = p;
    if (pmode[p] == 0) {
        node = pnode[p];
        env = penv[p];
        if (node < 0) {
            start_return(p, mknil());
            return;
        }
        if (ntype[node] == N_INT) {
            start_return(p, mkint(na[node]));
            return;
        }
        if (ntype[node] == N_ATOM) {
            start_return(p, mkatom(na[node]));
            return;
        }
        if (ntype[node] == N_NIL) {
            start_return(p, mknil());
            return;
        }
        if (ntype[node] == N_STR) {
            start_return(p, mkstrval(na[node]));
            return;
        }
        if (ntype[node] == N_VAR) {
            int v;
            v = env_lookup(env, na[node]);
            if (v < 0) {
                seterr("unbound variable");
                start_return(p, mknil());
                return;
            }
            start_return(p, v);
            return;
        }
        if (ntype[node] == N_FUN) {
            start_return(p,
                val_alloc(V_FUN, na[node], env));
            return;
        }
        if (ntype[node] == N_CONS) {
            f = push_frame(p, F_CONS, node, env);
            if (f < 0) return;
            start_eval(p, na[node], env);
            return;
        }
        if (ntype[node] == N_TUPLE) {
            f = push_frame(p, F_TUPLE, node, env);
            if (f < 0) return;
            fidx[p][f] = 0;
            if (na[node] < 0) {
                start_return(p,
                    val_alloc(V_TUPLE, mknil(), 0));
                pfp[p]--;
                return;
            }
            fnode[p][f] = na[node];
            start_eval(p, na[node], env);
            return;
        }
        if (ntype[node] == N_BINOP) {
            f = push_frame(p, F_BIN, node, env);
            if (f < 0) return;
            start_eval(p, nb[node], env);
            return;
        }
        if (ntype[node] == N_UNOP) {
            f = push_frame(p, F_UN, node, env);
            if (f < 0) return;
            start_eval(p, nb[node], env);
            return;
        }
        if (ntype[node] == N_MATCH) {
            f = push_frame(p, F_MATCH, node, env);
            if (f < 0) return;
            start_eval(p, nb[node], env);
            return;
        }
        if (ntype[node] == N_SEND) {
            f = push_frame(p, F_SEND, node, env);
            if (f < 0) return;
            start_eval(p, na[node], env);
            return;
        }
        if (ntype[node] == N_CALL) {
            f = push_frame(p, F_CALL, node, env);
            if (f < 0) return;
            fidx[p][f] = 0;
            if (nb[node] < 0) {
                /* no args: apply now */
                pfp[p]--;
                if (na[node] >= 0)
                    apply_named(p, nc[node],
                                na[node], 0, 0);
                else
                    start_eval(p, nc[node], env);
                return;
            }
            fnode[p][f] = nb[node];
            /* keep call node in fval2 as int */
            fval2[p][f] = mkint(node);
            start_eval(p, nb[node], env);
            return;
        }
        if (ntype[node] == N_CASE) {
            f = push_frame(p, F_CASE, node, env);
            if (f < 0) return;
            start_eval(p, na[node], env);
            return;
        }
        if (ntype[node] == N_IF) {
            begin_trial(p, na[node], CK_IF, env,
                        mknil(), 0, 0);
            return;
        }
        if (ntype[node] == N_RECV) {
            f = push_frame(p, F_RECV, node, env);
            if (f < 0) return;
            if (nb[node] >= 0) {
                fstate[p][f] = 0;
                start_eval(p, nb[node], env);
            } else {
                fstate[p][f] = 1;
                fidx[p][f] = -1;
                start_return(p, mknil());
            }
            return;
        }
        seterr("bad node");
        start_return(p, mknil());
        return;
    }
    step_return(p);
}
