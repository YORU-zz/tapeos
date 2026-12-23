/* cc11.c - CC: parse_params, const_primary, const_mul, const_add, ,
   const_shift, const_cmp, const_bit, const_expr, scan_digits, ,
   scan_number */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
void error_id(char *msg, char *id);
int ptr_type(int base);
int find_sym(char *name);
void next_tok(void);
int accept(int t);
void expect(int t, char *msg);
int tok_is(char *s);
void str_copy(char *dst, char *src);
int is_type_start(void);
void save_decl_flags(int *save);
void restore_decl_flags(int *save);
int parse_type(int *unused);
int parse_declarator(int basetype, char *name, int abstract_ok);
void copy_param_name(char *dst, char *src);
int const_expr(void);

int parse_params(int *param_types, char *param_names,
    int *is_variadic)
{
    int n;
    int save[3];
    save_decl_flags(save);
    param_depth++;
    n = 0;
    *is_variadic = 0;
    if (tok == ')') {
        restore_decl_flags(save);
        param_depth--;
        return 0;
    }
    if (tok_is("void")) {
        int save_pos;
        save_pos = pp_pos;
        next_tok();
        if (tok == ')') {
            restore_decl_flags(save);
            param_depth--;
            return 0;
        }
        pp_pos = save_pos;
        tok = TK_ID;
        str_copy(tok_id, "void");
    }
    while (1) {
        int bt;
        int t;
        char name[64];
        if (tok == TK_ELLIPSIS) {
            *is_variadic = 1;
            next_tok();
            break;
        }
        bt = parse_type(0);
        if (bt < 0) {
            /* K&R style name only */
            if (tok == TK_ID) {
                if (n < 16) {
                    param_types[n] = 3;
                    copy_param_name(param_names + n * 16,
                        tok_id);
                    n++;
                }
                next_tok();
            } else {
                error("bad parameter");
                next_tok();
            }
        } else {
            name[0] = 0;
            t = parse_declarator(bt, name, 1);
            if (ty_kind[t] == TY_ARRAY)
                t = ptr_type(ty_base[t]);
            if (ty_kind[t] == TY_FUNC)
                t = ptr_type(t);
            if (n < 16) {
                param_types[n] = t;
                copy_param_name(param_names + n * 16, name);
                n++;
            }
        }
        if (!accept(','))
            break;
    }
    restore_decl_flags(save);
    param_depth--;
    return n;
}

/* constant expression (no code generation) */
int const_primary(void)
{
    int v;
    if (tok == TK_NUM) {
        if (tok_isfloat)
            error("float literal in constant expression");
        v = tok_val;
        next_tok();
        return v;
    }
    if (tok == TK_ID) {
        int s;
        s = find_sym(tok_id);
        if (s >= 0 && sym_kind[s] == SY_ENUMC) {
            v = sym_val[s];
            next_tok();
            return v;
        }
        error_id("not constant: ", tok_id);
        next_tok();
        return 0;
    }
    if (accept('(')) {
        if (is_type_start()) {
            int bt;
            char name[64];
            int save[3];
            save_decl_flags(save);
            bt = parse_type(0);
            bt = parse_declarator(bt, name, 1);
            restore_decl_flags(save);
            expect(')', "expected ) in cast");
            return const_primary();
        }
        v = const_expr();
        expect(')', "expected )");
        return v;
    }
    if (accept('-'))
        return -const_primary();
    if (accept('+'))
        return const_primary();
    if (accept('!'))
        return !const_primary();
    if (accept('~'))
        return ~const_primary();
    if (tok_is("sizeof")) {
        int t;
        next_tok();
        expect('(', "sizeof needs (");
        if (is_type_start()) {
            char name[64];
            int save[3];
            save_decl_flags(save);
            t = parse_type(0);
            t = parse_declarator(t, name, 1);
            restore_decl_flags(save);
        } else {
            error("sizeof expr in constant");
            t = 3;
            while (tok != ')' && tok != TK_EOF)
                next_tok();
        }
        expect(')', "expected )");
        return ty_size[t];
    }
    error("expected constant");
    next_tok();
    return 0;
}

int const_mul(void)
{
    int v;
    int r;
    v = const_primary();
    while (tok == '*' || tok == '/' || tok == '%') {
        int op;
        op = tok;
        next_tok();
        r = const_primary();
        if (op == '*') v = v * r;
        else if (op == '/') v = r ? v / r : 0;
        else v = r ? v % r : 0;
    }
    return v;
}

int const_add(void)
{
    int v;
    int r;
    v = const_mul();
    while (tok == '+' || tok == '-') {
        int op;
        op = tok;
        next_tok();
        r = const_mul();
        v = op == '+' ? v + r : v - r;
    }
    return v;
}

int const_shift(void)
{
    int v;
    int r;
    v = const_add();
    while (tok == TK_SHL || tok == TK_SHR) {
        int op;
        op = tok;
        next_tok();
        r = const_add();
        v = op == TK_SHL ? v << r : v >> r;
    }
    return v;
}

