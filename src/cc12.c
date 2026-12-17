/* cc12.c - CC: data_add_bytes, skip_init_expr, ,
   global_init_inner, global_init */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
void error_id(char *msg, char *id);
int is_ptr(int t);
int is_struct(int t);
int find_sym(char *name);
int add_sym(char *name, int type, int kind, int scope);
int find_field(int sid, char *name);
void add_reloc(int off, int sym, int add, int kind);
int data_add(int b);
void next_tok(void);
int accept(int t);
void expect(int t, char *msg);
int tok_is(char *s);
int is_type_start(void);
void save_decl_flags(int *save);
void restore_decl_flags(int *save);
int parse_type(int *unused);
int parse_declarator(int basetype, char *name, int abstract_ok);
int const_expr(void);
int is_intkind(int t);
int is_unsigned(int t);
void float_const_convert(int mode, int lo, int hi,
    int uns);
int global_init(int t);
int global_init_inner(int t, int bt);
int global_init(int t);

void data_add_bytes(int lo, int hi, int size)
{
    data_add(lo & 255);
    if (size >= 2)
        data_add((lo >> 8) & 255);
    if (size >= 4) {
        data_add(hi & 255);
        data_add((hi >> 8) & 255);
    }
}

/* skip the rest of a rejected initializer
   expression, stopping at the , } or ; that ends
   it (nested parentheses/brackets do not count) */
void skip_init_expr(void)
{
    int depth;
    depth = 0;
    while (tok != TK_EOF) {
        if (depth == 0 && (tok == ',' || tok == '}' ||
            tok == ';'))
            return;
        if (tok == '(' || tok == '[' || tok == '{')
            depth++;
        if (tok == ')' || tok == ']' || tok == '}')
            depth--;
        next_tok();
    }
}

/* global initializer: emit into data at current
   data_len; returns bytes emitted. Type may be array
   with unknown size (count -1): caller fixes size.
   bt is the cast type when the initializer was
   written with a cast, else -1; it only matters
   for float literal conversion. */
