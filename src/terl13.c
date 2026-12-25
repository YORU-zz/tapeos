/* terl13.c - Tiny Erlang scheduler. */
#include "terl.h"
static int any_runnable(void)
{
    int i;
    for (i = 0; i < MAXPROC; i++)
        if (pstatus[i] == PS_RUN) return 1;
    return 0;
}
static int any_waiting(void)
{
    int i;
    for (i = 0; i < MAXPROC; i++)
        if (pstatus[i] == PS_WAIT) return 1;
    return 0;
}
static int wake_timeouts(void)
{
    int i, woke, has_timeout;
    woke = 0; has_timeout = 0;
    for (i = 0; i < MAXPROC; i++) {
        int f;
        if (pstatus[i] != PS_WAIT) continue;
        f = pfp[i] - 1;
        if (f >= 0 && fkind[i][f] == F_RECV &&
            nb[fnode[i][f]] >= 0) {
            has_timeout = 1;
            if (tick >= vx[fval2[i][f]]) {
                pstatus[i] = PS_RUN;
                woke = 1;
            }
        }
    }
    return woke ? 1 : (has_timeout ? 2 : 0);
}
static int schedule(void)
{
    int rounds;
    rounds = 0;
    while (!main_done && !quit_flag) {
        int p, ran;
        ran = 0;
        tick++;
        for (p = 0; p < MAXPROC; p++) {
            int fuel;
            if (pstatus[p] != PS_RUN) continue;
            ran = 1;
            fuel = 40;
            while (fuel-- > 0 &&
                   pstatus[p] == PS_RUN &&
                   !main_done && !err) {
                step(p);
                if (pfp[p] == 0 &&
                    pmode[p] == 1 &&
                    pstatus[p] == PS_RUN) {
                    pstatus[p] = PS_DONE;
                    if (p == 0) main_done = 1;
                }
            }
            if (err) {
                if (p == 0) return -1;
                /* spawned process crashed: links
                 * get the exit signal, VM lives */
                err = 0; errmsg = 0;
                kill_proc(p, mkatom(atom_error), 0);
            }
            if (main_done) break;
        }
        if (main_done) break;
        if (!ran) {
            int w;
            if (!any_waiting()) break;
            w = wake_timeouts();
            if (w == 0) {
                seterr("deadlock: all processes "
                       "waiting in receive");
                return -1;
            }
            if (w == 2) tick += 10;
        }
        if (++rounds > 200000) {
            seterr("scheduler limit");
            return -1;
        }
    }
    return err ? -1 : 0;
}
int run_program(int entry_atom, int entry_arity,
                int args_val)
{
    int i, args[1];
    for (i = 0; i < MAXPROC; i++) {
        pstatus[i] = PS_FREE;
        pfp[i] = 0;
        mboxn[i] = 0;
        plink[i] = 0;
        presult[i] = mknil();
        pexit[i] = mknil();
    }
    tick = 0;
    main_done = 0;
    pstatus[0] = PS_RUN;
    cur = 0;
    args[0] = args_val;
    apply_named(0, -1, entry_atom, args,
                entry_arity);
    if (err) return -1;
    return schedule();
}
int eval_repl(int node)
{
    int f;
    main_done = 0;
    pstatus[0] = PS_RUN;
    pfp[0] = 0;
    cur = 0;
    f = push_frame(0, F_SEQ, node, repl_env);
    if (f < 0) return -1;
    start_eval(0, node, repl_env);
    if (schedule() != 0) return -1;
    print_val(presult[0], 0);
    out_s("\r\n");
    return 0;
}
int term_cmp_pub(int a, int b)
{ return term_cmp(a, b); }
int list_append_pub(int a, int b)
{ return list_append(a, b); }
void link_procs(int a, int b)
{
    if (a < 0 || b < 0 || a >= MAXPROC ||
        b >= MAXPROC) return;
    plink[a] |= (1 << b);
    plink[b] |= (1 << a);
}
void unlink_procs(int a, int b)
{
    if (a < 0 || b < 0 || a >= MAXPROC ||
        b >= MAXPROC) return;
    plink[a] &= ~(1 << b);
    plink[b] &= ~(1 << a);
}
int spawn_named(int mod, int fun, int args, int link)
{
    int i, arity, argv_[MAXARG], v, save;
    arity = 0;
    v = args;
    while (vtype[v] == V_CONS && arity < MAXARG) {
        argv_[arity++] = vx[v];
        v = vy[v];
    }
    for (i = 0; i < MAXPROC; i++) {
        if (pstatus[i] == PS_FREE ||
            pstatus[i] == PS_DONE) {
            pstatus[i] = PS_RUN;
            pfp[i] = 0;
            mboxn[i] = 0;
            plink[i] = 0;
            pexit[i] = mkatom(atom_normal);
            presult[i] = mknil();
            save = cur;
            cur = i;
            if (find_func(fun, arity) >= 0)
                apply_named(i, -1, fun, argv_, arity);
            else
                apply_named(i, mod, fun, argv_, arity);
            cur = save;
            if (link) link_procs(cur, i);
            return i;
        }
    }
    seterr("too many processes");
    return -1;
}
