/* cc06.c - CC: if_primary, if_mul, if_add, if_cmp, if_expr, eval_if, ,
   cond_is_active, add_macro */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int pool_add(char *s);
int is_alpha(int c);
int is_digit(int c);
int is_alnum(int c);
int hex_val(int c);
int str_eq(char *a, char *b);
int find_macro(char *name);
void expand_text(char *s, int depth);
int if_expr(void);

int if_primary(void)
{
    int v;
    char id[64];
    while (*if_ptr == 32 || *if_ptr == 9)
        if_ptr++;
    if (*if_ptr == '(') {
        if_ptr++;
        v = if_expr();
        while (*if_ptr == 32)
            if_ptr++;
        if (*if_ptr == ')')
            if_ptr++;
        return v;
    }
    if (*if_ptr == '!') {
        if_ptr++;
        return !if_primary();
    }
    if (*if_ptr == '-') {
        if_ptr++;
        return -if_primary();
    }
    if (*if_ptr == '~') {
        if_ptr++;
        return ~if_primary();
    }
    if (is_digit(*if_ptr & 255)) {
        v = 0;
        if (if_ptr[0] == '0' && (if_ptr[1] == 'x' || if_ptr[1] == 'X')) {
            if_ptr += 2;
            while (hex_val(*if_ptr & 255) >= 0) {
                v = v * 16 + hex_val(*if_ptr & 255);
                if_ptr++;
            }
        } else {
            while (is_digit(*if_ptr & 255)) {
                v = v * 10 + *if_ptr - 48;
                if_ptr++;
            }
        }
        while (*if_ptr == 'u' || *if_ptr == 'U' ||
            *if_ptr == 'l' || *if_ptr == 'L')
            if_ptr++;
        return v;
    }
    if (is_alpha(*if_ptr & 255)) {
        int i;
        i = 0;
        while (is_alnum(*if_ptr & 255)) {
            if (i < 63)
                id[i++] = *if_ptr;
            if_ptr++;
        }
        id[i] = 0;
        if (str_eq(id, "defined")) {
            while (*if_ptr == 32)
                if_ptr++;
            if (*if_ptr == '(') {
                if_ptr++;
                while (*if_ptr == 32)
                    if_ptr++;
                i = 0;
                while (is_alnum(*if_ptr & 255)) {
                    if (i < 63)
                        id[i++] = *if_ptr;
                    if_ptr++;
                }
                id[i] = 0;
                while (*if_ptr == 32)
                    if_ptr++;
                if (*if_ptr == ')')
                    if_ptr++;
            } else {
                i = 0;
                while (is_alnum(*if_ptr & 255)) {
                    if (i < 63)
                        id[i++] = *if_ptr;
                    if_ptr++;
                }
                id[i] = 0;
            }
            return find_macro(id) >= 0;
        }
        return 0;
    }
    if (*if_ptr)
        if_ptr++;
    return 0;
}

int if_mul(void)
{
    int v;
    int r;
    v = if_primary();
    while (1) {
        while (*if_ptr == 32)
            if_ptr++;
        if (*if_ptr == '*') {
            if_ptr++;
            v = v * if_primary();
        } else if (*if_ptr == '/') {
            if_ptr++;
            r = if_primary();
            v = r ? v / r : 0;
        } else if (*if_ptr == '%') {
            if_ptr++;
            r = if_primary();
            v = r ? v % r : 0;
        } else
            return v;
    }
}

int if_add(void)
{
    int v;
    v = if_mul();
    while (1) {
        while (*if_ptr == 32)
            if_ptr++;
        if (*if_ptr == '+') {
            if_ptr++;
            v = v + if_mul();
        } else if (*if_ptr == '-') {
            if_ptr++;
            v = v - if_mul();
        } else
            return v;
    }
}

int if_cmp(void)
{
    int v;
    int r;
    v = if_add();
    while (1) {
        while (*if_ptr == 32)
            if_ptr++;
        if (if_ptr[0] == '<' && if_ptr[1] == '=') {
            if_ptr += 2; r = if_add(); v = v <= r;
        } else if (if_ptr[0] == '>' && if_ptr[1] == '=') {
            if_ptr += 2; r = if_add(); v = v >= r;
        } else if (if_ptr[0] == '=' && if_ptr[1] == '=') {
            if_ptr += 2; r = if_add(); v = v == r;
        } else if (if_ptr[0] == '!' && if_ptr[1] == '=') {
            if_ptr += 2; r = if_add(); v = v != r;
        } else if (*if_ptr == '<') {
            if_ptr++; r = if_add(); v = v < r;
        } else if (*if_ptr == '>') {
            if_ptr++; r = if_add(); v = v > r;
        } else
            return v;
    }
}

int if_expr(void)
{
    int v;
    v = if_cmp();
    while (1) {
        while (*if_ptr == 32)
            if_ptr++;
        if (if_ptr[0] == '&' && if_ptr[1] == '&') {
            if_ptr += 2;
            v = v && if_cmp();
        } else if (if_ptr[0] == '|' && if_ptr[1] == '|') {
            if_ptr += 2;
            v = v || if_cmp();
        } else if (*if_ptr == '&') {
            if_ptr++;
            v = v & if_cmp();
        } else if (*if_ptr == '|') {
            if_ptr++;
            v = v | if_cmp();
        } else if (*if_ptr == '^') {
            if_ptr++;
            v = v ^ if_cmp();
        } else
            return v;
    }
}

int eval_if(char *s)
{
    expand_text(s, 0);
    if_ptr = exp_buf;
    return if_expr();
}

int cond_is_active(void)
{
    int i;
    i = 0;
    while (i < cond_depth) {
        if (!cond_active[i])
            return 0;
        i++;
    }
    return 1;
}

void add_macro(char *name, char *body, int nparam)
{
    int m;
    m = find_macro(name);
    if (m < 0) {
        if (nmacro >= MAXMACRO) {
            error("too many macros");
            return;
        }
        m = nmacro;
        nmacro++;
        macro_name[m] = pool_add(name);
    }
    macro_body[m] = pool_add(body);
    macro_nparam[m] = nparam;
}