int global_init_inner(int t, int bt)
{
    int start;
    int i;
    int n;
    start = data_len;
    if (ty_kind[t] == TY_ARRAY && ty_base[t] >= 0 &&
        ty_kind[ty_base[t]] == TY_CHAR && tok == TK_STR) {
        i = 0;
        while (i < tok_str_len) {
            if (ty_count[t] < 0 || i < ty_count[t])
                data_add(tok_str[i] & 255);
            i++;
        }
        if (ty_count[t] < 0 || i < ty_count[t])
            data_add(0);
        while (ty_count[t] > 0 &&
            data_len - start < ty_count[t])
            data_add(0);
        next_tok();
        return data_len - start;
    }
    if (accept('{')) {
        if (ty_kind[t] == TY_ARRAY) {
            n = 0;
            while (tok != '}' && tok != TK_EOF) {
                global_init(ty_base[t]);
                n++;
                if (!accept(','))
                    break;
                if (tok == '}')
                    break;
            }
            expect('}', "expected }");
            if (ty_count[t] > 0) {
                while (n < ty_count[t]) {
                    int j;
                    j = 0;
                    while (j < ty_size[ty_base[t]]) {
                        data_add(0);
                        j++;
                    }
                    n++;
                }
            }
            return data_len - start;
        }
        if (is_struct(t)) {
            int sid;
            int f;
            sid = ty_count[t];
            f = st_fstart[sid];
            while (tok != '}' && tok != TK_EOF &&
                f < st_fstart[sid] + st_fcount[sid]) {
                int pad;
                pad = fld_off[f] - (data_len - start);
                while (pad > 0) {
                    data_add(0);
                    pad--;
                }
                if (fld_bit[f] >= 0) {
                    /* bitfield init: accumulate into unit */
                    int v;
                    int bitpos;
                    int width;
                    int unit_off;
                    v = const_expr();
                    bitpos = fld_bit[f] % 16;
                    width = fld_bit[f] / 16;
                    unit_off = start + fld_off[f];
                    while (data_len < unit_off + 2)
                        data_add(0);
                    {
                        int unit;
                        unit = big_get(RG_DATA, unit_off) |
                            (big_get(RG_DATA, unit_off + 1) << 8);
                        unit = unit | ((v & ((1 << width) - 1)) << bitpos);
                        big_put(RG_DATA, unit_off, unit & 255);
                        big_put(RG_DATA, unit_off + 1,
                            (unit >> 8) & 255);
                    }
                } else {
                    global_init(fld_type[f]);
                }
                f++;
                if (!accept(','))
                    break;
                if (tok == '}')
                    break;
            }
            expect('}', "expected }");
            while (data_len - start < ty_size[t])
                data_add(0);
            return data_len - start;
        }
        global_init(t);
        expect('}', "expected }");
        return data_len - start;
    }
    /* scalar */
    if (tok == '(') {
        /* cast, or a parenthesized literal */
        int save_pos;
        int save_line;
        save_pos = tok_pos;
        save_line = tok_line;
        next_tok();
        if (is_type_start()) {
            char name[64];
            int nbt;
            int save[3];
            save_decl_flags(save);
            nbt = parse_type(0);
            nbt = parse_declarator(nbt, name, 1);
            restore_decl_flags(save);
            expect(')', "expected ) in cast");
            return global_init_inner(t, nbt);
        }
        pp_pos = save_pos;
        cur_line = save_line;
        next_tok();
        /* A parenthesized initializer only stands
           alone when nothing follows the closing
           paren.  If a binary operator follows, as
           in (8) * (8), the whole thing is a
           constant expression: recursing here would
           emit the parenthesized part and leave the
           operator unconsumed, which hung the
           declaration parser.  Scan to the matching
           paren to decide, then rewind either way. */
        {
            int depth;
            int cont;
            depth = 0;
            do {
                if (tok == '(')
                    depth++;
                else if (tok == ')')
                    depth--;
                next_tok();
            } while (depth > 0 && tok != TK_EOF);
            cont = tok == '*' || tok == '/' ||
                tok == '%' || tok == '+' ||
                tok == '-' || tok == '<' ||
                tok == '>' || tok == '&' ||
                tok == '^' || tok == '|' ||
                tok == '?' || tok == TK_SHL ||
                tok == TK_SHR || tok == TK_LE ||
                tok == TK_GE || tok == TK_EQ ||
                tok == TK_NE || tok == TK_AND ||
                tok == TK_OR;
            pp_pos = save_pos;
            cur_line = save_line;
            next_tok();
            if (!cont) {
                int n;
                accept('(');
                n = global_init_inner(t, bt);
                expect(')', "expected )");
                return n;
            }
        }
    }
    {
        /* literal initializer, optionally signed.
           Taken over only for a float target, a
           float literal, or a 4-byte target; other
           integer literals fall through to
           const_expr so 1+2 and friends still work.
           A literal followed by an operator is
           likewise handed back, except for float,
           where it is rejected as non-literal. */
        int save_pos;
        int save_line;
        int neg;
        save_pos = tok_pos;
        save_line = tok_line;
        neg = 0;
        if (tok == '-' || tok == '+') {
            neg = tok == '-';
            next_tok();
        }
        if (tok == TK_NUM &&
            (ty_kind[t] == TY_FLOAT || tok_isfloat ||
            ty_size[t] == 4)) {
            int lo;
            int hi;
            int isuns;
            int isfloat;
            lo = tok_val;
            hi = tok_val_hi;
            isuns = tok_isuns;
            isfloat = tok_isfloat;
            next_tok();
            if (tok != ',' && tok != '}' && tok != ';' &&
                tok != ')' && tok != ']' && tok != ':') {
                if (ty_kind[t] != TY_FLOAT && !isfloat) {
                    pp_pos = save_pos;
                    cur_line = save_line;
                    next_tok();
                } else {
                    error(ty_kind[t] == TY_FLOAT ?
                        "float initializer must be constant" :
                        "float initializer for integer");
                    skip_init_expr();
                    data_add_bytes(0, 0, ty_size[t]);
                    return ty_size[t];
                }
            } else if (isfloat) {
                if (neg)
                    hi = hi ^ (1 << 15);
                if (ty_kind[t] == TY_FLOAT) {
                    if (bt >= 0 && is_intkind(bt)) {
                        /* (int)1.5 into float: truncate
                           first, then convert back */
                        float_const_convert(1, lo, hi,
                            is_unsigned(bt));
                        float_const_convert(0, num_lo,
                            num_hi, is_unsigned(bt));
                        data_add_bytes(num_lo, num_hi, 4);
                    } else {
                        data_add_bytes(lo, hi, 4);
                    }
                    return 4;
                }
                if (bt < 0) {
                    error("float initializer for integer");
                    data_add_bytes(0, 0, ty_size[t]);
                    return ty_size[t];
                }
                float_const_convert(1, lo, hi,
                    is_unsigned(t) || is_ptr(t));
                data_add_bytes(num_lo, num_hi,
                    ty_size[t]);
                return ty_size[t];
            } else if (ty_kind[t] == TY_FLOAT) {
                float_const_convert(0, lo, hi,
                    isuns || neg);
                if (neg && (num_lo || num_hi))
                    num_hi = num_hi ^ (1 << 15);
                data_add_bytes(num_lo, num_hi, 4);
                return 4;
            } else {
                /* long literal, possibly negated: keep
                   the full 32-bit pattern */
                if (neg) {
                    int nlo;
                    nlo = -lo;
                    hi = -hi - (nlo != 0 ? 1 : 0);
                    lo = nlo;
                }
                data_add_bytes(lo, hi, 4);
                return 4;
            }
        } else {
            pp_pos = save_pos;
            cur_line = save_line;
            next_tok();
        }
    }
    if (ty_kind[t] == TY_FLOAT) {
        error("float initializer must be constant");
        skip_init_expr();
        data_add_bytes(0, 0, 4);
        return 4;
    }
    if (is_ptr(t) || ty_kind[t] == TY_INT ||
        ty_kind[t] == TY_UINT) {
        if (tok == TK_STR) {
            int soff;
            int j;
            soff = pool_len;
            j = 0;
            while (j < tok_str_len) {
                big_put(RG_POOL, pool_len, tok_str[j] & 255);
                pool_len++;
                j++;
            }
            big_put(RG_POOL, pool_len, 0);
            pool_len++;
            data_add(0);
            data_add(0);
            if (npend < 64) {
                pend_off[npend] = start;
                pend_pool[npend] = soff;
                pend_len[npend] = tok_str_len;
                npend++;
            }
            next_tok();
            return 2;
        }
        if (tok == '&' || (tok == TK_ID &&
            !tok_is("sizeof") &&
            !(find_sym(tok_id) >= 0 &&
            sym_kind[find_sym(tok_id)] == SY_ENUMC))) {
            int s;
            int add;
            int scale;
            accept('&');
            if (tok != TK_ID) {
                error("bad address initializer");
                return 2;
            }
            s = find_sym(tok_id);
            if (s < 0) {
                s = add_sym(tok_id, 3, SY_GLOBAL, 0);
                sym_flags[s] = SF_EXTERN;
            }
            next_tok();
            add = 0;
            scale = 1;
            if (ty_kind[sym_type[s]] == TY_ARRAY)
                scale = ty_size[ty_base[sym_type[s]]];
            while (1) {
                if (accept('[')) {
                    add += const_expr() * scale;
                    expect(']', "expected ]");
                } else if (accept('.')) {
                    if (is_struct(sym_type[s]) &&
                        tok == TK_ID) {
                        int f;
                        f = find_field(
                            ty_count[sym_type[s]], tok_id);
                        if (f >= 0)
                            add += fld_off[f];
                        else
                            error_id("no such member: ",
                                tok_id);
                        next_tok();
                    } else {
                        error("bad member initializer");
                        next_tok();
                    }
                } else if (accept('+')) {
                    add += const_expr() * scale;
                } else if (accept('-')) {
                    add -= const_expr() * scale;
                } else
                    break;
            }
            data_add(0);
            data_add(0);
            add_reloc(-(start + 1), s, add, 68);
            return 2;
        }
    }
    {
        int v;
        v = const_expr();
        if (ty_size[t] == 1) {
            data_add(v & 255);
            return 1;
        }
        if (ty_size[t] == 4) {
            data_add(v & 255);
            data_add((v >> 8) & 255);
            data_add(v < 0 ? 255 : 0);
            data_add(v < 0 ? 255 : 0);
            return 4;
        }
        data_add(v & 255);
        data_add((v >> 8) & 255);
        return 2;
    }
}

int global_init(int t)
{
    return global_init_inner(t, -1);
}
