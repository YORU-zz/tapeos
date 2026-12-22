/* tjulia15.c - Tiny Julia binop/string literal */
#include "tjulia.h"

extern int lastident;
static int str_cmp(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && b[i]) {
        if ((a[i] & 255) != (b[i] & 255))
            return (a[i] & 255) - (b[i] & 255);
        i++;
    }
    return (a[i] & 255) - (b[i] & 255);
}
static int ipow(int base, int e)
{
    int r;
    if (e < 0) {
        seterr("negative exponent (no Float)");
        return 0;
    }
    r = 1;
    while (e > 0) {
        if (e & 1) r = r * base;
        base = base * base;
        e = e >> 1;
    }
    return r;
}
/* scalar binop on triples; push result */
void scalar_binop(int op, int t1, int a1, int b1,
                  int t2, int a2, int b2)
{
    int x, y;
    if (op == T_EQEQ || op == T_EGAL) {
        if (op == T_EGAL)
            push_bool(t1 == t2 &&
                      val_equal(t1, a1, b1, t2, a2, b2) &&
                      (t1 != V_ARR && t1 != V_DICT &&
                       t1 != V_STRUCT || a1 == a2));
        else
            push_bool(val_equal(t1, a1, b1, t2, a2, b2));
        return;
    }
    if (op == T_NEQ || op == T_NEGAL) {
        scalar_binop(op == T_NEQ ? T_EQEQ : T_EGAL,
                     t1, a1, b1, t2, a2, b2);
        vsa[vsp - 1] = vsa[vsp - 1] ? 0 : 1;
        return;
    }
    if (op == '<' || op == '>' || op == T_LE ||
        op == T_GE) {
        int cmp;
        if (t1 == V_STR && t2 == V_STR)
            cmp = str_cmp(&spool[a1], &spool[a2]);
        else {
            x = to_int(t1, a1, b1);
            y = to_int(t2, a2, b2);
            cmp = x < y ? -1 : x > y ? 1 : 0;
        }
        push_bool(op == '<' ? cmp < 0 :
                  op == '>' ? cmp > 0 :
                  op == T_LE ? cmp <= 0 : cmp >= 0);
        return;
    }
    if (op == '*' && t1 == V_STR && t2 == V_STR) {
        char buf[128];
        int i, j;
        i = 0;
        for (j = 0; spool[a1 + j] && i < 250; j++)
            buf[i++] = spool[a1 + j];
        for (j = 0; spool[a2 + j] && i < 250; j++)
            buf[i++] = spool[a2 + j];
        buf[i] = 0;
        push_str(buf);
        return;
    }
    if (op == '^' && t1 == V_STR) {
        char buf[128];
        int i, j, n;
        n = to_int(t2, a2, b2);
        i = 0;
        while (n > 0) {
            for (j = 0; spool[a1 + j] && i < 250; j++)
                buf[i++] = spool[a1 + j];
            n--;
        }
        buf[i] = 0;
        push_str(buf);
        return;
    }
    x = to_int(t1, a1, b1);
    y = to_int(t2, a2, b2);
    if (op == '+') push_int(x + y);
    else if (op == '-') push_int(x - y);
    else if (op == '*') push_int(x * y);
    else if (op == '/' || op == T_IDIV || op == '\\') {
        if (op == '\\') { int t; t = x; x = y; y = t; }
        if (y == 0) { seterr("DivideError"); push_int(0); }
        else push_int(x / y);
    } else if (op == '%') {
        if (y == 0) { seterr("DivideError"); push_int(0); }
        else push_int(x % y);
    } else if (op == '^') push_int(ipow(x, y));
    else if (op == '&') push_int(x & y);
    else if (op == '|') push_int(x | y);
    else if (op == T_SHL) push_int(x << y);
    else if (op == T_SHR) push_int(x >> y);
    else {
        seterr("bad operator");
        push_nothing();
    }
}
int broadcast_op(int op)
{
    if (op == T_BPLUS) return '+';
    if (op == T_BMINUS) return '-';
    if (op == T_BMUL) return '*';
    if (op == T_BDIV) return '/';
    if (op == T_BMOD) return '%';
    if (op == T_BPOW) return '^';
    if (op == T_BEQ) return T_EQEQ;
    if (op == T_BNE) return T_NEQ;
    if (op == T_BLT) return '<';
    if (op == T_BGT) return '>';
    if (op == T_BLE) return T_LE;
    if (op == T_BGE) return T_GE;
    return 0;
}
/* top two stack values -> one, applying op */
void apply_binop(int op, int eval)
{
    int t1, a1, b1, t2, a2, b2, bop;
    if (eval) raise_pending();
    t2 = vst[vsp - 1]; a2 = vsa[vsp - 1]; b2 = vsb[vsp - 1];
    t1 = vst[vsp - 2]; a1 = vsa[vsp - 2]; b1 = vsb[vsp - 2];
    vsp -= 2;
    lvkind = 0;
    if (!eval || err) { push_nothing(); return; }
    bop = broadcast_op(op);
    if (bop) {
        int arr1, arr2, n, i, out;
        arr1 = t1 == V_ARR || t1 == V_RANGE ||
               t1 == V_TUPLE;
        arr2 = t2 == V_ARR || t2 == V_RANGE ||
               t2 == V_TUPLE;
        if (!arr1 && !arr2) {
            scalar_binop(bop, t1, a1, b1, t2, a2, b2);
            return;
        }
        n = arr1 ? coll_len(t1, a1, b1)
                 : coll_len(t2, a2, b2);
        if (arr1 && arr2 &&
            coll_len(t2, a2, b2) != n) {
            seterr("DimensionMismatch");
            push_nothing();
            return;
        }
        out = new_array(0);
        for (i = 1; i <= n; i++) {
            int et1, ea1, eb1, et2, ea2, eb2;
            if (arr1) {
                index_value(t1, a1, b1, V_INT, i, 0, 1);
                et1 = vst[vsp - 1]; ea1 = vsa[vsp - 1];
                eb1 = vsb[vsp - 1]; vsp--;
            } else { et1 = t1; ea1 = a1; eb1 = b1; }
            if (arr2) {
                index_value(t2, a2, b2, V_INT, i, 0, 1);
                et2 = vst[vsp - 1]; ea2 = vsa[vsp - 1];
                eb2 = vsb[vsp - 1]; vsp--;
            } else { et2 = t2; ea2 = a2; eb2 = b2; }
            scalar_binop(bop, et1, ea1, eb1, et2, ea2, eb2);
            arr_push(out, vst[vsp - 1], vsa[vsp - 1],
                     vsb[vsp - 1]);
            vsp--;
        }
        push_val(V_ARR, out, 0);
        return;
    }
    scalar_binop(op, t1, a1, b1, t2, a2, b2);
}