int const_cmp(void)
{
    int v;
    int r;
    v = const_shift();
    while (tok == '<' || tok == '>' || tok == TK_LE ||
        tok == TK_GE || tok == TK_EQ || tok == TK_NE) {
        int op;
        op = tok;
        next_tok();
        r = const_shift();
        if (op == '<') v = v < r;
        else if (op == '>') v = v > r;
        else if (op == TK_LE) v = v <= r;
        else if (op == TK_GE) v = v >= r;
        else if (op == TK_EQ) v = v == r;
        else v = v != r;
    }
    return v;
}

int const_bit(void)
{
    int v;
    int r;
    v = const_cmp();
    while (tok == '&' || tok == '^' || tok == '|') {
        int op;
        op = tok;
        next_tok();
        r = const_cmp();
        if (op == '&') v = v & r;
        else if (op == '^') v = v ^ r;
        else v = v | r;
    }
    return v;
}

int const_expr(void)
{
    int v;
    int r;
    v = const_bit();
    while (tok == TK_AND || tok == TK_OR) {
        int op;
        op = tok;
        next_tok();
        r = const_bit();
        v = op == TK_AND ? (v && r) : (v || r);
    }
    if (accept('?')) {
        int a;
        int b;
        a = const_expr();
        expect(':', "expected :");
        b = const_expr();
        return v ? a : b;
    }
    return v;
}


/* ---- numeric literals, including float ----
   scan_number lives here, not in the resident
   lexer, to keep the resident image small;
   next_tok calls it for a digit start (dot=0) or
   a '.' already consumed and followed by a digit
   (dot=1).  Float literals convert to IEEE754
   single bits in tok_val (lo) / tok_val_hi (hi)
   with tok_isfloat set; the conversion itself is
   in cc20.c (dec_to_float) for TU size limits. */

int pp_getc(void);
int pp_peek(void);
int is_digit(int c);
int hex_val(int c);
void num_accum(int base, int digit);
void dec_to_float(char *s);

int scan_digits(int i)
{
    while (is_digit(pp_peek())) {
        if (i < 250)
            tok_str[i++] = pp_getc();
        else {
            pp_getc();
            error("number too long");
        }
    }
    return i;
}

void scan_number(int dot)
{
    int i;
    int c;
    int isfloat;
    int base;
    int hexdone;
    int ndig;
    i = 0;
    isfloat = dot;
    hexdone = 0;
    base = 10;
    if (dot) {
        tok_str[i++] = '.';
    } else if (pp_peek() == '0') {
        tok_str[i++] = pp_getc();
        if (pp_peek() == 'x' || pp_peek() == 'X') {
            pp_getc();
            base = 16;
            hexdone = 1;
            num_lo = 0;
            num_hi = 0;
            while (hex_val(pp_peek()) >= 0)
                num_accum(16, hex_val(pp_getc()));
        }
    }
    if (!hexdone) {
        i = scan_digits(i);
        if (!dot && pp_peek() == '.') {
            tok_str[i++] = pp_getc();
            isfloat = 1;
            i = scan_digits(i);
        }
        c = pp_peek();
        if (c == 'e' || c == 'E') {
            tok_str[i++] = pp_getc();
            isfloat = 1;
            c = pp_peek();
            if (c == '+' || c == '-')
                tok_str[i++] = pp_getc();
            ndig = i;
            i = scan_digits(i);
            if (i == ndig)
                error("bad float literal");
        }
        c = pp_peek();
        if (c == 'f' || c == 'F') {
            pp_getc();
            isfloat = 1;
        } else if ((c == 'l' || c == 'L') && isfloat) {
            pp_getc();
        }
        tok_str[i] = 0;
        if (isfloat) {
            dec_to_float(tok_str);
            tok_val = num_lo;
            tok_val_hi = num_hi;
            tok_islong = 0;
            tok_isuns = 0;
            tok_isfloat = 1;
            tok = TK_NUM;
            return;
        }
        if (tok_str[0] == '0' && i > 1)
            base = 8;
        num_lo = 0;
        num_hi = 0;
        i = 0;
        ndig = 0;
        while (tok_str[i]) {
            if (base == 8 && tok_str[i] > '7' &&
                !ndig) {
                error("bad octal literal");
                ndig = 1;
            }
            num_accum(base, tok_str[i] - '0');
            i++;
        }
    }
    tok_val = num_lo;
    tok_val_hi = num_hi;
    tok_islong = 0;
    tok_isuns = 0;
    c = pp_peek();
    while (c == 'u' || c == 'U' || c == 'l' ||
        c == 'L') {
        if (c == 'u' || c == 'U')
            tok_isuns = 1;
        else
            tok_islong = 1;
        pp_getc();
        c = pp_peek();
    }
    if (tok_val_hi != 0)
        tok_islong = 1;
    else if (!tok_isuns && base == 10 &&
        num_lo > 32767)
        tok_islong = 1;
    else if (!tok_islong && base != 10 &&
        num_lo > 32767)
        tok_isuns = 1;
    tok = TK_NUM;
}
