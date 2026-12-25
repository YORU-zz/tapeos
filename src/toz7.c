/* toz7.c - Tiny Oz pattern matching and
 * list operations with user functions
 * (overlay).  Matching a case clause against
 * a value that is not determined enough
 * suspends the thread: the clause is retried
 * from scratch after the next binding. */
#include "toz.h"
#define B_MAP 5
#define B_FOLDL 6
#define B_FILTER 7

static int match_pat(int pat, int val, int env,
                     int benv);
/* Collect pattern variables into benv (fresh
 * dataflow cells), once per clause trial. */
static int collect_vars(int pat, int benv, int base)
{
    int t;
    if (pat < 0) return benv;
    if (ntype[pat] == N_VAR) {
        int e, found;
        found = 0;
        for (e = benv; e >= 0 && e != base;
             e = envnext[e])
            if (envvar[e] == na[pat]) found = 1;
        if (!found) {
            int cell;
            cell = mkvar();
            benv = env_extend(na[pat], cell, benv);
        }
        return benv;
    }
    if (ntype[pat] == N_CONS) {
        benv = collect_vars(na[pat], benv, base);
        benv = collect_vars(nb[pat], benv, base);
        return benv;
    }
    if (ntype[pat] == N_LIST) {
        for (t = na[pat]; t >= 0; t = nnext[t])
            benv = collect_vars(t, benv, base);
        if (nb[pat] >= 0)
            benv = collect_vars(nb[pat], benv, base);
        return benv;
    }
    if (ntype[pat] == N_REC) {
        for (t = nb[pat]; t >= 0; t = nnext[t])
            benv = collect_vars(nb[t], benv, base);
        return benv;
    }
    return benv;
}
/* 1 match, 0 no match, -1 suspend */
static int match_pat(int pat, int val, int env,
                     int benv)
{
    int d, t, r;
    if (ntype[pat] == N_ANON) return 1;
    if (ntype[pat] == N_VAR) {
        int cell;
        cell = env_lookup(benv, na[pat]);
        return unify(cell, val) ? 1 : 0;
    }
    if (ntype[pat] == N_PIN) {
        int cell;
        cell = env_lookup(env, na[pat]);
        if (cell < 0) return 0;
        if (!is_det(cell) || !is_det(val))
            return -1;
        return val_eq_det(cell, val) ? 1 : 0;
    }
    d = deref(val);
    if (vtype[d] == V_VAR) return -1;
    if (ntype[pat] == N_INT)
        return vtype[d] == V_INT &&
               vx[d] == na[pat];
    if (ntype[pat] == N_ATOM)
        return vtype[d] == V_ATOM &&
               vx[d] == na[pat];
    if (ntype[pat] == N_NIL)
        return vtype[d] == V_NIL;
    if (ntype[pat] == N_STR) {
        int s;
        s = mkstrval(na[pat]);
        return val_eq_det(s, d);
    }
    if (ntype[pat] == N_CONS) {
        if (vtype[d] != V_CONS) return 0;
        r = match_pat(na[pat], vx[d], env, benv);
        if (r != 1) return r;
        return match_pat(nb[pat], vy[d], env,
                         benv);
    }
    if (ntype[pat] == N_LIST) {
        int cur;
        cur = d;
        for (t = na[pat]; t >= 0; t = nnext[t]) {
            if (vtype[cur] == V_VAR) return -1;
            if (vtype[cur] != V_CONS) return 0;
            r = match_pat(t, vx[cur], env, benv);
            if (r != 1) return r;
            cur = deref(vy[cur]);
        }
        if (nb[pat] >= 0)
            return match_pat(nb[pat], cur, env,
                             benv);
        if (vtype[cur] == V_VAR) return -1;
        return vtype[cur] == V_NIL;
    }
    if (ntype[pat] == N_REC) {
        int nf, vf;
        if (vtype[d] != V_REC) return 0;
        if (vy[d] != na[pat]) return 0;
        nf = 0;
        for (t = nb[pat]; t >= 0; t = nnext[t]) nf++;
        vf = 0;
        t = vx[d];
        while (vtype[t] == V_CONS) {
            vf++;
            t = vy[t];
        }
        if (nf != vf) return 0;
        for (t = nb[pat]; t >= 0; t = nnext[t]) {
            int fv;
            fv = rec_field(d, na[t], nc[t]);
            if (fv < 0) return 0;
            r = match_pat(nb[t], fv, env, benv);
            if (r != 1) return r;
        }
        return 1;
    }
    return 0;
}
int match_case(int node, int val, int env,
               int *clause_out, int *env_out)
{
    int cl, benv, r;
    for (cl = nb[node]; cl >= 0; cl = nnext[cl]) {
        if (na[cl] < 0) {
            *clause_out = cl;
            *env_out = env;
            return 1;
        }
        benv = collect_vars(na[cl], env, env);
        erpush(benv);
        r = match_pat(na[cl], val, env, benv);
        erpop();
        if (r == 1) {
            *clause_out = cl;
            *env_out = benv;
            return 1;
        }
        if (r < 0) return -1;
    }
    return 0;
}
/* Map / Filter / FoldL frame.
 * fidx = builtin id, fval = remaining list,
 * fval2 = accumulator (reversed result list
 * for Map/Filter, fold value for FoldL),
 * farg[0] = function, farg[1] = element,
 * farg[2] = suspension sentinel. */
