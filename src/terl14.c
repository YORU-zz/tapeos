/* terl14.c - Tiny Erlang pattern match +
 * clause trial + apply (overlay). */
#include "terl.h"
/* pattern match: extend env, -2 on failure.
 * env_in is a root via caller frame; the new
 * env is rooted here during construction. */
int match_pat(int pat, int v, int env)
{
    int e, t, i, elems;
    if (pat < 0) return env;
    if (ntype[pat] == N_ANON) return env;
    if (ntype[pat] == N_VAR) {
        int old;
        old = env_lookup(env, na[pat]);
        if (old >= 0) {
            /* already bound in this clause env:
             * Erlang requires equality.  But a
             * fresh clause env has no bindings, so
             * this only fires for repeated vars
             * and match against outer scope when
             * env is the seq env (REPL/body).
             * Body match re-binding is allowed
             * in the shell but not in Erlang;
             * we shadow instead for seq use:
             * handled by caller flag below. */
            (void)old;
        }
        return env_extend(na[pat], v, env);
    }
    if (ntype[pat] == N_ALIAS) {
        e = match_pat(nb[pat], v, env);
        if (e == -2) return -2;
        erpush(e);
        e = env_extend(na[pat], v, e);
        erpop();
        return e;
    }
    if (ntype[pat] == N_INT) {
        if (vtype[v] == V_INT && vx[v] == na[pat])
            return env;
        return -2;
    }
    if (ntype[pat] == N_UNOP && na[pat] == OP_NEG) {
        if (vtype[v] == V_INT &&
            ntype[nb[pat]] == N_INT &&
            vx[v] == -na[nb[pat]]) return env;
        return -2;
    }
    if (ntype[pat] == N_ATOM) {
        if (vtype[v] == V_ATOM && vx[v] == na[pat])
            return env;
        return -2;
    }
    if (ntype[pat] == N_NIL) {
        if (vtype[v] == V_NIL) return env;
        return -2;
    }
    if (ntype[pat] == N_STR) {
        int s;
        rpush(v);
        s = mkstrval(na[pat]);
        rpop();
        return val_eq(s, v) ? env : -2;
    }
    if (ntype[pat] == N_CONS) {
        if (vtype[v] != V_CONS) return -2;
        e = match_pat(na[pat], vx[v], env);
        if (e == -2) return -2;
        erpush(e);
        e = match_pat(nb[pat], vy[v], e);
        erpop();
        return e;
    }
    if (ntype[pat] == N_TUPLE) {
        if (vtype[v] != V_TUPLE) return -2;
        elems = na[pat];
        i = 0;
        t = elems;
        while (t >= 0) { i++; t = nnext[t]; }
        if (i != vy[v]) return -2;
        e = env;
        t = vx[v];
        elems = na[pat];
        while (elems >= 0) {
            erpush(e);
            e = match_pat(elems, vx[t], e);
            erpop();
            if (e == -2) return -2;
            elems = nnext[elems];
            t = vy[t];
        }
        return e;
    }
    return -2;
}
/* Repeated variable in one pattern must match
 * equal values: match_pat shadows, so verify
 * afterwards by checking duplicate bindings
 * in the newly added env segment. */
int check_dups(int env, int base)
{
    int e, f;
    e = env;
    while (e >= 0 && e != base) {
        f = envnext[e];
        while (f >= 0 && f != base) {
            if (envvar[e] == envvar[f] &&
                !val_eq(envval[e], envval[f]))
                return 0;
            f = envnext[f];
        }
        e = envnext[e];
    }
    return 1;
}
int match_args(int pats, int *args,
                      int arity, int env)
{
    int e, i, p;
    e = env;
    p = pats;
    for (i = 0; i < arity; i++) {
        if (p < 0) return -2;
        erpush(e);
        e = match_pat(p, args[i], e);
        erpop();
        if (e == -2) return -2;
        p = nnext[p];
    }
    if (p >= 0) return -2;
    if (!check_dups(e, env)) return -2;
    return e;
}
/* Try clauses for a call/case/if/receive.
 * Returns 1 if a body seq was pushed, 0 if no
 * clause matched, 2 if a guard frame was pushed
 * (continuation in that frame).  For CK_CALL,
 * args are in the top F_CLAUSE frame; for
 * CK_CASE/CK_RECV the value is fval of the
 * frame below the guard frame to be pushed;
 * caller sets up trial state. */
int try_clause(int p, int clause,
                      int kind);
void apply_value(int p, int funv,
                        int *args, int arity);
