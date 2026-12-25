/* terl9.c - Tiny Erlang step: return mode. */
#include "terl.h"
void step_return(int p)
{
    int node, env, f;
    if (pfp[p] == 0) {
        pstatus[p] = PS_DONE;
        if (p == 0) main_done = 1;
        return;
    }
    f = pfp[p] - 1;
    node = fnode[p][f];
    env = fenv[p][f];
    if (fkind[p][f] == F_SEQ) {
        int nxt;
        nxt = nnext[node];
        if (nxt >= 0) {
            fnode[p][f] = nxt;
            start_eval(p, nxt, env);
        } else {
            if (p == 0 && pfp[p] == 1)
                repl_env = env;
            pfp[p]--;
            /* presult stays */
        }
        return;
    }
    if (fkind[p][f] == F_CONS) {
        if (fstate[p][f] == 0) {
            fstate[p][f] = 1;
            fval[p][f] = presult[p];
            start_eval(p, nb[node], env);
        } else {
            int v;
            v = mkcons(fval[p][f], presult[p]);
            pfp[p]--;
            start_return(p, v);
        }
        return;
    }
    if (fkind[p][f] == F_TUPLE) {
        int idx, nxt;
        idx = fidx[p][f];
        if (idx < MAXARG) farg[p][f][idx] = presult[p];
        idx++;
        fidx[p][f] = idx;
        nxt = nnext[node];
        if (nxt >= 0) {
            fnode[p][f] = nxt;
            start_eval(p, nxt, env);
        } else {
            int v, i;
            v = mknil();
            rpush(v);
            for (i = idx - 1; i >= 0; i--) {
                v = mkcons(farg[p][f][i], v);
                rootstk_update(v);
            }
            rpop();
            rpush(v);
            v = val_alloc(V_TUPLE, v, idx);
            rpop();
            pfp[p]--;
            start_return(p, v);
        }
        return;
    }
    if (fkind[p][f] == F_UN) {
        int v, op;
        op = na[node];
        v = presult[p];
        pfp[p]--;
        if (op == OP_NEG) {
            if (vtype[v] != V_INT) {
                seterr("badarith");
                start_return(p, mknil());
            } else start_return(p, mkint(-vx[v]));
        } else if (op == OP_NOT) {
            start_return(p, mkatom(truthy(v) ?
                atom_false : atom_true));
        } else if (op == OP_BNOT) {
            if (vtype[v] != V_INT) {
                seterr("badarith");
                start_return(p, mknil());
            } else start_return(p, mkint(~vx[v]));
        }
        return;
    }
    if (fkind[p][f] == F_BIN) {
        int op;
        op = na[node];
        if (fstate[p][f] == 0) {
            fval[p][f] = presult[p];
            if (op == OP_ANDALSO &&
                !truthy(presult[p])) {
                pfp[p]--;
                start_return(p, mkatom(atom_false));
                return;
            }
            if (op == OP_ORELSE &&
                truthy(presult[p])) {
                pfp[p]--;
                start_return(p, mkatom(atom_true));
                return;
            }
            fstate[p][f] = 1;
            start_eval(p, nc[node], env);
            return;
        }
        {
            int a, b, r;
            a = fval[p][f];
            b = presult[p];
            pfp[p]--;
            r = binop_eval(op, a, b);
            start_return(p, r);
        }
        return;
    }
    if (fkind[p][f] == F_MATCH) {
        int e, v;
        v = presult[p];
        e = match_pat(na[node], v, env);
        if (e == -2 || !check_dups(e, env)) {
            seterr("badmatch");
            pfp[p]--;
            start_return(p, v);
            return;
        }
        pfp[p]--;
        /* propagate bindings to enclosing seq */
        if (pfp[p] > 0 &&
            fkind[p][pfp[p] - 1] == F_SEQ)
            fenv[p][pfp[p] - 1] = e;
        else
            penv[p] = e;
        start_return(p, v);
        return;
    }
    if (fkind[p][f] == F_SEND) {
        if (fstate[p][f] == 0) {
            fstate[p][f] = 1;
            fval[p][f] = presult[p];
            start_eval(p, nb[node], env);
        } else {
            int pidv, msg;
            pidv = fval[p][f];
            msg = presult[p];
            pfp[p]--;
            if (vtype[pidv] == V_PID)
                send_msg(vx[pidv], msg);
            else if (vtype[pidv] == V_ATOM) {
                /* registered name: only self
                 * names unsupported */
                seterr("badarg send");
            }
            start_return(p, msg);
        }
        return;
    }
    if (fkind[p][f] == F_CALL) {
        int idx, nxt, callnode;
        idx = fidx[p][f];
        if (idx < MAXARG) farg[p][f][idx] = presult[p];
        idx++;
        fidx[p][f] = idx;
        nxt = nnext[node];
        if (nxt >= 0) {
            fnode[p][f] = nxt;
            start_eval(p, nxt, env);
            return;
        }
        callnode = vx[fval2[p][f]];
        {
            int args[MAXARG], i;
            for (i = 0; i < idx && i < MAXARG; i++)
                args[i] = farg[p][f][i];
            pfp[p]--;
            if (na[callnode] >= 0) {
                apply_named(p, nc[callnode],
                            na[callnode], args, idx);
            } else {
                /* indirect: target expr still
                 * needs evaluation; evaluate it
                 * with args stashed in a frame */
                int f2, i2;
                f2 = push_frame(p, F_LISTOP, -1, env);
                if (f2 < 0) return;
                fidx[p][f2] = 99;
                fval2[p][f2] = mkint(idx);
                for (i2 = 0; i2 < idx; i2++)
                    farg[p][f2][i2] = args[i2];
                start_eval(p, nc[callnode], env);
            }
        }
        return;
    }
    if (fkind[p][f] == F_CASE) {
        int v;
        v = presult[p];
        pfp[p]--;
        begin_trial(p, nb[node], CK_CASE, env, v,
                    0, 0);
        return;
    }
    if (fkind[p][f] == F_GUARD) {
        int clause, kind, tf;
        clause = node;
        kind = fidx[p][f];
        pfp[p]--;
        tf = pfp[p] - 1;
        if (truthy(presult[p])) {
            /* matched: drop trial frame, push
             * body; for receive remove message */
            if (kind == CK_RECV) {
                int midx;
                midx = vx[fval2[p][tf]];
                remove_msg(p, midx);
                /* also drop F_RECV below trial */
                pfp[p] -= 2;
            } else {
                pfp[p]--;
            }
            f = push_frame(p, F_SEQ, nc[clause],
                           env);
            if (f >= 0)
                start_eval(p, nc[clause], env);
        } else {
            int nxt;
            nxt = nnext[clause];
            if (nxt < 0) {
                if (kind == CK_RECV) {
                    /* try next message */
                    int midx;
                    midx = vx[fval2[p][tf]] + 1;
                    pfp[p]--; /* trial */
                    /* F_RECV now on top; resume
                     * scanning from midx */
                    f = pfp[p] - 1;
                    fstate[p][f] = 2;
                    fidx[p][f] = midx;
                    start_return(p, mknil());
                } else {
                    pfp[p]--;
                    seterr("clause guard");
                    start_return(p, mknil());
                }
            } else {
                try_clause(p, nxt, kind);
            }
        }
        return;
    }
    if (fkind[p][f] == F_RECV) {
        /* state 0: timeout value arrived;
         * state 1: scan from 0;
         * state 2: scan from fidx */
        int clauses, start, i, cl;
        clauses = na[node];
        if (fstate[p][f] == 0) {
            int to;
            to = (vtype[presult[p]] == V_INT) ?
                 vx[presult[p]] : 0;
            fval2[p][f] = mkint(tick + to / 10 + 1);
            fstate[p][f] = 1;
            start = 0;
        } else if (fstate[p][f] == 2) {
            start = fidx[p][f];
            fstate[p][f] = 1;
        } else start = 0;
        if (clauses < 0) {
            /* receive after only */
            if (tick >= vx[fval2[p][f]]) {
                int body;
                body = nc[node];
                pfp[p]--;
                f = push_frame(p, F_SEQ, body, env);
                if (f >= 0) start_eval(p, body, env);
            } else {
                pstatus[p] = PS_WAIT;
            }
            return;
        }
        for (i = start; i < mboxn[p]; i++) {
            /* trial frame carries msg index in
             * fval2 via begin_trial arity slot */
            int r;
            r = begin_trial(p, clauses, CK_RECV,
                            env, mailbox[p][i],
                            0, i);
            if (err) { err = 0; errmsg = 0; }
            if (r == 1) {
                remove_msg(p, i);
                return;
            }
            if (r == 2) return; /* guard pending */
            /* no clause matched this message;
             * trial frame already popped */
        }
        /* no message matched */
        if (nb[node] >= 0 &&
            tick >= vx[fval2[p][f]]) {
            int body;
            body = nc[node];
            pfp[p]--;
            f = push_frame(p, F_SEQ, body, env);
            if (f >= 0) start_eval(p, body, env);
            return;
        }
        pstatus[p] = PS_WAIT;
        return;
    }
    if (fkind[p][f] == F_LISTOP) {
        listop_step(p, f);
        return;
    }
    if (fkind[p][f] == F_CLAUSE) {
        /* body seq finished above us?  Trial
         * frames are replaced by body, so this
         * is only reached on error paths. */
        pfp[p]--;
        return;
    }
    pfp[p]--;
}