void listop_init(int p, int id, int *args,
                 int arity)
{
    int f;
    f = push_frame(p, F_LISTOP, -1, global_env);
    if (f < 0) return;
    fidx[p][f] = id;
    fval[p][f] = args[0];
    farg[p][f][0] = args[1];
    if (id == B_FOLDL) fval2[p][f] = args[2];
    else fval2[p][f] = mknil();
    fstate[p][f] = 0;
    start_return(p, mkunit());
}
void listop_step(int p, int f)
{
    int id, d, args[2];
    id = fidx[p][f];
    if (fstate[p][f] == 1) {
        if (tresult[p] == farg[p][f][2]) {
            /* function suspended before returning;
             * apply it again */
            goto apply_elem;
        }
        if (id == B_MAP) {
            fval2[p][f] = mkcons(tresult[p],
                                  fval2[p][f]);
        } else if (id == B_FILTER) {
            if (truthy(tresult[p]))
                fval2[p][f] =
                    mkcons(farg[p][f][1],
                           fval2[p][f]);
        } else {
            fval2[p][f] = tresult[p];
        }
        fstate[p][f] = 0;
    }
    d = deref(fval[p][f]);
    if (vtype[d] == V_VAR) {
        tstatus[p] = TS_WAIT;
        return;
    }
    if (vtype[d] == V_NIL) {
        int acc, rev, t;
        if (id == B_FOLDL) {
            acc = fval2[p][f];
            tfp[p]--;
            start_return(p, acc);
            return;
        }
        rev = mknil();
        t = fval2[p][f];
        rpush(rev);
        while (vtype[t] == V_CONS) {
            rev = mkcons(vx[t], rev);
            rootstk_update(rev);
            t = vy[t];
        }
        rpop();
        tfp[p]--;
        start_return(p, rev);
        return;
    }
    if (vtype[d] != V_CONS) {
        raise_exc(p, mkatom(atom_error));
        return;
    }
    farg[p][f][1] = vx[d];
    fval[p][f] = vy[d];
    fstate[p][f] = 1;
apply_elem:
    farg[p][f][2] = mkvar();
    tresult[p] = farg[p][f][2];
    if (id == B_FOLDL) {
        args[0] = fval2[p][f];
        args[1] = farg[p][f][1];
        apply_value(p, farg[p][f][0], args, 2);
    } else {
        args[0] = farg[p][f][1];
        apply_value(p, farg[p][f][0], args, 1);
    }
}
