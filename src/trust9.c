/* trust9.c - operators and function calls. */
#include "trust.h"
int eval_binop(int op, int a, int b, int node)
{
    int x, y;
    a = deref_val(a); b = deref_val(b);
    if (op == OP_ADD &&
        (vk[a] == V_STRING || vk[a] == V_STRLIT) &&
        (vk[b] == V_STRING || vk[b] == V_STRLIT)) {
        int la, lb, i, o;
        char *sa, *sb;
        sa = str_chars(a, &la);
        sb = str_chars(b, &lb);
        o = newobj(O_STRING, -1);
        ex[o][0] = char_used;
        olen[o] = la + lb;
        if (char_used + la + lb + 1 > CHARPOOL) {
            seterr("string heap full");
            return unitval();
        }
        for (i = 0; i < la; i++)
            charpool[char_used + i] = sa[i];
        for (i = 0; i < lb; i++)
            charpool[char_used + la + i] = sb[i];
        charpool[char_used + la + lb] = 0;
        char_used += la + lb + 1;
        return newval(V_STRING, o, 0);
    }
    if (op == OP_EQ) return boolval(val_eq(a, b));
    if (op == OP_NE) return boolval(!val_eq(a, b));
    if ((vk[a] == V_STRLIT || vk[a] == V_STRING) &&
        (vk[b] == V_STRLIT || vk[b] == V_STRING)) {
        int la, lb, i, cmp;
        char *sa, *sb;
        sa = str_chars(a, &la);
        sb = str_chars(b, &lb);
        cmp = 0;
        for (i = 0; i < la && i < lb; i++) {
            if (sa[i] != sb[i]) {
                cmp = sa[i] < sb[i] ? -1 : 1;
                break;
            }
        }
        if (!cmp && la != lb)
            cmp = la < lb ? -1 : 1;
        if (op == OP_LT) return boolval(cmp < 0);
        if (op == OP_LE) return boolval(cmp <= 0);
        if (op == OP_GT) return boolval(cmp > 0);
        if (op == OP_GE) return boolval(cmp >= 0);
    }
    x = vx[a]; y = vx[b];
    if (op == OP_ADD) return intval(x + y);
    if (op == OP_SUB) return intval(x - y);
    if (op == OP_MUL) return intval(x * y);
    if (op == OP_DIV) {
        if (y == 0) {
            errline = nline[node];
            seterr("panic: attempt to divide "
                   "by zero");
            return unitval();
        }
        return intval(x / y);
    }
    if (op == OP_MOD) {
        if (y == 0) {
            seterr("panic: attempt to calculate "
                   "the remainder with a divisor "
                   "of zero");
            return unitval();
        }
        return intval(x % y);
    }
    if (op == OP_LT) return boolval(x < y);
    if (op == OP_LE) return boolval(x <= y);
    if (op == OP_GT) return boolval(x > y);
    if (op == OP_GE) return boolval(x >= y);
    if (op == OP_BITAND) return intval(x & y);
    if (op == OP_BITOR) return intval(x | y);
    if (op == OP_BITXOR) return intval(x ^ y);
    if (op == OP_SHL) return intval(x << y);
    if (op == OP_SHR) return intval(x >> y);
    if (op == OP_AND) return boolval(x && y);
    if (op == OP_OR) return boolval(x || y);
    return unitval();
}
int call_fn(int fidx, int arglist, int nargs,
            int self_val, int vmark)
{
    int param, arg, mark, saved_frame, result;
    int saved_capture, i;
    mark = nbinding;
    saved_frame = frame_base;
    saved_capture = capture_obj;
    frame_base = mark;
    param = fparams[fidx];
    arg = arglist;
    i = 0;
    while (param >= 0) {
        int v;
        if (nb[param] >= 3) {
            v = self_val;
        } else if (arg >= 0) {
            v = arg;
            arg = arg_link[arg];
        } else {
            errline = 0;
            seterr("error[E0061]: this function "
                   "takes more arguments than "
                   "supplied");
            v = unitval();
        }
        bind_new(na[param], v,
                 nc[param] || nb[param] == 2 ||
                 nb[param] == 4);
        param = nnext[param];
        i++;
    }
    if (arg >= 0 && self_val < 0) {
        /* extra args already evaluated by caller
         * as value slots list */
    }
    flow = F_NORMAL;
    result = exec_block(fbody[fidx]);
    if (flow == F_RETURN) result = flow_val;
    if (flow == F_BREAK || flow == F_CONTINUE) {
        seterr("error[E0268]: break/continue "
               "outside of a loop");
    }
    flow = F_NORMAL;
    if (!err && vk[result] == V_REF &&
        vx[result] >= mark &&
        bz[vx[result]] == 0 &&
        bkind[vx[result]] != V_REF) {
        errline = 0;
        seterr("error[E0515]: cannot return "
               "reference to local variable "
               "(lifetimes: the value is dropped "
               "at the end of the function)");
    }
    {
        int rk, rx, ry, rz;
        rk = vk[result]; rx = vx[result];
        ry = vy[result]; rz = vz[result];
        if (vmark < 0) vmark = 0;
        release_temps(vmark);
        vtop = vmark;
        result = newval(rk, rx, ry);
        vz[result] = rk == V_REF ? 0 : rz;
    }
    scope_pop(mark);
    frame_base = saved_frame;
    capture_obj = saved_capture;
    return result;
}
int call_closure(int clos, int args)
{
    int node, param, arg, mark, saved_frame;
    int result, saved_capture;
    node = vx[clos];
    mark = nbinding;
    saved_frame = frame_base;
    saved_capture = capture_obj;
    capture_obj = vy[clos] > 0 ? vy[clos] - 1 : -1;
    frame_base = mark;
    param = na[node]; arg = args;
    while (param >= 0) {
        int v;
        v = arg >= 0 ? arg : unitval();
        if (arg >= 0) arg = arg_link[arg];
        bind_new(na[param], v, nc[param]);
        param = nnext[param];
    }
    flow = F_NORMAL;
    if (ntype[nb[node]] == N_BLOCK)
        result = exec_block(nb[node]);
    else
        result = eval(nb[node], 1);
    if (flow == F_RETURN) result = flow_val;
    flow = F_NORMAL;
    {
        int rk, rx, ry, rz, vmark;
        rk = vk[result]; rx = vx[result];
        ry = vy[result]; rz = vz[result];
        vmark = args >= 0 ? args : vtop;
        release_temps(vmark);
        vtop = vmark;
        result = newval(rk, rx, ry);
        vz[result] = rk == V_REF ? 0 : rz;
    }
    scope_pop(mark);
    frame_base = saved_frame;
    capture_obj = saved_capture;
    return result;
}
int call_closure_value(int clos, int arg)
{
    arg_link[arg] = -1;
    if (vy[clos] == -1)
        return call_fn(vx[clos], arg, 0, -1, arg);
    return call_closure(clos, arg);
}
int eval_args(int args, int params,
                     int self_val)
{
    /* evaluate args into a value-slot list
     * linked through vz-free side array:
     * reuse nnext-like chain via static list */
    int arg, param, head, tail, v, n;
    head = -1; tail = -1; n = 0;
    arg = args; param = params;
    if (param >= 0 && nb[param] >= 3)
        param = nnext[param];
    while (arg >= 0 && !err) {
        int refk;
        refk = param >= 0 ? nb[param] : 0;
        if (refk == 1 || refk == 2) {
            if (ntype[arg] == N_UN &&
                (na[arg] == U_REF ||
                 na[arg] == U_REFMUT)) {
                if (refk == 2 && na[arg] == U_REF) {
                    seterr("error[E0308]: "
                           "mismatched types: "
                           "expected &mut, found &");
                }
                v = eval(arg, 0);
            } else if (ntype[arg] == N_VAR &&
                       find_binding(na[arg]) >= 0 &&
                       bkind[find_binding(na[arg])]
                           == V_REF) {
                v = read_var(na[arg], 0, arg);
                if (refk == 2 && !vy[v])
                    seterr("error[E0308]: "
                           "mismatched types: "
                           "expected &mut, found &");
            } else {
                errline = nline[arg];
                seterr(refk == 2 ?
                    "error[E0308]: mismatched "
                    "types: expected &mut "
                    "reference (help: pass "
                    "&mut value)" :
                    "error[E0308]: mismatched "
                    "types: expected & "
                    "reference (help: pass "
                    "&value to borrow it)");
                v = eval(arg, 0);
            }
        } else {
            v = eval(arg, 1);
        }
        if (n < 16) argchain[n] = v;
        n++;
        if (head < 0) head = v;
        if (tail >= 0) vz[tail] = 0;
        tail = v;
        arg = nnext[arg];
        if (param >= 0) param = nnext[param];
    }
    /* link through a side table encoded in
     * argchain order: call_fn walks nnext of
     * value slots, so store links in a global */
    {
        int i;
        for (i = 0; i < n && i < 16; i++)
            arg_link[argchain[i]] =
                i + 1 < n ? argchain[i + 1] : -1;
    }
    (void)self_val;
    return head;
}
