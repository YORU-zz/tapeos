/* tgo19.c - Tiny Go scheduler. */
#include "tgo.h"
int vm_run_task(int t, int budget);
int run_vm(void)
{
    int i, rounds;
    for (i = 0; i < MAXGLOB; i++) {
        glob_t[i] = VT_NIL;
        glob_v[i] = 0;
    }
    for (i = 0; i < MAXTASK; i++) task_state[i] = TS_FREE;
    for (i = 0; i < MAXSLICE; i++) sl_used[i] = 0;
    for (i = 0; i < MAXCHAN; i++) ch_used[i] = 0;
    for (i = 0; i < 16; i++) cl_used[i] = 0;
    nsl = 0; nch = 0;
    halted = 0; exit_code = 0;
    err = 0;
    /* task 0: entry pseudo-frame */
    task_state[0] = TS_RUN;
    task_wait[0] = 0;
    task_nfr[0] = 1;
    task_sp[0] = 0;
    fr_func[0][0] = -1;
    fr_pc[0][0] = entrypc;
    fr_discard[0][0] = 0;
    fr_cl[0][0] = -1;
    def_n[0][0] = 0;
    for (i = 0; i < MAXLOC; i++) {
        loc_t[0][0][i] = VT_NIL;
        loc_v[0][0][i] = 0;
    }
    rounds = 0;
    while (!halted && !err) {
        int any_run, any_block;
        any_run = 0; any_block = 0;
        for (i = 0; i < MAXTASK; i++) {
            if (halted || err) break;
            if (task_state[i] == TS_RUN) {
                any_run = 1;
                vm_run_task(i, 100);
            } else if (task_state[i] == TS_BLOCK) {
                /* retry: channel state may allow
                 * progress (e.g. after close) */
                task_state[i] = TS_RUN;
                task_wait[i] = 0;
                vm_run_task(i, 1);
                if (task_state[i] == TS_BLOCK)
                    any_block = 1;
                else any_run = 1;
            }
        }
        if (!any_run && any_block && !halted && !err) {
            seterr("fatal error: all goroutines are asleep - deadlock!");
            break;
        }
        if (!any_run && !any_block) break;
        if (++rounds > 50000) {
            seterr("step limit exceeded");
            break;
        }
    }
    if (err) return -1;
    if (exit_code != 0) {
        seterr("exit status nonzero");
        return -1;
    }
    return 0;
}
