/* tgo16.c - Tiny Go VM channels. */
#include "tgo.h"
int exec_chan(int op, int arg, int t, int fr)
{
    int at, av, bt, bv;
    switch (op) {
        case OP_MKCHAN:
            popv(&at, &av);
            push(VT_CHAN, new_chan(av));
            fr_pc[t][fr]++; break;
        case OP_SEND: {
            int cht, chv, vt, vv;
            vt = stk_t[t][task_sp[t] - 1];
            vv = stk_v[t][task_sp[t] - 1];
            cht = stk_t[t][task_sp[t] - 2];
            chv = stk_v[t][task_sp[t] - 2];
            if (try_send(cht, chv, vt, vv, 1)) {
                fr_pc[t][fr]++;
            } else {
                task_state[t] = TS_BLOCK;
                task_wait[t] = 1;
                task_waitch[t] = chv;
                return 2;
            }
            break;
        }
        case OP_RECV: case OP_RECVOK: {
            int cht, chv;
            cht = stk_t[t][task_sp[t] - 1];
            chv = stk_v[t][task_sp[t] - 1];
            if (try_recv(cht, chv, op == OP_RECVOK)) {
                fr_pc[t][fr]++;
            } else {
                task_state[t] = TS_BLOCK;
                task_wait[t] = op == OP_RECVOK ? 3 : 2;
                task_waitch[t] = chv;
                return 2;
            }
            break;
        }
        case OP_TRYRECV: {
            int cht, chv;
            cht = stk_t[t][task_sp[t] - 1];
            chv = stk_v[t][task_sp[t] - 1];
            if (try_recv(cht, chv, 1)) push(VT_BOOL, 1);
            else {
                popv(&at, &av);
                push(VT_INT, 0);
                push(VT_BOOL, 0);
                push(VT_BOOL, 0);
            }
            fr_pc[t][fr]++; break;
        }
        case OP_TRYSEND: {
            int cht, chv, vt, vv;
            vt = stk_t[t][task_sp[t] - 1];
            vv = stk_v[t][task_sp[t] - 1];
            cht = stk_t[t][task_sp[t] - 2];
            chv = stk_v[t][task_sp[t] - 2];
            if (try_send(cht, chv, vt, vv, 1))
                push(VT_BOOL, 1);
            else {
                popv(&at, &av); popv(&at, &av);
                push(VT_BOOL, 0);
            }
            fr_pc[t][fr]++; break;
        }
        case OP_CLOSE:
            popv(&at, &av);
            if (at == VT_CHAN) {
                int i;
                if (ch_closed[av])
                    seterr("panic: close of closed channel");
                ch_closed[av] = 1;
                for (i = 0; i < MAXTASK; i++)
                    if (task_state[i] == TS_BLOCK &&
                        task_waitch[i] == av) {
                        task_state[i] = TS_RUN;
                        task_wait[i] = 0;
                    }
            } else seterr("close of non-channel");
            fr_pc[t][fr]++; break;
        case OP_RANGENEXT: {
            int idx, it_t, it_v;
            idx = stk_v[t][task_sp[t] - 1];
            it_t = stk_t[t][task_sp[t] - 2];
            it_v = stk_v[t][task_sp[t] - 2];
            if (it_t == VT_CHAN) {
                /* convert stack to chan for try_recv */
                popv(&at, &av); /* idx */
                if (try_recv(it_t, it_v, 1)) {
                    /* stack: val ok */
                    popv(&bt, &bv); /* ok */
                    popv(&at, &av); /* val */
                    push(at, av);
                    push(VT_INT, idx);
                    push(VT_BOOL, bv);
                    push(VT_INT, idx + 1);
                    fr_pc[t][fr]++;
                } else {
                    push(VT_INT, idx); /* restore */
                    task_state[t] = TS_BLOCK;
                    task_wait[t] = 2;
                    task_waitch[t] = it_v;
                    /* receiver wakeup pushes val and
                     * advances pc: that would corrupt
                     * range stack.  Mark wait=4 so
                     * try_send completes range form. */
                    task_wait[t] = 4;
                    return 2;
                }
            } else {
                popv(&at, &av); popv(&at, &av);
                if (it_t == VT_SLICE && idx < sl_len[it_v]) {
                    push(sl_t[it_v][idx], sl_v[it_v][idx]);
                    push(VT_INT, idx);
                    push(VT_BOOL, 1);
                    push(VT_INT, idx + 1);
                } else if (it_t == VT_STR &&
                           idx < s_len(str_of(it_v))) {
                    push(VT_INT, str_of(it_v)[idx] & 255);
                    push(VT_INT, idx);
                    push(VT_BOOL, 1);
                    push(VT_INT, idx + 1);
                } else {
                    push(VT_INT, 0);
                    push(VT_INT, idx);
                    push(VT_BOOL, 0);
                    push(VT_INT, idx);
                }
                fr_pc[t][fr]++;
            }
            break;
        }
        default: return 0;
    }
    return 1;
}
