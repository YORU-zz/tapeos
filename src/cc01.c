/* cc01.c - CC: con_puts, con_putn, error, error_id, bget16, bput16, ,
   pool_add, pool_eq, pool_copy, new_type, init_types, ptr_type, ,
   array_type, func_type, type_size, is_ptr, is_array, is_func, ,
   is_struct, is_intkind, is_unsigned, is_long, is_float, ,
   is_wide, decay, base_type */
#include "cc.h"

void con_puts(char *s)
{
    while (*s) {
        pf_con_putc(*s & 255);
        s++;
    }
}

void con_putn(int n)
{
    char buf[8];
    int i;
    int neg;
    neg = 0;
    if (n < 0) {
        neg = 1;
        n = -n;
    }
    i = 0;
    if (n == 0)
        buf[i++] = '0';
    while (n > 0) {
        buf[i++] = '0' + (n % 10);
        n = n / 10;
    }
    if (neg)
        pf_con_putc('-');
    while (i > 0) {
        i--;
        pf_con_putc(buf[i]);
    }
}

/* At most 20 errors are reported; after that
   next_tok() yields EOF so parsing unwinds instead
   of cascading (or looping) forever. */
void error(char *msg)
{
    if (err_suppress || err_count >= 20)
        return;
    err_count++;
    con_puts("CC: ");
    con_putn(tok_line);
    con_puts(": ");
    con_puts(msg);
    pf_con_putc(13);
    pf_con_putc(10);
    if (err_count >= 20)
        con_puts("CC: too many errors\r\n");
}

void error_id(char *msg, char *id)
{
    if (err_suppress || err_count >= 20)
        return;
    err_count++;
    con_puts("CC: ");
    con_putn(tok_line);
    con_puts(": ");
    con_puts(msg);
    con_puts(id);
    pf_con_putc(13);
    pf_con_putc(10);
    if (err_count >= 20)
        con_puts("CC: too many errors\r\n");
}

int bget16(int region, int idx)
{
    return big_get(region, idx) | (big_get(region, idx + 1) << 8);
}

void bput16(int region, int idx, int v)
{
    big_put(region, idx, v & 255);
    big_put(region, idx + 1, (v >> 8) & 255);
}

int pool_add(char *s)
{
    int off;
    int i;
    off = pool_len;
    i = 0;
    while (s[i]) {
        if (pool_len >= pool_max - 1) {
            error("string pool full");
            return off;
        }
        big_put(RG_POOL, pool_len, s[i] & 255);
        pool_len++;
        i++;
    }
    big_put(RG_POOL, pool_len, 0);
    pool_len++;
    return off;
}

int pool_eq(int off, char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        if (big_get(RG_POOL, off + i) != (s[i] & 255))
            return 0;
        i++;
    }
    return big_get(RG_POOL, off + i) == 0;
}

void pool_copy(int off, char *dst)
{
    int i;
    i = 0;
    while (big_get(RG_POOL, off + i) != 0) {
        dst[i] = big_get(RG_POOL, off + i);
        i++;
    }
    dst[i] = 0;
}

int new_type(int kind, int base, int size, int count)
{
    int t;
    if (ntype >= MAXTYPE) {
        error("too many types");
        return 3;
    }
    t = ntype;
    ntype++;
    ty_kind[t] = kind;
    ty_base[t] = base;
    ty_size[t] = size;
    ty_count[t] = count;
    return t;
}

void init_types(void)
{
    ntype = 0;
    new_type(TY_VOID, 0, 0, 0);
    new_type(TY_CHAR, 0, 1, 0);
    new_type(TY_SHORT, 0, 2, 0);
    new_type(TY_INT, 0, 2, 0);
    new_type(TY_LONG, 0, 4, 0);
    new_type(TY_UCHAR, 0, 1, 0);
    new_type(TY_USHORT, 0, 2, 0);
    new_type(TY_UINT, 0, 2, 0);
    new_type(TY_ULONG, 0, 4, 0);
    new_type(TY_FLOAT, 0, 4, 0);
}

int ptr_type(int base)
{
    int i;
    i = 10;
    while (i < ntype) {
        if (ty_kind[i] == TY_PTR && ty_base[i] == base)
            return i;
        i++;
    }
    return new_type(TY_PTR, base, 2, 0);
}

int array_type(int base, int count)
{
    int sz;
    sz = ty_size[base] * count;
    return new_type(TY_ARRAY, base, sz, count);
}

int func_type(int base)
{
    int i;
    i = 10;
    while (i < ntype) {
        if (ty_kind[i] == TY_FUNC && ty_base[i] == base)
            return i;
        i++;
    }
    return new_type(TY_FUNC, base, 2, 0);
}

int type_size(int t)
{
    return ty_size[t];
}

int is_ptr(int t)
{
    return ty_kind[t] == TY_PTR;
}

int is_array(int t)
{
    return ty_kind[t] == TY_ARRAY;
}

int is_func(int t)
{
    return ty_kind[t] == TY_FUNC;
}

int is_struct(int t)
{
    return ty_kind[t] == TY_STRUCT || ty_kind[t] == TY_UNION;
}

int is_intkind(int t)
{
    int k;
    k = ty_kind[t];
    return k >= TY_CHAR && k <= TY_ULONG || k == TY_ENUM;
}

int is_unsigned(int t)
{
    int k;
    k = ty_kind[t];
    return k == TY_UCHAR || k == TY_USHORT ||
        k == TY_UINT || k == TY_ULONG;
}

int is_long(int t)
{
    return ty_kind[t] == TY_LONG || ty_kind[t] == TY_ULONG;
}

/* float and double are both IEEE754 single, carried
   in DE:HL exactly like long: is_wide is the
   transport test, is_long/is_float the semantic one */
int is_float(int t)
{
    return ty_kind[t] == TY_FLOAT;
}

int is_wide(int t)
{
    int k;
    k = ty_kind[t];
    return k == TY_LONG || k == TY_ULONG ||
        k == TY_FLOAT;
}

int decay(int t)
{
    if (ty_kind[t] == TY_ARRAY)
        return ptr_type(ty_base[t]);
    if (ty_kind[t] == TY_FUNC)
        return ptr_type(t);
    return t;
}

int base_type(int t)
{
    return ty_base[t];
}

