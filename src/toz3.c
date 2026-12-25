/* toz3.c - Tiny Oz evaluator + scheduler
 * (resident).  Continuation frames per thread;
 * a thread that needs a determined value from
 * an unbound dataflow variable suspends in
 * place (frame state untouched) and retries
 * when any binding wakes it.  Cooperative
 * scheduling, no preemption. */
#include "toz.h"

int tstatus[MAXTHREAD];
int tfp[MAXTHREAD], tmode[MAXTHREAD];
int tnode[MAXTHREAD], tenv[MAXTHREAD];
int tresult[MAXTHREAD], texc[MAXTHREAD];
int tsleep[MAXTHREAD], tick, cur;
char fkind[MAXTHREAD][MAXFRAME];
char fstate[MAXTHREAD][MAXFRAME];
int fnode[MAXTHREAD][MAXFRAME];
int fenv[MAXTHREAD][MAXFRAME];
int fval[MAXTHREAD][MAXFRAME];
int fval2[MAXTHREAD][MAXFRAME];
int fidx[MAXTHREAD][MAXFRAME];
int farg[MAXTHREAD][MAXFRAME][MAXARG];
int main_error, exc_out;

void wake_all(void)
{
    int i;
    for (i = 0; i < MAXTHREAD; i++)
        if (tstatus[i] == TS_WAIT)
            tstatus[i] = TS_RUN;
}
void gc_mark_roots(void)
{
    int p, f, i;
    for (p = 0; p < MAXTHREAD; p++) {
        if (tstatus[p] == TS_FREE) continue;
        gc_mark_env_ext(tenv[p]);
        gc_mark_val_ext(tresult[p]);
        gc_mark_val_ext(texc[p]);
        for (f = 0; f < tfp[p]; f++) {
            gc_mark_env_ext(fenv[p][f]);
            gc_mark_val_ext(fval[p][f]);
            gc_mark_val_ext(fval2[p][f]);
            if (fkind[p][f] == F_FOR) continue;
            for (i = 0; i < MAXARG; i++)
                gc_mark_val_ext(farg[p][f][i]);
        }
    }
}
int push_frame(int p, int kind, int node, int env)
{
    int f, i;
    if (tfp[p] >= MAXFRAME) {
        seterr("frame stack full");
        raise_exc(p, mkatom(atom_error));
        return -1;
    }
    f = tfp[p]++;
    fkind[p][f] = (char)kind;
    fstate[p][f] = 0;
    fnode[p][f] = node;
    fenv[p][f] = env;
    fval[p][f] = mknil();
    fval2[p][f] = mknil();
    fidx[p][f] = -1;
    for (i = 0; i < MAXARG; i++)
        farg[p][f][i] = mknil();
    return f;
}
void start_eval(int p, int node, int env)
{
    tmode[p] = 0;
    tnode[p] = node;
    tenv[p] = env;
}
void start_return(int p, int v)
{
    tmode[p] = 1;
    tresult[p] = v;
}
void suspend_thread(int p)
{
    if (tstatus[p] == TS_RUN)
        tstatus[p] = TS_WAIT;
}
void raise_exc(int p, int v)
{
    int f;
    texc[p] = v;
    for (f = tfp[p] - 1; f >= 0; f--) {
        if (fkind[p][f] == F_TRY) {
            int node, env, var, cenv, cell;
            node = fnode[p][f];
            env = fenv[p][f];
            tfp[p] = f;
            var = nb[node];
            cenv = env;
            if (var >= 0) {
                cell = mkvar();
                vx[cell] = v;
                cenv = env_extend(var, cell, env);
            }
            start_eval(p, nc[node], cenv);
            return;
        }
    }
    tfp[p] = 0;
    tstatus[p] = TS_DONE;
    main_error = 1;
    exc_out = v;
    if (!err) seterr("uncaught exception");
}
void raise_atom(int p, int atom)
{
    raise_exc(p, mkatom(atom));
}
int spawn_thread(int node, int env)
{
    int i;
    for (i = 0; i < MAXTHREAD; i++) {
        if (tstatus[i] == TS_FREE ||
            tstatus[i] == TS_DONE) {
            tstatus[i] = TS_RUN;
            tfp[i] = 0;
            tsleep[i] = 0;
            texc[i] = mknil();
            tresult[i] = mkunit();
            start_eval(i, node, env);
            return i;
        }
    }
    return -1;
}
void apply_value(int p, int funv, int *args,
                 int arity)
{
    int d, node, params, env, i, npar;
    d = deref(funv);
    if (vtype[d] == V_VAR) { suspend_thread(p); return; }
    if (vtype[d] == V_BUILTIN) {
        int out, r;
        r = builtin_call(p, vx[d], args, arity,
                         &out);
        if (r == 1) start_return(p, out);
        else if (r == 0) suspend_thread(p);
        else if (r == 2) listop_init(p, vx[d],
                                     args, arity);
        else if (r == 3) start_return(p, mkunit());
        return;
    }
    if (vtype[d] != V_FUN) {
        raise_atom(p, atom_error);
        return;
    }
    node = vx[d];
    params = na[node];
    npar = 0;
    {
        int t;
        for (t = params; t >= 0; t = nnext[t])
            npar++;
    }
    if (npar != arity) {
        seterr("arity mismatch");
        raise_atom(p, atom_error);
        return;
    }
    env = vy[d];
    erpush(env);
    i = 0;
    {
        int t;
        for (t = params; t >= 0; t = nnext[t]) {
            if (ntype[t] == N_VAR) {
                int cell;
                cell = mkvar();
                vx[cell] = args[i];
                env = env_extend(na[t], cell, env);
            }
            i++;
        }
    }
    erpop();
    start_eval(p, nb[node], env);
}
/* Evaluate one node (mode 0). */
static void step_thread(int p)
{
    int budget;
    budget = 4000;
    cur = p;
    while (budget-- > 0 &&
           tstatus[p] == TS_RUN) {
        if (tmode[p] == 0) {
            eval_node(p);
        } else {
            if (tfp[p] == 0) {
                tstatus[p] = TS_DONE;
                break;
            }
            frame_return(p);
        }
        if (main_error) break;
    }
}
int run_seq(int node, int env)
{
    int i, any, runnable, sleeping, waiting;
    for (i = 0; i < MAXTHREAD; i++)
        tstatus[i] = TS_FREE;
    main_error = 0;
    exc_out = mknil();
    tick = 0;
    spawn_thread(node, env);
    for (;;) {
        runnable = -1; sleeping = 0; waiting = 0;
        any = 0;
        for (i = 0; i < MAXTHREAD; i++) {
            if (tstatus[i] == TS_RUN) {
                any = 1;
                if (runnable < 0) runnable = i;
            } else if (tstatus[i] == TS_SLEEP) {
                any = 1; sleeping = 1;
            } else if (tstatus[i] == TS_WAIT) {
                any = 1; waiting = 1;
            }
        }
        if (!any) break;
        if (main_error) break;
        if (runnable >= 0) {
            step_thread(runnable);
            continue;
        }
        if (sleeping) {
            int next;
            next = 0;
            for (i = 0; i < MAXTHREAD; i++)
                if (tstatus[i] == TS_SLEEP &&
                    (next == 0 || tsleep[i] < next))
                    next = tsleep[i];
            tick = next;
            for (i = 0; i < MAXTHREAD; i++)
                if (tstatus[i] == TS_SLEEP &&
                    tsleep[i] <= tick)
                    tstatus[i] = TS_RUN;
            continue;
        }
        if (waiting) {
            seterr("deadlock: all threads "
                   "waiting for binding");
            main_error = 1;
            exc_out = mkatom(atom_failure);
            break;
        }
        break;
    }
    return main_error ? -1 : 0;
}
