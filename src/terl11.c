/* terl11.c - Tiny Erlang BIFs: erlang. */
#include "terl.h"
int bif_call2(int mod, int atom, int arity,
              int *args, int *out, int *special)
{
    int a0, a1;
    a0 = arity > 0 ? args[0] : mknil();
    a1 = arity > 1 ? args[1] : mknil();
    *special = 0;
    if (atom_is(atom, "length") && arity == 1) {
        int n;
        n = list_len(a0);
        if (n < 0) seterr("badarg length");
        *out = mkint(n < 0 ? 0 : n);
        return 1;
    }
    if (atom_is(atom, "hd") && arity == 1) {
        if (vtype[a0] != V_CONS) seterr("badarg hd");
        *out = vtype[a0] == V_CONS ? vx[a0] : mknil();
        return 1;
    }
    if (atom_is(atom, "tl") && arity == 1) {
        if (vtype[a0] != V_CONS) seterr("badarg tl");
        *out = vtype[a0] == V_CONS ? vy[a0] : mknil();
        return 1;
    }
    if (atom_is(atom, "element") && arity == 2) {
        int i;
        i = need_int(a0) - 1;
        if (vtype[a1] != V_TUPLE || i < 0 ||
            i >= vy[a1]) {
            seterr("badarg element");
            *out = mknil();
        } else *out = list_nth(vx[a1], i);
        return 1;
    }
    if (atom_is(atom, "tuple_size") && arity == 1) {
        *out = mkint(vtype[a0] == V_TUPLE ?
                     vy[a0] : 0);
        return 1;
    }
    if (atom_is(atom, "abs") && arity == 1) {
        int v;
        v = need_int(a0);
        *out = mkint(v < 0 ? -v : v);
        return 1;
    }
    if (atom_is(atom, "min") && arity == 2) {
        *out = term_cmp_pub(a0, a1) <= 0 ? a0 : a1;
        return 1;
    }
    if (atom_is(atom, "max") && arity == 2) {
        *out = term_cmp_pub(a0, a1) >= 0 ? a0 : a1;
        return 1;
    }
    if (arity == 1 && atom_is(atom, "is_integer")) {
        *out = mkatom(vtype[a0] == V_INT ?
                      atom_true : atom_false);
        return 1;
    }
    if (arity == 1 && atom_is(atom, "is_atom")) {
        *out = mkatom(vtype[a0] == V_ATOM ?
                      atom_true : atom_false);
        return 1;
    }
    if (arity == 1 && atom_is(atom, "is_list")) {
        *out = mkatom(vtype[a0] == V_CONS ||
                      vtype[a0] == V_NIL ?
                      atom_true : atom_false);
        return 1;
    }
    if (arity == 1 && atom_is(atom, "is_tuple")) {
        *out = mkatom(vtype[a0] == V_TUPLE ?
                      atom_true : atom_false);
        return 1;
    }
    if (arity == 1 && atom_is(atom, "is_pid")) {
        *out = mkatom(vtype[a0] == V_PID ?
                      atom_true : atom_false);
        return 1;
    }
    if (arity == 1 && atom_is(atom, "is_boolean")) {
        *out = mkatom(vtype[a0] == V_ATOM &&
                      (vx[a0] == atom_true ||
                       vx[a0] == atom_false) ?
                      atom_true : atom_false);
        return 1;
    }
    if (arity == 1 && atom_is(atom, "is_function")) {
        *out = mkatom(vtype[a0] == V_FUN ?
                      atom_true : atom_false);
        return 1;
    }
    if (atom_is(atom, "self") && arity == 0) {
        *out = val_alloc(V_PID, cur_pid(), 0);
        return 1;
    }
    if ((atom_is(atom, "spawn") ||
         atom_is(atom, "spawn_link")) && arity == 1) {
        int pid;
        if (vtype[a0] != V_FUN) {
            seterr("badarg spawn");
            *out = mknil();
            return 1;
        }
        pid = spawn_proc(vx[a0], vy[a0]);
        if (pid >= 0 && atom_is(atom, "spawn_link")) {
            link_procs(cur_pid(), pid);
        }
        *out = pid >= 0 ? val_alloc(V_PID, pid, 0) :
               mknil();
        return 1;
    }
    if ((atom_is(atom, "spawn") ||
         atom_is(atom, "spawn_link")) && arity == 3) {
        /* spawn(Mod, Fun, Args): wrap as fun
         * clause calling Fun with arg patterns
         * is complex; apply via a synthetic
         * process entry instead */
        int pid;
        if (vtype[a0] != V_ATOM ||
            vtype[a1] != V_ATOM) {
            seterr("badarg spawn/3");
            *out = mknil();
            return 1;
        }
        pid = spawn_named(vx[a0], vx[a1], args[2],
                          atom_is(atom, "spawn_link"));
        *out = pid >= 0 ? val_alloc(V_PID, pid, 0) :
               mknil();
        return 1;
    }
    if (atom_is(atom, "link") && arity == 1) {
        if (vtype[a0] == V_PID)
            link_procs(cur_pid(), vx[a0]);
        *out = mkatom(atom_true);
        return 1;
    }
    if (atom_is(atom, "unlink") && arity == 1) {
        if (vtype[a0] == V_PID)
            unlink_procs(cur_pid(), vx[a0]);
        *out = mkatom(atom_true);
        return 1;
    }
    if (atom_is(atom, "exit") && arity == 1) {
        kill_proc(cur_pid(), a0, 0);
        *out = a0;
        return 1;
    }
    if (atom_is(atom, "exit") && arity == 2) {
        if (vtype[a0] == V_PID)
            kill_proc(vx[a0], a1, 0);
        *out = mkatom(atom_true);
        return 1;
    }
    if (atom_is(atom, "is_alive") && arity == 1) {
        *out = mkatom(vtype[a0] == V_PID &&
                      proc_alive(vx[a0]) ?
                      atom_true : atom_false);
        return 1;
    }
    if (atom_is(atom, "apply") && arity == 2) {
        *special = 2;
        return 1;
    }
    if (atom_is(atom, "atom_to_list") && arity == 1) {
        *out = vtype[a0] == V_ATOM ?
               str_to_list(atomname[vx[a0]]) :
               mknil();
        return 1;
    }
    if (atom_is(atom, "list_to_atom") && arity == 1) {
        char buf[ATOMLEN];
        list_to_cstr(a0, buf, ATOMLEN);
        *out = mkatom(intern_atom(buf, s_len(buf)));
        return 1;
    }
    if (atom_is(atom, "integer_to_list") &&
        arity == 1) {
        char buf[12];
        int v, i, neg;
        v = need_int(a0);
        neg = v < 0;
        if (neg) v = -v;
        i = 11; buf[i] = 0;
        if (v == 0) buf[--i] = '0';
        while (v > 0) {
            buf[--i] = (char)('0' + v % 10);
            v /= 10;
        }
        if (neg) buf[--i] = '-';
        *out = str_to_list(buf + i);
        return 1;
    }
    if (atom_is(atom, "list_to_integer") &&
        arity == 1) {
        int v, sign, n;
        v = a0; sign = 1; n = 0;
        if (vtype[v] == V_CONS &&
            vx[vx[v]] == '-') {
            sign = -1; v = vy[v];
        }
        while (vtype[v] == V_CONS) {
            n = n * 10 + (vx[vx[v]] - '0');
            v = vy[v];
        }
        *out = mkint(sign * n);
        return 1;
    }
    if (atom_is(atom, "q") && arity == 0) {
        quit_flag = 1;
        *out = mkatom(atom_ok);
        return 1;
    }
    if (atom_is(atom, "f") && arity == 0) {
        repl_env = -1;
        *out = mkatom(atom_ok);
        return 1;
    }
    return 0;
}
