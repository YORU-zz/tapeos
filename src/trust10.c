/* trust10.c - expression evaluator core. */
#include "trust.h"
int eval_rest(int node, int move_it);
int eval_rest2(int node, int move_it);
int eval(int node, int move_it)
{
    int v, a, b, i, o;
    if (err) return unitval();
    errline = nline[node];
    if (ntype[node] == N_NUM)
        return intval(na[node]);
    if (ntype[node] == N_BOOL)
        return boolval(na[node]);
    if (ntype[node] == N_STR)
        return newval(V_STRLIT, na[node], 0);
    if (ntype[node] == N_VAR)
        return read_var(na[node], move_it, node);
    if (ntype[node] == N_ASSIGN)
        return do_assign(node);
    if (ntype[node] == N_BLOCK)
        return exec_block(node);
    if (ntype[node] == N_RANGE) {
        int lo, hi;
        lo = na[node] >= 0 ?
             vx[deref_val(eval(na[node], 0))] : 0;
        hi = nb[node] >= 0 ?
             vx[deref_val(eval(nb[node], 0))] : 32767;
        if (nc[node] == 1) hi++;
        v = newval(V_RANGE, lo, hi);
        return v;
    }
    if (ntype[node] == N_UN) {
        if (na[node] == U_REF)
            return make_ref(node, 0);
        if (na[node] == U_REFMUT)
            return make_ref(node, 1);
        if (na[node] == U_DEREF) {
            v = eval(nb[node], 0);
            if (vk[v] != V_REF) {
                seterr("error[E0614]: type "
                       "cannot be dereferenced");
                return unitval();
            }
            if (move_it &&
                is_owned_kind(bkind[vx[v]]) &&
                vz[v] <= 0) {
                if (!vy[v]) {
                    seterr("error[E0507]: cannot "
                           "move out of borrowed "
                           "content");
                    return unitval();
                }
                bstate[vx[v]] = 1;
            }
            return deref_val(v);
        }
        if (na[node] == U_TRY) {
            v = eval(nb[node], 1);
            v = deref_val(v);
            if (vk[v] == V_OPTION) {
                if (vy[v] == 0) {
                    flow_val = v;
                    flow = F_RETURN;
                    return unitval();
                }
                return elem_val(vx[v], 0);
            }
            if (vk[v] == V_RESULT) {
                if (vy[v] == 0) {
                    flow_val = v;
                    flow = F_RETURN;
                    return unitval();
                }
                return elem_val(vx[v], 0);
            }
            seterr("error: the `?` operator can "
                   "only be used on Option/Result");
            return unitval();
        }
        v = deref_val(eval(nb[node], 0));
        if (na[node] == U_NEG)
            return intval(-vx[v]);
        if (na[node] == U_NOT) {
            if (vk[v] == V_BOOL)
                return boolval(!vx[v]);
            return intval(~vx[v]);
        }
    }
    if (ntype[node] == N_BIN) {
        if (na[node] == OP_AND) {
            a = eval(nb[node], 0);
            if (!val_truthy(a)) return boolval(0);
            return boolval(val_truthy(
                eval(nc[node], 0)));
        }
        if (na[node] == OP_OR) {
            a = eval(nb[node], 0);
            if (val_truthy(a)) return boolval(1);
            return boolval(val_truthy(
                eval(nc[node], 0)));
        }
        if (na[node] == OP_ADD &&
            ntype[nb[node]] == N_VAR) {
            /* String + &str consumes the left */
            a = eval(nb[node], 1);
        } else {
            a = eval(nb[node], 0);
        }
        b = eval(nc[node], 0);
        return eval_binop(na[node], a, b, node);
    }
    if (ntype[node] == N_IF) {
        if (val_truthy(eval(na[node], 0)))
            return exec_block(nb[node]);
        if (nc[node] >= 0) {
            if (ntype[nc[node]] == N_IF)
                return eval(nc[node], move_it);
            return exec_block(nc[node]);
        }
        return unitval();
    }
    if (ntype[node] == N_IFLET) {
        int mark, scrut;
        scrut = eval(nb[node], pattern_binds(na[node]));
        mark = nbinding;
        scope_depth++;
        if (match_pattern(na[node], scrut, 1)) {
            v = exec_block(nc[node]);
        } else if (nnext[node] >= 0) {
            if (ntype[nnext[node]] == N_IF ||
                ntype[nnext[node]] == N_IFLET)
                v = eval(nnext[node], move_it);
            else
                v = exec_block(nnext[node]);
        } else {
            v = unitval();
        }
        scope_depth--;
        scope_pop(mark);
        return v;
    }
    if (ntype[node] == N_WHILE) {
        while (!err && flow == F_NORMAL &&
               val_truthy(eval(na[node], 0))) {
            int mark;
            mark = vtop;
            exec_block(nb[node]);
            release_temps(mark);
            if (flow == F_NORMAL) vtop = mark;
            if (flow == F_CONTINUE)
                flow = F_NORMAL;
        }
        if (flow == F_BREAK) {
            flow = F_NORMAL;
            return flow_val;
        }
        return unitval();
    }
    if (ntype[node] == N_WHILELET) {
        while (!err && flow == F_NORMAL) {
            int mark, scrut, bmark;
            mark = vtop;
            scrut = eval(nb[node],
                         pattern_binds(na[node]));
            bmark = nbinding;
            scope_depth++;
            if (!match_pattern(na[node], scrut, 1)) {
                scope_depth--;
                scope_pop(bmark);
                break;
            }
            exec_block(nc[node]);
            scope_depth--;
            scope_pop(bmark);
            release_temps(mark);
            if (flow == F_NORMAL) vtop = mark;
            if (flow == F_CONTINUE)
                flow = F_NORMAL;
        }
        if (flow == F_BREAK) {
            flow = F_NORMAL;
            return flow_val;
        }
        return unitval();
    }
    if (ntype[node] == N_FOR ||
        ntype[node] == N_MATCH ||
        ntype[node] == N_VEC ||
        ntype[node] == N_STRUCTLIT ||
        ntype[node] == N_CLOSURE)
        return eval_rest(node, move_it);
    if (ntype[node] == N_CALL ||
        ntype[node] == N_MACRO ||
        ntype[node] == N_FIELD ||
        ntype[node] == N_INDEX ||
        ntype[node] == N_METHOD)
        return eval_rest2(node, move_it);
    if (ntype[node] == N_LOOP) {
        for (;;) {
            int mark;
            mark = vtop;
            exec_block(na[node]);
            release_temps(mark);
            if (err || flow == F_RETURN)
                return unitval();
            if (flow == F_BREAK) {
                flow = F_NORMAL;
                return flow_val;
            }
            flow = F_NORMAL;
            vtop = mark;
        }
    }
    if (ntype[node] == N_LET ||
        ntype[node] == N_RETURN ||
        ntype[node] == N_BREAK ||
        ntype[node] == N_CONTINUE ||
        ntype[node] == N_EXPR)
        return exec_stmt(node);
    seterr("error: unsupported syntax in "
           "Tiny Rust");
    return unitval();
}
int eval_top(int node) { return eval(node, 0); }
int run_program(int stmts, int repl)
{
    int stmt, main_name, fidx, result;
    main_name = intern_name("main", 4);
    fidx = find_fn(main_name);
    result = unitval();
    if (fidx >= 0 && !repl) {
        stmt = stmts;
        while (stmt >= 0 && !err) {
            if (ntype[stmt] == N_LET)
                exec_stmt(stmt);
            stmt = nnext[stmt];
        }
        if (err) return 1;
        vtop = 0;
        call_fn(fidx, -1, 0, -1, 0);
        return err ? 1 : 0;
    }
    stmt = stmts;
    while (stmt >= 0 && !err &&
           flow == F_NORMAL) {
        result = exec_stmt(stmt);
        if (ntype[stmt] == N_EXPR &&
            nc[stmt] == 0 && vk[result] != V_UNIT &&
            repl) {
            print_val(result, 1);
            out_s("\r\n");
        }
        stmt = nnext[stmt];
    }
    flow = F_NORMAL;
    return err ? 1 : 0;
}
