/* cc03.c - CC: emit_reloc, emit_label_ref, emit_call_sym, ,
   emit_call_name, data_add, data_add_str, pp_getc, pp_peek, is_alpha, ,
   is_digit, is_alnum, hex_val, escape_val, num_accum */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int func_type(int base);
int find_sym(char *name);
int add_sym(char *name, int type, int kind, int scope);
void add_reloc(int off, int sym, int add, int kind);
void emit(int b);
void emit16(int v);

void emit_reloc(int sym, int add)
{
    add_reloc(code_len, sym, add, 65);
    emit16(0);
}

void emit_label_ref(int lab)
{
    add_reloc(code_len, -lab - 1, 0, 65);
    emit16(0);
}

void emit_call_sym(int sym)
{
    emit(0xCD);
    emit_reloc(sym, 0);
}

void emit_call_name(char *name)
{
    int s;
    s = find_sym(name);
    if (s < 0) {
        s = add_sym(name, func_type(3), SY_FUNC, 0);
        sym_flags[s] = SF_EXTERN;
    }
    emit_call_sym(s);
}

int data_add(int b)
{
    if (gen_off)
        return data_len;
    int off;
    if (data_len >= data_max) {
        error("data too big");
        return 0;
    }
    off = data_len;
    big_put(RG_DATA, data_len, b & 255);
    data_len++;
    return off;
}

int data_add_str(int off, int len)
{
    int start;
    int i;
    start = data_len;
    i = 0;
    while (i < len) {
        data_add(big_get(RG_POOL, off + i));
        i++;
    }
    data_add(0);
    return start;
}

/* ---- lexer over preprocessed text ---- */
int pp_getc(void)
{
    int c;
    if (pp_pos >= pp_len)
        return -1;
    c = big_get(RG_PP, pp_pos);
    pp_pos++;
    if (c == 10)
        cur_line++;
    return c;
}

int pp_peek(void)
{
    if (pp_pos >= pp_len)
        return -1;
    return big_get(RG_PP, pp_pos);
}

int is_alpha(int c)
{
    return c >= 65 && c <= 90 || c >= 97 && c <= 122 || c == 95;
}

int is_digit(int c)
{
    return c >= 48 && c <= 57;
}

int is_alnum(int c)
{
    return is_alpha(c) || is_digit(c);
}

int hex_val(int c)
{
    if (c >= 48 && c <= 57)
        return c - 48;
    if (c >= 65 && c <= 70)
        return c - 55;
    if (c >= 97 && c <= 102)
        return c - 87;
    return -1;
}

int escape_val(void)
{
    int c;
    int v;
    int n;
    c = pp_getc();
    if (c == 'n') return 10;
    if (c == 't') return 9;
    if (c == 'r') return 13;
    if (c == '0' || c == '1' || c == '2' || c == '3' ||
        c == '4' || c == '5' || c == '6' || c == '7') {
        v = c - 48;
        n = 0;
        while (n < 2) {
            c = pp_peek();
            if (c < 48 || c > 55)
                break;
            pp_getc();
            v = v * 8 + c - 48;
            n++;
        }
        return v & 255;
    }
    if (c == 'x') {
        v = 0;
        while (hex_val(pp_peek()) >= 0)
            v = v * 16 + hex_val(pp_getc());
        return v & 255;
    }
    if (c < 0)
        return 0;
    return c;
}

/* accumulate a 32-bit literal in num_hi:num_lo using
   only 16-bit arithmetic (the compiler's own int is
   16-bit when it runs on TOS) */
void num_accum(int base, int digit)
{
    unsigned int t0;
    unsigned int t1;
    unsigned int carry;
    t0 = (num_lo & 255) * base + digit;
    carry = t0 / 256;
    t1 = (num_lo / 256) * base + carry;
    carry = t1 / 256;
    num_lo = ((t1 & 255) * 256 + (t0 & 255)) & 65535;
    num_hi = (num_hi * base + carry) & 65535;
}

