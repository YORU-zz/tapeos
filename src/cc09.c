/* cc09.c - CC: finalize_strings, is_type_keyword, is_type_start, ,
   align_up, type_align, save_decl_flags, restore_decl_flags, ,
   parse_struct_fields, parse_enum */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int pool_add(char *s);
int new_type(int kind, int base, int size, int count);
int find_sym(char *name);
int add_sym(char *name, int type, int kind, int scope);
void add_reloc(int off, int sym, int add, int kind);
int data_add(int b);
void next_tok(void);
int accept(int t);
void expect(int t, char *msg);
int str_eq(char *a, char *b);
void str_copy(char *dst, char *src);
int parse_type(int *unused);
int parse_declarator(int basetype, char *name, int abstract_ok);
int const_expr(void);

void finalize_strings(void)
{
    int i;
    i = 0;
    while (i < npend) {
        int str_off;
        int j;
        str_off = data_len;
        j = 0;
        while (j < pend_len[i]) {
            data_add(big_get(RG_POOL, pend_pool[i] + j));
            j++;
        }
        data_add(0);
        add_reloc(-(pend_off[i] + 1), -10000, str_off, 68);
        i++;
    }
    npend = 0;
}

int is_type_keyword(char *s)
{
    return str_eq(s, "void") || str_eq(s, "char") ||
        str_eq(s, "short") || str_eq(s, "int") ||
        str_eq(s, "long") || str_eq(s, "float") ||
        str_eq(s, "double") || str_eq(s, "unsigned") ||
        str_eq(s, "signed") || str_eq(s, "struct") ||
        str_eq(s, "union") || str_eq(s, "enum") ||
        str_eq(s, "const") || str_eq(s, "volatile") ||
        str_eq(s, "static") || str_eq(s, "extern") ||
        str_eq(s, "typedef") || str_eq(s, "register") ||
        str_eq(s, "auto");
}

int is_type_start(void)
{
    int s;
    if (tok != TK_ID)
        return 0;
    if (is_type_keyword(tok_id))
        return 1;
    s = find_sym(tok_id);
    if (s >= 0 && sym_kind[s] == SY_TYPEDEF)
        return 1;
    return 0;
}

int align_up(int v, int a)
{
    if (a <= 1)
        return v;
    return (v + a - 1) / a * a;
}

int type_align(int t)
{
    if (ty_size[t] >= 2)
        return 2;
    return 1;
}

/* Nested type parsing (struct fields, parameters,
   casts) must not clobber the declaration flags of
   the declaration being parsed: that is what made
   "typedef struct {...} Box;" and function-pointer
   typedefs lose their typedef flag. */
void save_decl_flags(int *save)
{
    save[0] = decl_is_static;
    save[1] = decl_is_extern;
    save[2] = decl_is_typedef;
}

void restore_decl_flags(int *save)
{
    decl_is_static = save[0];
    decl_is_extern = save[1];
    decl_is_typedef = save[2];
}

void parse_struct_fields(int sid, int isunion)
{
    int offset;
    int maxsize;
    int bitpos;
    int save[3];
    save_decl_flags(save);
    offset = 0;
    maxsize = 0;
    bitpos = 0;
    expect('{', "expected { in struct");
    while (tok != '}' && tok != TK_EOF) {
        int bt;
        bt = parse_type(0);
        while (1) {
            char name[64];
            int t;
            int width;
            name[0] = 0;
            t = parse_declarator(bt, name, 1);
            width = -1;
            if (accept(':')) {
                width = const_expr();
                if (ty_kind[t] == TY_FLOAT)
                    error("float bitfield");
            }
            if (nfield >= MAXFIELD) {
                error("too many fields");
            } else {
                int f;
                f = nfield;
                nfield++;
                fld_name[f] = pool_add(name);
                fld_type[f] = t;
                if (width >= 0) {
                    if (bitpos == 0) {
                        offset = align_up(offset, 2);
                        fld_off[f] = isunion ? 0 : offset;
                        offset += 2;
                    } else {
                        fld_off[f] = isunion ? 0 : offset - 2;
                    }
                    fld_bit[f] = bitpos + width * 16;
                    bitpos += width;
                    if (bitpos >= 16)
                        bitpos = 0;
                } else {
                    bitpos = 0;
                    if (isunion) {
                        fld_off[f] = 0;
                        if (ty_size[t] > maxsize)
                            maxsize = ty_size[t];
                    } else {
                        offset = align_up(offset, type_align(t));
                        fld_off[f] = offset;
                        offset += ty_size[t];
                    }
                    fld_bit[f] = -1;
                }
                st_fcount[sid]++;
            }
            if (!accept(','))
                break;
        }
        expect(';', "expected ; in struct");
    }
    expect('}', "expected } in struct");
    if (isunion)
        st_size[sid] = align_up(maxsize, 2);
    else
        st_size[sid] = align_up(offset, 2);
    restore_decl_flags(save);
}

int parse_enum(void)
{
    int val;
    int t;
    char name[64];
    int save[3];
    save_decl_flags(save);
    val = 0;
    t = new_type(TY_ENUM, 0, 2, 0);
    if (tok == TK_ID)
        next_tok();
    if (accept('{')) {
        while (tok != '}' && tok != TK_EOF) {
            int s;
            if (tok != TK_ID) {
                error("expected enumerator");
                next_tok();
                continue;
            }
            str_copy(name, tok_id);
            next_tok();
            if (accept('='))
                val = const_expr();
            s = add_sym(name, t, SY_ENUMC, 0);
            sym_val[s] = val;
            sym_flags[s] = SF_DEFINED;
            val++;
            if (!accept(','))
                break;
        }
        expect('}', "expected } in enum");
    }
    restore_decl_flags(save);
    return t;
}

