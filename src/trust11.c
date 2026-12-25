/* trust11.c - for/match/vec/struct/closure eval. */
#include "trust.h"
int eval_rest(int node, int move_it)
{
    int v, a, b, i, o;
    (void)a; (void)b;
    if (ntype[node] == N_FOR) {
        int iter, mark;
        iter = eval(nb[node],
                    ntype[nb[node]] == N_VAR);
        if (vk[iter] == V_RANGE) {
            for (i = vx[iter]; i < vy[iter] &&
                 !err && flow == F_NORMAL; i++) {
                int bmark;
                mark = vtop;
                bmark = nbinding;
                scope_depth++;
                bind_pattern(na[node], intval(i), 1);
                exec_block(nc[node]);
                scope_depth--;
                scope_pop(bmark);
                release_temps(mark);
                if (flow == F_NORMAL) vtop = mark;
                if (flow == F_CONTINUE)
                    flow = F_NORMAL;
            }
        } else {
            int isref, base_bind;
            isref = vk[iter] == V_REF;
            base_bind = isref ? vx[iter] : -1;
            v = deref_val(iter);
            if (vk[v] != V_VEC &&
                vk[v] != V_STRING &&
                vk[v] != V_STRLIT) {
                seterr("error[E0277]: the trait "
                       "bound IntoIterator is not "
                       "satisfied for this type");
                return unitval();
            }
            o = vx[v];
            {
                int count, idx;
                count = vk[v] == V_VEC ? olen[o] :
                        0;
                if (vk[v] != V_VEC) {
                    int len; char *s;
                    s = str_chars(v, &len);
                    count = len;
                    for (idx = 0; idx < count &&
                         !err &&
                         flow == F_NORMAL; idx++) {
                        int bmark;
                        mark = vtop;
                        bmark = nbinding;
                        scope_depth++;
                        bind_pattern(na[node],
                            intval(s[idx] & 255), 1);
                        exec_block(nc[node]);
                        scope_depth--;
                        scope_pop(bmark);
                        release_temps(mark);
                        if (flow == F_NORMAL)
                            vtop = mark;
                        if (flow == F_CONTINUE)
                            flow = F_NORMAL;
                    }
                } else {
                    for (idx = 0; idx < count &&
                         !err &&
                         flow == F_NORMAL; idx++) {
                        int bmark, ev;
                        mark = vtop;
                        bmark = nbinding;
                        scope_depth++;
                        if (isref &&
                            na[na[node]] == P_BIND) {
                            ev = newval(V_REF,
                                        base_bind,
                                        vy[iter]);
                            vz[ev] = idx + 101;
                            bind_new(nb[na[node]],
                                     ev,
                                     nc[na[node]]);
                        } else {
                            ev = elem_val(o, idx);
                            bind_pattern(na[node],
                                         ev, 1);
                        }
                        exec_block(nc[node]);
                        scope_depth--;
                        scope_pop(bmark);
                        release_temps(mark);
                        if (flow == F_NORMAL)
                            vtop = mark;
                        if (flow == F_CONTINUE)
                            flow = F_NORMAL;
                    }
                }
            }
        }
        if (flow == F_BREAK) {
            flow = F_NORMAL;
            return flow_val;
        }
        return unitval();
    }
    if (ntype[node] == N_MATCH) {
        int scrut, arm, has_wild, has_some;
        int has_none, has_ok, has_err;
        scrut = eval(na[node], 0);
        /* move scrutinee if arms bind */
        arm = nb[node];
        has_wild = 0; has_some = 0; has_none = 0;
        has_ok = 0; has_err = 0;
        while (arm >= 0) {
            int pk;
            pk = na[na[arm]];
            if (pk == P_WILD || pk == P_BIND)
                has_wild = 1;
            if (pk == P_SOME) has_some = 1;
            if (pk == P_NONE) has_none = 1;
            if (pk == P_OK) has_ok = 1;
            if (pk == P_ERR) has_err = 1;
            arm = nnext[arm];
        }
        if (!has_wild) {
            int dv;
            dv = deref_val(scrut);
            if ((vk[dv] == V_OPTION &&
                 !(has_some && has_none)) ||
                (vk[dv] == V_RESULT &&
                 !(has_ok && has_err)) ||
                (vk[dv] != V_OPTION &&
                 vk[dv] != V_RESULT &&
                 vk[dv] != V_BOOL)) {
                errline = nline[node];
                seterr("error[E0004]: "
                       "non-exhaustive patterns: "
                       "add the missing arm or "
                       "`_ => ...`");
                return unitval();
            }
        }
        if (ntype[na[node]] == N_VAR) {
            /* re-read as move if binding arms */
            arm = nb[node];
            while (arm >= 0) {
                if (pattern_binds(na[arm])) {
                    int b;
                    b = find_binding(na[na[node]]);
                    if (b >= 0 &&
                        is_owned_kind(bkind[b]) &&
                        bstate[b] == 0) {
                        if (bshared[b] > 0 ||
                            bmutb[b] > 0) {
                            seterr("error[E0505]: "
                                   "cannot move out "
                                   "of borrowed "
                                   "content");
                            return unitval();
                        }
                        bstate[b] = 1;
                    }
                    break;
                }
                arm = nnext[arm];
            }
        }
        arm = nb[node];
        while (arm >= 0 && !err) {
            int mark;
            mark = nbinding;
            scope_depth++;
            if (match_pattern(na[arm], scrut, 1)) {
                if (nb[arm] < 0 ||
                    val_truthy(eval(nb[arm], 0))) {
                    v = eval(nc[arm], move_it);
                    scope_depth--;
                    scope_pop(mark);
                    return v;
                }
            }
            scope_depth--;
            scope_pop(mark);
            arm = nnext[arm];
        }
        if (!err) {
            errline = nline[node];
            seterr("error[E0004]: non-exhaustive "
                   "patterns");
        }
        return unitval();
    }
    if (ntype[node] == N_VEC) {
        int elem, count;
        o = newobj(O_VEC, -1);
        count = 0;
        elem = na[node];
        while (elem >= 0 && count < MAXELEM) {
            if (ntype[elem] == N_RANGE &&
                nc[elem] == 2) {
                int cnt, j;
                v = eval(na[elem], 1);
                cnt = vx[deref_val(eval(nb[elem],
                                        0))];
                for (j = 0; j < cnt &&
                     count < MAXELEM; j++) {
                    set_elem(o, count, clone_val(v));
                    count++;
                }
            } else {
                v = eval(elem, 1);
                if (vk[v] == V_REF) {
                    seterr("error: storing "
                           "references in Vec is "
                           "an empty cell "
                           "(lifetimes); clone "
                           "the value instead");
                    return unitval();
                }
                set_elem(o, count, v);
                count++;
            }
            elem = nnext[elem];
        }
        olen[o] = count;
        return newval(V_VEC, o, nb[node]);
    }
    if (ntype[node] == N_STRUCTLIT) {
        int si, f, fi, init;
        si = find_struct(na[node]);
        o = newobj(O_STRUCT, si);
        f = sfields[si]; fi = 0;
        while (f >= 0) {
            init = nb[node];
            v = -1;
            while (init >= 0) {
                if (na[init] == na[f]) {
                    v = eval(nb[init], 1);
                    break;
                }
                init = nnext[init];
            }
            if (v < 0) {
                init = nb[node];
                while (init >= 0) {
                    if (na[init] < 0) {
                        int base, bf, bi;
                        base = deref_val(
                            eval(nb[init], 0));
                        bf = sfields[otype[
                            vx[base]]];
                        bi = 0;
                        while (bf >= 0 &&
                               na[bf] != na[f]) {
                            bi++; bf = nnext[bf];
                        }
                        v = clone_val(elem_val(
                            vx[base], bi));
                        break;
                    }
                    init = nnext[init];
                }
            }
            if (v < 0) {
                errline = nline[node];
                err_name("error[E0063]: missing "
                         "field ", na[f],
                         " in struct literal");
                return unitval();
            }
            set_elem(o, fi, v);
            fi++; f = nnext[f];
        }
        olen[o] = fi;
        return newval(V_STRUCT, o, 0);
    }
    if (ntype[node] == N_CLOSURE) {
        int cap, b;
        cap = newobj(O_VEC, -2);
        olen[cap] = 0;
        for (b = frame_base; b < nbinding &&
             olen[cap] < MAXELEM; b++) {
            if (!bactive[b]) continue;
            ekind[cap][olen[cap]] = bname[b];
            ex[cap][olen[cap]] = b;
            olen[cap]++;
        }
        return newval(V_CLOSURE, node, cap + 1);
    }
    return unitval();
}