void apply_named(int p, int mod, int atom,
                        int *args, int arity);

int clause_arity(int clause)
{
    int n, p;
    n = 0; p = na[clause];
    while (p >= 0) { n++; p = nnext[p]; }
    return n;
}
/* Begin clause trial.  The trial state lives
 * in a fresh F_CLAUSE frame: fnode = current
 * clause, fidx = kind, fval = scrutinee/msg,
 * farg = call args, fval2 = arity or msg idx,
 * fenv = base env. */
int begin_trial(int p, int clauses,
                       int kind, int base_env,
                       int value, int *args,
                       int arity)
{
    int f, i;
    f = push_frame(p, F_CLAUSE, clauses, base_env);
    if (f < 0) return 0;
    fidx[p][f] = kind;
    fval[p][f] = value;
    fval2[p][f] = mkint(arity);
    if (args) {
        for (i = 0; i < arity && i < MAXARG; i++)
            farg[p][f][i] = args[i];
    }
    return try_clause(p, clauses, kind);
}
int try_clause(int p, int clause, int kind)
{
    int f, env, e;
    f = pfp[p] - 1;
    while (clause >= 0) {
        fnode[p][f] = clause;
        env = fenv[p][f];
        if (kind == CK_CALL) {
            int arity;
            arity = vx[fval2[p][f]];
            if (clause_arity(clause) != arity) {
                clause = nnext[clause];
                continue;
            }
            e = match_args(na[clause],
                           &farg[p][f][0],
                           arity, env);
        } else if (kind == CK_IF) {
            e = env;
        } else {
            /* case / receive: one pattern */
            e = match_pat(na[clause], fval[p][f],
                          env);
            if (e != -2 && !check_dups(e, env))
                e = -2;
        }
        if (e == -2) {
            clause = nnext[clause];
            continue;
        }
        if (nb[clause] >= 0) {
            int g;
            g = push_frame(p, F_GUARD, clause, e);
            if (g < 0) return 0;
            fidx[p][g] = kind;
            start_eval(p, nb[clause], e);
            return 2;
        }
        /* matched: replace trial frame with body;
         * receive also drops its F_RECV frame */
        pfp[p]--;
        if (kind == CK_RECV) pfp[p]--;
        f = push_frame(p, F_SEQ, nc[clause], e);
        if (f < 0) return 0;
        start_eval(p, nc[clause], e);
        return 1;
    }
    /* no clause */
    pfp[p]--;
    if (kind == CK_CALL)
        seterr("function clause");
    else if (kind == CK_IF)
        seterr("if clause");
    else if (kind == CK_CASE)
        seterr("case clause");
    return 0;
}
void apply_named(int p, int mod, int atom,
                        int *args, int arity)
{
    int fi, out, special, i;
    int argcopy[MAXARG];
    for (i = 0; i < arity; i++) argcopy[i] = args[i];
    if (mod < 0) {
        fi = find_func(atom, arity);
        if (fi >= 0) {
            begin_trial(p, funcclauses[fi],
                        CK_CALL, -1, mknil(),
                        argcopy, arity);
            return;
        }
    }
    special = 0;
    out = mknil();
    if (bif_call(mod, atom, arity, argcopy,
                 &out, &special)) {
        if (special == 1) {
            /* lists:map/filter/foreach/foldl:
             * out holds the LISTOP frame info
             * encoded by bif_call via globals;
             * see terl4 listop_start */
            int f;
            f = push_frame(p, F_LISTOP, -1, -1);
            if (f < 0) return;
            fidx[p][f] = listop_op;
            farg[p][f][0] = listop_fun;
            fval[p][f] = listop_list;
            fval2[p][f] = listop_acc;
            fstate[p][f] = 0;
            /* kick: return nil to listop frame */
            start_return(p, mknil());
            return;
        }
        if (special == 2) {
            /* apply(Fun, Args) */
            int a2[MAXARG], n, v;
            v = argcopy[1];
            n = 0;
            while (vtype[v] == V_CONS && n < MAXARG) {
                a2[n++] = vx[v];
                v = vy[v];
            }
            apply_value(p, argcopy[0], a2, n);
            return;
        }
        start_return(p, out);
        return;
    }
    seterr("undef function");
}
void apply_value(int p, int funv,
                        int *args, int arity)
{
    if (vtype[funv] != V_FUN) {
        seterr("bad fun");
        return;
    }
    begin_trial(p, vx[funv], CK_CALL, vy[funv],
                mknil(), args, arity);
}
