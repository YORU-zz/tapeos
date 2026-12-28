/* cpp02.c - CPP (split out of CC 2026-12-17; was cc06.c): if_primary, if_mul, if_add, if_cmp, if_expr, eval_if, ,
   cond_is_active, add_macro */
#include "cpp.h"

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
    if (*if_ptr == '+') {
        if_ptr++;
        return if_primary();
    }
    if (*if_ptr == '\'') {
        /* character constant: 'a', '\n', '\x41',
           '\101'; a multi-character constant keeps
           the last character (implementation
           defined in ISO C; documented in cpp.md) */
        if_ptr++;
        v = 0;
        while (*if_ptr && *if_ptr != '\'') {
            if (*if_ptr == '\\') {
                if_ptr++;
                if (*if_ptr == 'n') v = 10;
                else if (*if_ptr == 't') v = 9;
                else if (*if_ptr == 'r') v = 13;
                else if (*if_ptr >= '0' &&
                    *if_ptr <= '7') {
                    v = *if_ptr - '0';
                    while (if_ptr[1] >= '0' &&
                        if_ptr[1] <= '7') {
                        if_ptr++;
                        v = v * 8 + *if_ptr - '0';
                    }
                }
                else if (*if_ptr == 'x' ||
                    *if_ptr == 'X') {
                    v = 0;
                    while (hex_val(if_ptr[1] & 255)
                        >= 0) {
                        if_ptr++;
                        v = v * 16 +
                            hex_val(*if_ptr & 255);
                    }
                } else
                    v = *if_ptr & 255;
                if (*if_ptr)
                    if_ptr++;
            } else {
                v = *if_ptr & 255;
                if_ptr++;
            }
        }
        if (*if_ptr == '\'')
            if_ptr++;
        return v;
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

/* shift level (B35): << and >> bind looser than
   + and - and tighter than the comparisons, as in
   C.  A shift count outside 0..15 yields 0 for <<
   and the sign fill for >>, instead of the
   undefined behaviour ISO C allows; the machine
   int is 16 bits. */
int if_shift(void)
{
    int v;
    int r;
    v = if_add();
    while (1) {
        while (*if_ptr == 32)
            if_ptr++;
        if (if_ptr[0] == '<' && if_ptr[1] == '<') {
            if_ptr += 2;
            r = if_add();
            v = (r < 0 || r > 15) ? 0 : v << r;
        } else if (if_ptr[0] == '>' &&
            if_ptr[1] == '>') {
            if_ptr += 2;
            r = if_add();
            if (r < 0)
                v = 0;
            else if (r > 15)
                v = v < 0 ? -1 : 0;
            else
                v = v >> r;
        } else
            return v;
    }
}

int if_cmp(void)
{
    int v;
    int r;
    v = if_shift();
    while (1) {
        while (*if_ptr == 32)
            if_ptr++;
        if (if_ptr[0] == '<' && if_ptr[1] == '=') {
            if_ptr += 2; r = if_shift(); v = v <= r;
        } else if (if_ptr[0] == '>' && if_ptr[1] == '=') {
            if_ptr += 2; r = if_shift(); v = v >= r;
        } else if (if_ptr[0] == '=' && if_ptr[1] == '=') {
            if_ptr += 2; r = if_shift(); v = v == r;
        } else if (if_ptr[0] == '!' && if_ptr[1] == '=') {
            if_ptr += 2; r = if_shift(); v = v != r;
        } else if (*if_ptr == '<') {
            if_ptr++; r = if_shift(); v = v < r;
        } else if (*if_ptr == '>') {
            if_ptr++; r = if_shift(); v = v > r;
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
    /* Resolve defined(NAME) / defined NAME before
       macro expansion: expanding first would
       replace a defined NAME by its body and the
       name would be lost (the in-CC preprocessor
       had this bug; defined(X) with X defined
       came out false).  Index arithmetic only:
       the pointer form miscompiled under CC
       itself (machine #if with any macro came
       out false while the host build was right). */
    char tmp[512];
    char id[64];
    int i;
    int j;
    int k;
    int paren;
    i = 0;
    j = 0;
    while (s[i] && j < 510) {
        if (!is_alpha(s[i] & 255)) {
            tmp[j] = s[i];
            j++;
            i++;
            continue;
        }
        k = 0;
        while (is_alnum(s[i] & 255)) {
            if (k < 63) {
                id[k] = s[i];
                k++;
            }
            tmp[j] = s[i];
            j++;
            i++;
        }
        id[k] = 0;
        if (!str_eq(id, "defined"))
            continue;
        j -= k;
        while (s[i] == 32 || s[i] == 9)
            i++;
        paren = s[i] == '(';
        if (paren)
            i++;
        while (s[i] == 32 || s[i] == 9)
            i++;
        k = 0;
        while (is_alnum(s[i] & 255)) {
            if (k < 63) {
                id[k] = s[i];
                k++;
            }
            i++;
        }
        id[k] = 0;
        while (s[i] == 32 || s[i] == 9)
            i++;
        if (paren && s[i] == ')')
            i++;
        if (find_macro(id) >= 0)
            tmp[j] = '1';
        else
            tmp[j] = '0';
        j++;
    }
    tmp[j] = 0;
    expand_text(tmp, 0);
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

