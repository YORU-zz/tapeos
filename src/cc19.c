/* cc19.c - CC: binop_code, emit_binop_int, is_compare, parse_level, ,
   trial_parse, int_to_float_bits, float_sat, ,
   float_to_int_bits, float_const_convert */
#include "cc.h"

/* defined in other TUs (or below) */
void emit(int b);
void emit_call_name(char *name);
int unary_expr(void);
void emit_sbc_hl_de(void);
int bin_expr(int level);
int assign_expr(void);

/* binary operators */
int binop_code(int op, int uns)
{
    int code;
    code = 0;
    if (op == '+') code = 0;
    else if (op == '-') code = 1;
    else if (op == '*') code = 2;
    else if (op == '/') code = 3;
    else if (op == '%') code = 4;
    else if (op == TK_EQ) code = 5;
    else if (op == TK_NE) code = 6;
    else if (op == '<') code = 7;
    else if (op == TK_LE) code = 8;
    else if (op == '>') code = 9;
    else if (op == TK_GE) code = 10;
    else if (op == TK_SHL) code = 11;
    else if (op == TK_SHR) code = 12;
    else if (op == '&') code = 13;
    else if (op == '|') code = 14;
    else if (op == '^') code = 15;
    if (uns && (code == 3 || code == 4 || code == 7 ||
        code == 8 || code == 9 || code == 10 ||
        code == 12))
        code += 16;
    return code;
}

void emit_binop_int(int op, int uns)
{
    /* HL = left, DE = right */
    if (op == '+') {
        emit(0x19);
    } else if (op == '-') {
        emit_sbc_hl_de();
    } else if (op == '*') {
        emit_call_name("__mul");
    } else if (op == '/') {
        emit_call_name(uns ? "__udiv" : "__div");
    } else if (op == '%') {
        emit_call_name(uns ? "__umod" : "__mod");
    } else if (op == TK_SHL) {
        emit_call_name("__shl");
    } else if (op == TK_SHR) {
        emit_call_name(uns ? "__ushr" : "__shr");
    } else if (op == '&') {
        emit_call_name("__and");
    } else if (op == '|') {
        emit_call_name("__or");
    } else if (op == '^') {
        emit_call_name("__xor");
    } else if (op == TK_EQ) {
        emit_call_name("__eq");
    } else if (op == TK_NE) {
        emit_call_name("__ne");
    } else if (op == '<') {
        emit_call_name(uns ? "__ult" : "__lt");
    } else if (op == TK_LE) {
        emit_call_name(uns ? "__ule" : "__le");
    } else if (op == '>') {
        emit_call_name(uns ? "__ugt" : "__gt");
    } else if (op == TK_GE) {
        emit_call_name(uns ? "__uge" : "__ge");
    }
}

int is_compare(int op)
{
    return op == TK_EQ || op == TK_NE || op == '<' ||
        op == '>' || op == TK_LE || op == TK_GE;
}

void parse_level(int level)
{
    if (level == 0) unary_expr();
    else if (level >= 1 && level <= 8) bin_expr(level);
    else assign_expr();
}

/* Parse the right operand with code generation off
   to see whether it is a simple primary / constant
   (then it can be loaded straight into DE) and
   whether it is pure (then it may be evaluated
   before a pending left operand). Tokens are left
   consumed past the operand; the caller either uses
   the trial result or rescans from a saved position.
   Errors are suppressed: a rescan reports them. */
int trial_parse(int level, int *impure)
{
    int save_impure;
    int save_suppress;
    save_impure = e_impure;
    save_suppress = err_suppress;
    gen_off++;
    err_suppress = 1;
    parse_level(level);
    gen_off--;
    err_suppress = save_suppress;
    *impure = e_impure != save_impure;
    e_impure = save_impure;
    return e_simple;
}

/* compile-time int<->float literal conversion
   for global initializers (cc12.c); the big-
   integer helpers are in cc20.c.  Split across
   TUs for the relocation limit. */
void fbig_from32(int *b, int lo, int hi);
void fbits_round(int *b, int k, int sticky);

/* integer literal (lo/hi bit patterns) to float
   bits in num_lo/num_hi */
void int_to_float_bits(int lo, int hi, int uns)
{
    int b[40];
    int sign;
    int nlo;
    sign = 0;
    if (!uns && (hi & (1 << 15))) {
        sign = 1;
        nlo = -lo;
        hi = -hi - (nlo != 0 ? 1 : 0);
        lo = nlo;
    }
    fbig_from32(b, lo, hi);
    fbits_round(b, 0, 0);
    if (sign)
        num_hi = num_hi ^ (1 << 15);
}

void float_sat(int sign, int uns)
{
    if (sign && !uns) {
        num_lo = 0;
        num_hi = 1 << 15;
    } else if (sign) {
        num_lo = 0;
        num_hi = 0;
    } else if (uns) {
        num_lo = -1;
        num_hi = -1;
    } else {
        num_lo = -1;
        num_hi = 32767;
    }
}

/* float bits to integer bit patterns in
   num_lo/num_hi, truncating toward zero and
   saturating on overflow (inf/nan included) */
void float_to_int_bits(int lo, int hi, int uns)
{
    int b[40];
    int sign;
    int expf;
    int e;
    int shift;
    int i;
    int carry;
    int newcarry;
    int ovf;
    int rlo;
    int rhi;
    int nlo;
    sign = (hi & (1 << 15)) != 0;
    expf = (hi >> 7) & 255;
    if (expf == 255) {
        float_sat(sign, uns);
        return;
    }
    e = expf - 127;
    if (expf == 0 || e < 0) {
        num_lo = 0;
        num_hi = 0;
        return;
    }
    fbig_from32(b, lo, hi & 127);
    b[2] = b[2] | 128;
    shift = e - 23;
    while (shift > 0) {
        carry = 0;
        i = 0;
        while (i < 40) {
            newcarry = (b[i] >> 7) & 1;
            b[i] = ((b[i] << 1) & 255) | carry;
            carry = newcarry;
            i++;
        }
        shift--;
    }
    while (shift < 0) {
        carry = 0;
        i = 39;
        while (i >= 0) {
            newcarry = b[i] & 1;
            b[i] = (b[i] >> 1) | (carry << 7);
            carry = newcarry;
            i--;
        }
        shift++;
    }
    ovf = 0;
    i = 4;
    while (i < 40) {
        if (b[i])
            ovf = 1;
        i++;
    }
    if (!uns && b[3] >= 128 &&
        !(sign && b[3] == 128 && b[0] == 0 &&
        b[1] == 0 && b[2] == 0))
        ovf = 1;
    if (ovf) {
        float_sat(sign, uns);
        return;
    }
    rlo = b[0] | (b[1] << 8);
    rhi = b[2] | (b[3] << 8);
    if (sign) {
        nlo = -rlo;
        rhi = -rhi - (nlo != 0 ? 1 : 0);
        rlo = nlo;
    }
    num_lo = rlo;
    num_hi = rhi;
}

/* compile-time literal conversion for global
   initializers: mode 0 int->float, 1 float->int;
   result bit patterns in num_lo/num_hi */
void float_const_convert(int mode, int lo, int hi,
    int uns)
{
    if (mode == 0)
        int_to_float_bits(lo, hi, uns);
    else
        float_to_int_bits(lo, hi, uns);
}

