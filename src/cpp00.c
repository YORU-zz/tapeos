/* cpp00.c - CPP: globals, con_puts, con_putn,
   error, error_id, pool_add, pool_eq, pool_copy,
   is_alpha, is_digit, is_alnum, hex_val, str_eq,
   str_len, str_copy, find_macro, undef_macro,
   pp_putc, pp_puts.
   The support functions are the preprocessor's
   share of the old CC resident TUs (cc01/cc03/
   cc04), copied here so CPP stands alone: no
   GRAM/EMM big buffers, the macro string pool is
   a plain array in the program image. */
#include "cpp.h"

int nmacro;
int macro_name[MAXMACRO];
int macro_body[MAXMACRO];
int macro_nparam[MAXMACRO];
int macro_param[MAXMACRO * 4];
int cond_depth;
int cond_active[32];
int cond_taken[32];
int cond_else[32];
int in_comment;
char line_buf[512];
char inc_dir[64];
char exp_buf[1024];
char arg_buf[4][256];
char *if_ptr;
int pool_len;
int err_count;
char cpp_cur_file[64];
int cpp_cur_line;
int cpp_out_file;
unsigned int cpp_out_len;
int cpp_ninc;
char cpp_inc[CPP_MAXINC][64];
static char pool[CPP_POOL_MAX];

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

void con_putu(unsigned int n)
{
    char buf[8];
    int i;
    i = 0;
    if (n == 0)
        buf[i++] = '0';
    while (n > 0) {
        buf[i++] = '0' + (int)(n % 10);
        n = n / 10;
    }
    while (i > 0) {
        i--;
        pf_con_putc(buf[i]);
    }
}

/* At most 20 errors are reported.  Errors go to
   the console, never into the output file; in
   stdout mode they share the console with the
   data, so the exit code is the reliable signal
   there (the filter-command convention). */
static void error_head(void)
{
    con_puts("CPP: ");
    if (cpp_cur_file[0]) {
        con_puts(cpp_cur_file);
        pf_con_putc(':');
        con_putn(cpp_cur_line);
        con_puts(": ");
    }
}

void error(char *msg)
{
    if (err_count >= 20)
        return;
    err_count++;
    error_head();
    con_puts(msg);
    pf_con_putc(13);
    pf_con_putc(10);
    if (err_count >= 20)
        con_puts("CPP: too many errors\r\n");
}

void error_id(char *msg, char *id)
{
    if (err_count >= 20)
        return;
    err_count++;
    error_head();
    con_puts(msg);
    con_puts(id);
    pf_con_putc(13);
    pf_con_putc(10);
    if (err_count >= 20)
        con_puts("CPP: too many errors\r\n");
}

int pool_add(char *s)
{
    int off;
    int i;
    off = pool_len;
    i = 0;
    while (s[i]) {
        if (pool_len >= CPP_POOL_MAX - 1) {
            error("string pool full");
            return off;
        }
        pool[pool_len] = s[i];
        pool_len++;
        i++;
    }
    pool[pool_len] = 0;
    pool_len++;
    return off;
}

int pool_eq(int off, char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        if (pool[off + i] != s[i])
            return 0;
        i++;
    }
    return pool[off + i] == 0;
}

void pool_copy_lim(int off, char *dst, int lim)
{
    int i;
    i = 0;
    while (pool[off + i] != 0 && i < lim) {
        dst[i] = pool[off + i];
        i++;
    }
    dst[i] = 0;
}

int is_alpha(int c)
{
    return c >= 'a' && c <= 'z' ||
        c >= 'A' && c <= 'Z' || c == '_';
}

int is_digit(int c)
{
    return c >= '0' && c <= '9';
}

int is_alnum(int c)
{
    return is_alpha(c) || is_digit(c);
}

int hex_val(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

int str_eq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i])
            return 0;
        i++;
    }
    return a[i] == b[i];
}

int str_len(char *s)
{
    int i;
    i = 0;
    while (s[i])
        i++;
    return i;
}

void str_copy(char *dst, char *src)
{
    int i;
    i = 0;
    while (src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

int find_macro(char *name)
{
    int i;
    i = 0;
    while (i < nmacro) {
        if (pool_eq(macro_name[i], name))
            return i;
        i++;
    }
    return -1;
}

void undef_macro(char *name)
{
    int m;
    m = find_macro(name);
    if (m >= 0) {
        nmacro--;
        macro_name[m] = macro_name[nmacro];
        macro_body[m] = macro_body[nmacro];
        macro_nparam[m] = macro_nparam[nmacro];
        macro_param[m * 4] = macro_param[nmacro * 4];
        macro_param[m * 4 + 1] =
            macro_param[nmacro * 4 + 1];
        macro_param[m * 4 + 2] =
            macro_param[nmacro * 4 + 2];
        macro_param[m * 4 + 3] =
            macro_param[nmacro * 4 + 3];
    }
}

/* Output sink.  Inside CC this wrote into the
   RG_PP big buffer; as a command it streams to
   the output file (ALLOC/COMMIT, so far past the
   CFIO 2048-byte staging cap) or to the console
   when no output file was named. */
void pp_putc(int c)
{
    if (cpp_out_len < 65536)
        cpp_out_len++;
    if (cpp_out_file)
        pf_write_putc(c & 255);
    else
        pf_con_putc(c & 255);
}

void pp_puts(char *s)
{
    while (*s) {
        pp_putc(*s & 255);
        s++;
    }
}
