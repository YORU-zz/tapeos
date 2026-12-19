/* tprolog8.c - Tiny Prolog solver
 * helpers: continuations, clause
 * invocation, cut ranges. */
#include "tprolog.h"



void cut_add(int barrier)
{
    cut_lo[ncut % 64] = barrier;
    cut_hi[ncut % 64] = frame_counter;
    ncut++;
    cut_frame = barrier;
}
int cut_pruned(int cp)
{
    int i;
    int n;
    n = ncut < 64 ? ncut : 64;
    for (i = 0; i < n; i++)
        if (cp > cut_lo[i] && cp <= cut_hi[i])
            return 1;
    return 0;
}

int mk_cont(int subtype, int *args,
                   int nargs)
{
    int first;
    int i;
    first = heap_top;
    for (i = 0; i < nargs; i++)
        mk_node(T_INT, 0, 0);
    for (i = 0; i < nargs; i++) {
        if (args[i] < 0) {
            hx[first + i] = T_INT * 4096;
            hy[first + i] = -9999;
        } else {
            hx[first + i] = hx[args[i]];
            hy[first + i] = hy[args[i]];
        }
    }
    return mk_node(T_CONT, subtype, first);
}
int cont_arg(int t, int i)
{
    return hy[t] + i;
}
int cont_rest(int t)
{
    int a;
    a = cont_arg(t, 0);
    if (term_type(a) == T_INT && hy[a] == -9999)
        return -1;
    return a;
}
int mk_conj(int a, int b)
{
    int args[2];
    int first;
    int i;
    if (b < 0)
        return a;
    args[0] = a;
    args[1] = b;
    first = heap_top;
    for (i = 0; i < 2; i++)
        mk_node(T_INT, 0, 0);
    for (i = 0; i < 2; i++) {
        hx[first + i] = hx[args[i]];
        hy[first + i] = hy[args[i]];
    }
    return mk_comp(atom_intern(",", 1), 2, first);
}
void record_solution(void)
{
    int i;
    solcount++;
    if (suppress > 0)
        return;
    if (nqvar == 0) {
        out_s("true.\r\n");
        return;
    }
    for (i = 0; i < nqvar; i++) {
        int v;
        if (i)
            out_s(", ");
        out_s(qvname[i]);
        out_s(" = ");
        v = mk_node(T_VAR, qvvar[i], 0);
        print_term(v);
        heap_top--;
    }
    out_s("\r\n");
}
int solve_rest(int rest, int barrier)
{
    if (rest < 0) {
        record_solution();
        return 1;
    }
    return solve(rest, -1, barrier);
}
int call_goal(int goal, int rest,
                     int barrier, int transparent)
{
    int frame;
    frame = transparent ? barrier :
        ++frame_counter;
    if (rest < 0)
        return solve(goal, -1, frame);
    {
        int args[2];
        int cont;
        args[0] = rest;
        args[1] = mk_int(barrier);
        cont = mk_cont(C_BARRIER, args, 2);
        return solve(goal, cont, frame);
    }
}
int solve_user(int t, int rest, int barrier,
                      int atom, int arity)
{
    int i;
    int frame;
    int found;
    int cp;
    frame = ++frame_counter;
    cp = ++frame_counter;
    found = 0;
    for (i = 0; i < nclause; i++) {
        int h;
        int mark_t;
        int mark_h;
        int mark_v;
        int whole;
        int head;
        int body;
        int cont;
        int args[2];
        int r;
        h = chead[i];
        if ((term_type(h) == T_ATOM &&
             term_val(h) == atom && arity == 0) ||
            (term_type(h) == T_COMP &&
             term_val(h) == atom &&
             term_arity(h) == arity))
            found = 1;
        if (cdel[i])
            continue;
        if (term_type(h) == T_ATOM) {
            if (term_val(h) != atom || arity != 0)
                continue;
        } else {
            if (term_val(h) != atom ||
                term_arity(h) != arity)
                continue;
        }
        found = 1;
        mark_t = trail_top;
        mark_h = heap_top;
        mark_v = var_top;
        if (cbody[i] >= 0) {
            /* copy head+body as one term so
               variables stay shared: rebuild
               a :- node in perm space is not
               possible here, so copy through
               a temporary conjunction of the
               two template terms using the
               shared var map. */
            whole = copy_clause_pair(chead[i],
                                     cbody[i]);
            head = term_arg(whole, 0);
            body = term_arg(whole, 1);
        } else {
            head = copy_term_search(chead[i]);
            body = -1;
        }
        if (errflag)
            return 0;
        if (unify(t, head)) {
            if (body < 0) {
                r = solve_rest(rest, barrier);
            } else if (rest < 0) {
                r = solve(body, -1, frame);
            } else {
                args[0] = rest;
                args[1] = mk_int(barrier);
                cont = mk_cont(C_BARRIER, args, 2);
                r = solve(body, cont, frame);
            }
            trail_mark_restore(mark_t);
            heap_top = mark_h;
            var_top = mark_v;
            if (errflag || haltflag)
                return 0;
            if (r == 0)
                return 0;
            if (cut_pruned(cp))
                return 1;
        } else {
            trail_mark_restore(mark_t);
            heap_top = mark_h;
            var_top = mark_v;
        }
    }
    if (!found) {
        /* dynamic predicates fail quietly */
        int j;
        for (j = 0; j < ndyn; j++)
            if (dynatom[j] == atom &&
                dynarity[j] == arity)
                return 1;
        seterr("unknown predicate");
        out_s("TPROLOG: unknown predicate ");
        out_s(atom_name(atom));
        out_c('/');
        out_i(arity);
        out_s("\r\n");
        return 0;
    }
    return 1;
}
int solve_cont(int t, int barrier)
{
    int subtype;
    subtype = term_val(t);
    if (subtype == C_BARRIER) {
        return solve_rest(cont_rest(t),
                          hy[cont_arg(t, 1)]);
    }
    if (subtype == C_ONCE) {
        int r;
        r = solve_rest(cont_rest(t), barrier);
        if (r == 0)
            return 0;
        /* commit: stop the subgoal search */
        stop_active = hy[cont_arg(t, 1)];
        return 0;
    }
    if (subtype == C_NEG) {
        neg_found = 1;
        stop_active = hy[cont_arg(t, 1)];
        return 0;
    }
    if (subtype == C_FINDALL) {
        /* collect template as text */
        int saved_mode;
        int saved_q;
        if (ncoll < MAXCOLL) {
            coll_off[ncoll] = coll_len;
            saved_mode = out_mode;
            saved_q = writeq_flag;
            out_mode = 1;
            writeq_flag = 1;
            print_term(cont_arg(t, 1));
            out_c(0);
            out_mode = saved_mode;
            writeq_flag = saved_q;
            ncoll++;
        }
        return 1;
    }
    if (subtype == C_FORALL) {
        int mark_t;
        int mark_h;
        int mark_v;
        int before;
        mark_t = trail_top;
        mark_h = heap_top;
        mark_v = var_top;
        before = solcount;
        suppress++;
        solve(cont_arg(t, 1), -1, barrier);
        suppress--;
        if (solcount == before && !errflag)
            forall_failed = 1;
        trail_mark_restore(mark_t);
        heap_top = mark_h;
        var_top = mark_v;
        if (forall_failed) {
            stop_active = hy[cont_arg(t, 2)];
            return 0;
        }
        return 1;
    }
    if (subtype == C_IF) {
        int r;
        /* cond succeeded: run then + rest,
           then commit to this cond solution */
        r = solve(cont_arg(t, 1),
                  cont_rest(t), barrier);
        if (r == 0)
            return 0;
        stop_active = hy[cont_arg(t, 3)];
        return 0;
    }
    if (subtype == C_MAPLIST ||
        subtype == C_INCLUDE) {
        return solve(cont_rest(t), -1, barrier);
    }
    return 1;
}
int build_goal1(int pred, int arg)
{
    int args[1];
    int first;
    pred = deref(pred);
    if (term_type(pred) == T_ATOM) {
        args[0] = arg;
        first = heap_top;
        mk_node(T_INT, 0, 0);
        hx[first] = hx[arg];
        hy[first] = hy[arg];
        return mk_comp(term_val(pred), 1, first);
    }
    if (term_type(pred) == T_COMP) {
        int i;
        int n;
        n = term_arity(pred);
        first = heap_top;
        for (i = 0; i < n + 1; i++)
            mk_node(T_INT, 0, 0);
        for (i = 0; i < n; i++) {
            hx[first + i] = hx[term_arg(pred, i)];
            hy[first + i] = hy[term_arg(pred, i)];
        }
        hx[first + n] = hx[arg];
        hy[first + n] = hy[arg];
        return mk_comp(term_val(pred), n + 1,
                       first);
    }
    seterr("callable expected");
    return pred;
}
int build_goal2(int pred, int a, int b)
{
    int g;
    g = build_goal1(pred, a);
    return build_goal1(g, b);
}
