/* tgo4.c - Tiny Go bytecode VM + cooperative
 * goroutine scheduler + channels.
 * Scheduling is deterministic round-robin with a
 * fixed step budget per goroutine; channel ops
 * block (unbuffered = rendezvous).  Main return
 * exits the program even if goroutines remain,
 * as in Go.  All-blocked is a deadlock error. */
#include "tgo.h"
char *str_find(char *a, char *b)
{
    int i, j;
    if (!b[0]) return a;
    for (i = 0; a[i]; i++) {
        for (j = 0; b[j] && a[i + j] == b[j]; j++) ;
        if (!b[j]) return a + i;
    }
    return 0;
}
int wrap16(int v)
{
    v = v & 0xFFFF;
    if (v > 32767) v = v - 65536;
    return v;
}
void push(int t, int v)
{
    int sp;
    sp = task_sp[cur_task];
    if (sp >= MAXSTACK) { seterr("stack overflow"); return; }
    stk_t[cur_task][sp] = t;
    stk_v[cur_task][sp] = v;
    task_sp[cur_task] = sp + 1;
}
void popv(int *t, int *v)
{
    int sp;
    sp = task_sp[cur_task] - 1;
    if (sp < 0) { *t = VT_NIL; *v = 0; return; }
    task_sp[cur_task] = sp;
    *t = stk_t[cur_task][sp];
    *v = stk_v[cur_task][sp];
}
int truthy(int t, int v)
{
    if (t == VT_NIL) return 0;
    if (t == VT_STR) return s_len(strpool + strtab[v]) > 0;
    return v != 0;
}
char *str_of(int v) { return strpool + strtab[v]; }
int new_slice(void)
{
    int i;
    for (i = 0; i < MAXSLICE; i++)
        if (!sl_used[i]) {
            sl_used[i] = 1;
            sl_len[i] = 0;
            if (i >= nsl) nsl = i + 1;
            return i;
        }
    seterr("out of slices");
    return 0;
}
int new_chan(int cap)
{
    int i;
    for (i = 0; i < MAXCHAN; i++)
        if (!ch_used[i]) {
            ch_used[i] = 1;
            if (cap < 0) cap = 0;
            if (cap > CHANCAP) cap = CHANCAP;
            ch_cap[i] = cap;
            ch_len[i] = 0;
            ch_head[i] = 0;
            ch_closed[i] = 0;
            if (i >= nch) nch = i + 1;
            return i;
        }
    seterr("out of channels");
    return 0;
}
void print_val(int t, int v)
{
    if (t == VT_INT) out_n(v);
    else if (t == VT_BOOL) out_s(v ? "true" : "false");
    else if (t == VT_STR) out_s(str_of(v));
    else if (t == VT_NIL) out_s("<nil>");
    else if (t == VT_SLICE) {
        int i;
        out_s("[");
        for (i = 0; i < sl_len[v]; i++) {
            if (i) out_s(" ");
            print_val(sl_t[v][i], sl_v[v][i]);
        }
        out_s("]");
    } else if (t == VT_CHAN) {
        out_s("chan("); out_n(v); out_s(")");
    } else if (t == VT_FUNC) {
        out_s("func("); out_n(v); out_s(")");
    }
}
int val_eq(int at, int av, int bt, int bv)
{
    if (at == VT_NIL || bt == VT_NIL)
        return at == bt;
    if (at == VT_STR && bt == VT_STR) return av == bv;
    if (at != bt && !(at == VT_INT && bt == VT_BOOL) &&
        !(at == VT_BOOL && bt == VT_INT))
        return 0;
    return av == bv;
}
int str_cmp(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i]) i++;
    return (a[i] & 255) - (b[i] & 255);
}
int concat_str(int a, int b)
{
    char buf[256];
    int i, n;
    n = 0;
    for (i = 0; str_of(a)[i] && n < 255; i++)
        buf[n++] = str_of(a)[i];
    for (i = 0; str_of(b)[i] && n < 255; i++)
        buf[n++] = str_of(b)[i];
    buf[n] = 0;
    return intern_str(buf, n);
}

int spawn_task(int fi, int argc, int *at, int *av, int cl)
{
    int t, i, j;
    for (t = 0; t < MAXTASK; t++)
        if (task_state[t] == TS_FREE) break;
    if (t >= MAXTASK) { seterr("too many goroutines"); return -1; }
    task_state[t] = TS_RUN;
    task_wait[t] = 0;
    task_nfr[t] = 1;
    task_sp[t] = 0;
    fr_func[t][0] = fi;
    fr_pc[t][0] = funcpc[fi];
    fr_discard[t][0] = 0;
    fr_cl[t][0] = cl;
    def_n[t][0] = 0;
    for (i = 0; i < MAXLOC; i++) {
        loc_t[t][0][i] = VT_NIL;
        loc_v[t][0][i] = 0;
    }
    for (j = 0; j < argc && j < MAXLOC; j++) {
        loc_t[t][0][j] = at[j];
        loc_v[t][0][j] = av[j];
    }
    return t;
}

