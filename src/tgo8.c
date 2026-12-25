/* tgo8.c - Tiny Go VM core. */
#include "tgo.h"
/* run one task for up to budget steps.
 * Returns 1 if it yielded/blocked/finished. */
int vm_run_task(int t, int budget)
{
    int steps;
    cur_task = t;
    steps = 0;
    while (steps < budget && !halted && !err) {
        int fr, pc, op, arg, at, av, bt, bv;
        if (task_nfr[t] <= 0) {
            task_state[t] = TS_DONE;
            return 1;
        }
        fr = task_nfr[t] - 1;
        pc = fr_pc[t][fr];
        if (pc < 0 || pc >= ncode) {
            seterr("pc out of range");
            return 1;
        }
        op = prog[pc * 2];
        arg = prog[pc * 2 + 1];
        steps++;
        if ((op >= OP_CALL && op <= OP_RET) ||
            op == OP_DEFER || op == OP_GOIND || op == OP_CALLIND ||
            op == OP_CLOSURE) {
            if (exec_call(op, arg, t, fr) == 2)
                return 1;
            continue;
        }
        if (op == OP_MKCHAN || op == OP_SEND ||
            op == OP_RECV || op == OP_RECVOK ||
            op == OP_TRYRECV || op == OP_TRYSEND ||
            op == OP_CLOSE || op == OP_RANGENEXT) {
            if (exec_chan(op, arg, t, fr) == 2)
                return 1;
            continue;
        }
        if (op == OP_LEN || op == OP_CAP ||
            op == OP_APPEND || op == OP_INDEX ||
            op == OP_STOREIDX || op == OP_SLICE ||
            op == OP_MKSLICE || op == OP_MKSLICEN) {
            if (exec_slice(op, arg, t, fr) == 2)
                return 1;
            continue;
        }
        switch (op) {
        case OP_PUSH: push(VT_INT, wrap16(arg)); fr_pc[t][fr]++; break;
        case OP_PUSHS: push(VT_STR, arg); fr_pc[t][fr]++; break;
        case OP_PUSHB: push(VT_BOOL, arg); fr_pc[t][fr]++; break;
        case OP_PUSHNIL: push(VT_NIL, 0); fr_pc[t][fr]++; break;
        case OP_PUSHF: push(VT_FUNC, arg); fr_pc[t][fr]++; break;
        case OP_LOADG: push(glob_t[arg], glob_v[arg]);
            fr_pc[t][fr]++; break;
        case OP_STOREG: popv(&at, &av);
            glob_t[arg] = at; glob_v[arg] = av;
            fr_pc[t][fr]++; break;
        case OP_LOADL:
            if (arg >= 28 && fr_cl[t][fr] >= 0)
                push(cl_at[fr_cl[t][fr]][arg - 28],
                     cl_av[fr_cl[t][fr]][arg - 28]);
            else push(loc_t[t][fr][arg], loc_v[t][fr][arg]);
            fr_pc[t][fr]++; break;
        case OP_STOREL: popv(&at, &av);
            if (arg >= 28 && fr_cl[t][fr] >= 0) {
                cl_at[fr_cl[t][fr]][arg - 28] = at;
                cl_av[fr_cl[t][fr]][arg - 28] = av;
            } else {
                loc_t[t][fr][arg] = at; loc_v[t][fr][arg] = av;
            }
            fr_pc[t][fr]++; break;
        case OP_POP: popv(&at, &av); fr_pc[t][fr]++; break;
        case OP_DUP:
            at = stk_t[t][task_sp[t] - 1];
            av = stk_v[t][task_sp[t] - 1];
            push(at, av); fr_pc[t][fr]++; break;
        case OP_DUP2:
            at = stk_t[t][task_sp[t] - 2];
            av = stk_v[t][task_sp[t] - 2];
            bt = stk_t[t][task_sp[t] - 1];
            bv = stk_v[t][task_sp[t] - 1];
            push(at, av); push(bt, bv);
            fr_pc[t][fr]++; break;
        case OP_SWAP:
            at = stk_t[t][task_sp[t] - 1];
            av = stk_v[t][task_sp[t] - 1];
            stk_t[t][task_sp[t] - 1] = stk_t[t][task_sp[t] - 2];
            stk_v[t][task_sp[t] - 1] = stk_v[t][task_sp[t] - 2];
            stk_t[t][task_sp[t] - 2] = at;
            stk_v[t][task_sp[t] - 2] = av;
            fr_pc[t][fr]++; break;
        case OP_ADD:
            popv(&bt, &bv); popv(&at, &av);
            if (at == VT_STR && bt == VT_STR)
                push(VT_STR, concat_str(av, bv));
            else push(VT_INT, wrap16(av + bv));
            fr_pc[t][fr]++; break;
        case OP_SUB: popv(&bt, &bv); popv(&at, &av);
            push(VT_INT, wrap16(av - bv)); fr_pc[t][fr]++; break;
        case OP_MUL: popv(&bt, &bv); popv(&at, &av);
            push(VT_INT, wrap16(av * bv)); fr_pc[t][fr]++; break;
        case OP_DIV: popv(&bt, &bv); popv(&at, &av);
            if (bv == 0) { seterr("panic: integer divide by zero"); }
            else push(VT_INT, wrap16(av / bv));
            fr_pc[t][fr]++; break;
        case OP_MOD: popv(&bt, &bv); popv(&at, &av);
            if (bv == 0) { seterr("panic: integer divide by zero"); }
            else push(VT_INT, wrap16(av % bv));
            fr_pc[t][fr]++; break;
        case OP_NEG: popv(&at, &av);
            push(VT_INT, wrap16(-av)); fr_pc[t][fr]++; break;
        case OP_NOT: popv(&at, &av);
            push(VT_BOOL, !truthy(at, av)); fr_pc[t][fr]++; break;
        case OP_EQ: popv(&bt, &bv); popv(&at, &av);
            push(VT_BOOL, val_eq(at, av, bt, bv));
            fr_pc[t][fr]++; break;
        case OP_NE: popv(&bt, &bv); popv(&at, &av);
            push(VT_BOOL, !val_eq(at, av, bt, bv));
            fr_pc[t][fr]++; break;
        case OP_LT: case OP_LE: case OP_GT: case OP_GE:
            popv(&bt, &bv); popv(&at, &av);
            if (at == VT_STR && bt == VT_STR)
                av = str_cmp(str_of(av), str_of(bv)), bv = 0;
            if (op == OP_LT) push(VT_BOOL, av < bv);
            if (op == OP_LE) push(VT_BOOL, av <= bv);
            if (op == OP_GT) push(VT_BOOL, av > bv);
            if (op == OP_GE) push(VT_BOOL, av >= bv);
            fr_pc[t][fr]++; break;
        case OP_AND: popv(&bt, &bv); popv(&at, &av);
            push(VT_INT, wrap16(av & bv)); fr_pc[t][fr]++; break;
        case OP_OR: popv(&bt, &bv); popv(&at, &av);
            push(VT_INT, wrap16(av | bv)); fr_pc[t][fr]++; break;
        case OP_XOR: popv(&bt, &bv); popv(&at, &av);
            push(VT_INT, wrap16(av ^ bv)); fr_pc[t][fr]++; break;
        case OP_SHL: popv(&bt, &bv); popv(&at, &av);
            push(VT_INT, bv >= 16 ? 0 : wrap16(av << bv));
            fr_pc[t][fr]++; break;
        case OP_SHR: popv(&bt, &bv); popv(&at, &av);
            push(VT_INT, bv >= 16 ? (av < 0 ? -1 : 0) : av >> bv);
            fr_pc[t][fr]++; break;
        case OP_JMP: fr_pc[t][fr] = arg; break;
        case OP_JZ: popv(&at, &av);
            fr_pc[t][fr] = truthy(at, av) ? pc + 1 : arg;
            break;
        case OP_PRINTLN: do_print(arg, 1, 0); fr_pc[t][fr]++; break;
        case OP_PRINT: do_print(arg, 0, 0); fr_pc[t][fr]++; break;
        case OP_PRINTF: do_print(arg, 0, 1); fr_pc[t][fr]++; break;
        case OP_PKG: do_pkg(arg); fr_pc[t][fr]++; break;
        case OP_GOSCHED:
            fr_pc[t][fr]++;
            return 1;
        case OP_PANIC:
            if (arg > 0) {
                popv(&at, &av);
                out_s("panic: ");
                print_val(at, av);
                out_s("\r\n");
            }
            seterr("panic");
            return 1;
        case OP_EXIT:
            if (arg > 0) { popv(&at, &av); exit_code = av; }
            halted = 1;
            return 1;
        case OP_HALT:
            halted = 1;
            return 1;
        default:
            seterr("bad opcode");
            return 1;
        }
    }
    return 1;
}

