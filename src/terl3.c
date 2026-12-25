/* terl3.c - Tiny Erlang evaluator: explicit
 * continuation frames per process, cooperative
 * round-robin scheduler, selective receive,
 * links.  A process blocks only in receive;
 * everything else runs in fuel slices. */
#include "terl.h"

int pstatus[MAXPROC];
/* parser + listop state: resident, overlay
 * reloads must not lose it */
int funcatom[MAXFUNC], funcarity[MAXFUNC];
int funcclauses[MAXFUNC], nfunc;
char *lx_sp;
int lx_tok, lx_tokval, lx_tokline, lx_line;
char lx_tokbuf[64];
int lx_toksym, lx_anon;
int listop_op, listop_fun, listop_list, listop_acc;
int main_done;
int pfp[MAXPROC];
int pmode[MAXPROC]; /* 0 eval, 1 return */
int pnode[MAXPROC], penv[MAXPROC];
int presult[MAXPROC];
int plink[MAXPROC];
int pexit[MAXPROC];
int mailbox[MAXPROC][MAXMSG];
int mboxn[MAXPROC];
int tick;
int cur;
char fkind[MAXPROC][MAXFRAME];
char fstate[MAXPROC][MAXFRAME];
int fnode[MAXPROC][MAXFRAME];
int fenv[MAXPROC][MAXFRAME];
int fval[MAXPROC][MAXFRAME];
int fval2[MAXPROC][MAXFRAME];
int fidx[MAXPROC][MAXFRAME];
int farg[MAXPROC][MAXFRAME][MAXARG];

int binop_eval(int op, int a, int b);
void listop_step(int p, int f);
void rootstk_update(int v);
int cur_pid(void) { return cur; }
int proc_alive(int pid)
{
    return pid >= 0 && pid < MAXPROC &&
           (pstatus[pid] == PS_RUN ||
            pstatus[pid] == PS_WAIT);
}
void gc_mark_roots(void)
{
    int p, f, i;
    for (p = 0; p < MAXPROC; p++) {
        if (pstatus[p] == PS_FREE) continue;
        gc_mark_val_ext(presult[p]);
        gc_mark_val_ext(pexit[p]);
        gc_mark_env_ext(penv[p]);
        for (i = 0; i < mboxn[p]; i++)
            gc_mark_val_ext(mailbox[p][i]);
        for (f = 0; f < pfp[p]; f++) {
            gc_mark_env_ext(fenv[p][f]);
            gc_mark_val_ext(fval[p][f]);
            gc_mark_val_ext(fval2[p][f]);
            for (i = 0; i < MAXARG; i++)
                gc_mark_val_ext(farg[p][f][i]);
        }
    }
}
int push_frame(int p, int kind, int node,
                      int env)
{
    int f, i;
    if (pfp[p] >= MAXFRAME) {
        seterr("stack overflow");
        return -1;
    }
    f = pfp[p]++;
    fkind[p][f] = (char)kind;
    fstate[p][f] = 0;
    fnode[p][f] = node;
    fenv[p][f] = env;
    fval[p][f] = mknil();
    fval2[p][f] = mknil();
    fidx[p][f] = 0;
    for (i = 0; i < MAXARG; i++)
        farg[p][f][i] = mknil();
    return f;
}
void start_eval(int p, int node, int env)
{
    pmode[p] = 0;
    pnode[p] = node;
    penv[p] = env;
}
void start_return(int p, int v)
{
    pmode[p] = 1;
    presult[p] = v;
}
int spawn_proc(int clauses, int env)
{
    int i;
    for (i = 0; i < MAXPROC; i++) {
        if (pstatus[i] == PS_FREE ||
            pstatus[i] == PS_DONE) {
            pstatus[i] = PS_RUN;
            pfp[i] = 0;
            mboxn[i] = 0;
            plink[i] = 0;
            pexit[i] = mkatom(atom_normal);
            presult[i] = mknil();
            /* body is a synthetic clause list:
             * apply with 0 args */
            {
                int save;
                save = cur;
                cur = i;
                begin_trial(i, clauses, CK_CALL,
                            env, mknil(), 0, 0);
                cur = save;
            }
            return i;
        }
    }
    seterr("too many processes");
    return -1;
}
int send_msg(int pid, int msg)
{
    if (!proc_alive(pid)) return 0;
    if (mboxn[pid] >= MAXMSG) {
        seterr("mailbox full");
        return 0;
    }
    mailbox[pid][mboxn[pid]++] = msg;
    if (pstatus[pid] == PS_WAIT)
        pstatus[pid] = PS_RUN;
    return 1;
}
void remove_msg(int p, int idx)
{
    int i;
    for (i = idx; i + 1 < mboxn[p]; i++)
        mailbox[p][i] = mailbox[p][i + 1];
    if (mboxn[p] > 0) mboxn[p]--;
}
void kill_proc(int pid, int reason, int linked_only)
{
    int i;
    if (!proc_alive(pid)) return;
    if (linked_only &&
        vtype[reason] == V_ATOM &&
        vx[reason] == atom_normal) return;
    pstatus[pid] = PS_DONE;
    pexit[pid] = reason;
    if (pid == 0) main_done = 1;
    for (i = 0; i < MAXPROC; i++) {
        if (i != pid && proc_alive(i) &&
            (plink[pid] & (1 << i))) {
            plink[pid] &= ~(1 << i);
            plink[i] &= ~(1 << pid);
            kill_proc(i, reason, 1);
        }
    }
}
/* one micro-step of process p */

/* Resident on purpose: these take string
 * literals from overlay callers; if they lived
 * in an overlay, loading that overlay would
 * overwrite the caller's literal in the seat
 * before it is read (same trap as TGO). */
int is_atom_kw(char *s)
{
    return lx_tok == T_ATOM &&
           s_eq(atomname[lx_tokval], s);
}
int accept_sym(int s)
{
    if (lx_tok == T_SYM && lx_toksym == s) {
        lex_next(); return 1;
    }
    return 0;
}
void expect_sym(int s, char *m)
{
    if (!accept_sym(s)) {
        errline = lx_tokline;
        seterr(m);
    }
}
int atom_is(int a, char *s)
{ return a >= 0 && s_eq(atomname[a], s); }
