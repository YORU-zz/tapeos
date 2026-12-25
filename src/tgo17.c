/* tgo17.c - Tiny Go channel rendezvous. */
#include "tgo.h"
/* try to complete a send; stack top: chan val.
 * Returns 1 done (popped), 0 would block. */
int try_send(int cht, int chv, int vt, int vv, int pop)
{
    int t;
    if (cht != VT_CHAN) { seterr("send on non-channel"); return 1; }
    if (ch_closed[chv]) {
        seterr("panic: send on closed channel");
        return 1;
    }
    /* waiting receiver? */
    for (t = 0; t < MAXTASK; t++) {
        if (t != cur_task && task_state[t] == TS_BLOCK &&
            (task_wait[t] == 2 || task_wait[t] == 3 ||
             task_wait[t] == 4) && task_waitch[t] == chv) {
            int save, w;
            w = task_wait[t];
            save = cur_task;
            cur_task = t;
            if (w == 4) {
                /* range stack: iter idx ->
                 * val idx ok nextidx */
                int idx;
                idx = stk_v[t][task_sp[t] - 1];
                task_sp[t] -= 2;
                push(vt, vv);
                push(VT_INT, idx);
                push(VT_BOOL, 1);
                push(VT_INT, idx + 1);
            } else {
                int a, b;
                popv(&a, &b); /* chan */
                push(vt, vv);
                if (w == 3) push(VT_BOOL, 1);
            }
            fr_pc[t][task_nfr[t] - 1]++;
            task_state[t] = TS_RUN;
            task_wait[t] = 0;
            cur_task = save;
            if (pop) { int a, b; popv(&a, &b); popv(&a, &b); }
            return 1;
        }
    }
    if (ch_len[chv] < ch_cap[chv]) {
        int idx;
        idx = (ch_head[chv] + ch_len[chv]) % CHANCAP;
        ch_t[chv][idx] = vt;
        ch_v[chv][idx] = vv;
        ch_len[chv]++;
        if (pop) { int a, b; popv(&a, &b); popv(&a, &b); }
        return 1;
    }
    return 0;
}
/* try recv; chan on stack top.  okform pushes
 * val,ok.  Returns 1 done, 0 would block. */
int try_recv(int cht, int chv, int okform)
{
    int t, a, b;
    if (cht != VT_CHAN) { seterr("recv on non-channel"); return 1; }
    if (ch_len[chv] > 0) {
        int idx, vt, vv;
        idx = ch_head[chv];
        vt = ch_t[chv][idx];
        vv = ch_v[chv][idx];
        ch_head[chv] = (ch_head[chv] + 1) % CHANCAP;
        ch_len[chv]--;
        popv(&a, &b);
        push(vt, vv);
        if (okform) push(VT_BOOL, 1);
        return 1;
    }
    /* waiting sender? */
    for (t = 0; t < MAXTASK; t++) {
        if (t != cur_task && task_state[t] == TS_BLOCK &&
            task_wait[t] == 1 && task_waitch[t] == chv) {
            int save, sp, vt, vv;
            sp = task_sp[t];
            vt = stk_t[t][sp - 1];
            vv = stk_v[t][sp - 1];
            task_sp[t] = sp - 2;
            fr_pc[t][task_nfr[t] - 1]++;
            task_state[t] = TS_RUN;
            task_wait[t] = 0;
            save = cur_task;
            popv(&a, &b);
            push(vt, vv);
            if (okform) push(VT_BOOL, 1);
            cur_task = save;
            return 1;
        }
    }
    if (ch_closed[chv]) {
        popv(&a, &b);
        push(VT_INT, 0);
        if (okform) push(VT_BOOL, 0);
        return 1;
    }
    return 0;
}

