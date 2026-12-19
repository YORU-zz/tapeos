/* tprolog12.c - Tiny Prolog arithmetic
 * and state init. */
#include "tprolog.h"

int eval_bin(char *op, int a, int b)
{
    if (s_eq(op, "+"))
        return a + b;
    if (s_eq(op, "-"))
        return a - b;
    if (s_eq(op, "*"))
        return a * b;
    if (s_eq(op, "\057\057") || s_eq(op, "/") ||
        s_eq(op, "div")) {
        if (b == 0) {
            seterr("division by zero");
            arith_ok = 0;
            return 0;
        }
        return a / b;
    }
    if (s_eq(op, "mod")) {
        int r;
        if (b == 0) {
            seterr("division by zero");
            arith_ok = 0;
            return 0;
        }
        r = a % b;
        if (r != 0 && ((r < 0) != (b < 0)))
            r += b;
        return r;
    }
    if (s_eq(op, "rem")) {
        if (b == 0) {
            seterr("division by zero");
            arith_ok = 0;
            return 0;
        }
        return a % b;
    }
    if (s_eq(op, "min"))
        return a < b ? a : b;
    if (s_eq(op, "max"))
        return a > b ? a : b;
    if (s_eq(op, "/\\"))
        return a & b;
    if (s_eq(op, "\\/"))
        return a | b;
    if (s_eq(op, "xor"))
        return a ^ b;
    if (s_eq(op, "<<"))
        return a << b;
    if (s_eq(op, ">>"))
        return a >> b;
    if (s_eq(op, "**") || s_eq(op, "^")) {
        int r;
        int i;
        if (b < 0) {
            seterr("negative exponent");
            arith_ok = 0;
            return 0;
        }
        r = 1;
        for (i = 0; i < b; i++)
            r = r * a;
        return r;
    }
    if (s_eq(op, "gcd")) {
        int x;
        int y;
        x = a < 0 ? -a : a;
        y = b < 0 ? -b : b;
        while (y) {
            int r;
            r = x % y;
            x = y;
            y = r;
        }
        return x;
    }
    seterr("unknown arithmetic expression");
    arith_ok = 0;
    return 0;
}
int eval_arith(int t)
{
    int a;
    int b;
    char *op;
    t = deref(t);
    arith_ok = 1;
    if (term_type(t) == T_INT)
        return hy[t];
    if (term_type(t) == T_VAR) {
        seterr("unbound variable in arithmetic");
        arith_ok = 0;
        return 0;
    }
    if (term_type(t) != T_COMP) {
        seterr("not an arithmetic expression");
        arith_ok = 0;
        return 0;
    }
    op = atom_name(term_val(t));
    if (term_arity(t) == 1) {
        a = eval_arith(term_arg(t, 0));
        if (arith_ok == 0)
            return 0;
        if (s_eq(op, "-"))
            return -a;
        if (s_eq(op, "+"))
            return a;
        if (s_eq(op, "abs"))
            return a < 0 ? -a : a;
        if (s_eq(op, "\\"))
            return ~a;
        seterr("unknown arithmetic function");
        arith_ok = 0;
        return 0;
    }
    if (term_arity(t) == 2) {
        a = eval_arith(term_arg(t, 0));
        if (arith_ok == 0)
            return 0;
        b = eval_arith(term_arg(t, 1));
        if (arith_ok == 0)
            return 0;
        return eval_bin(op, a, b);
    }
    seterr("unknown arithmetic expression");
    arith_ok = 0;
    return 0;
}
void init_state(void)
{
    int i;
    perm_top = 0;
    heap_top = PERMN;
    alloc_perm = 0;
    natom = 0;
    atompool_top = 0;
    trail_top = 0;
    var_top = 0;
    nclause = 0;
    ndyn = 0;
    errflag = 0;
    errmsg[0] = 0;
    haltflag = 0;
    haltcode = 0;
    suppress = 0;
    solcount = 0;
    depth = 0;
    frame_counter = 0;
    cut_frame = -1;
    stop_token = 0;
    stop_active = 0;
    nqvar = 0;
    out_mode = 0;
    coll_len = 0;
    ncoll = 0;
    writeq_flag = 0;
    for (i = 0; i < MAXVARID; i++)
        bindv[i] = -1;
}
