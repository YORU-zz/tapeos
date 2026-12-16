/* cc10.c - CC: parse_type, parse_declarator, copy_param_name */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int new_type(int kind, int base, int size, int count);
int ptr_type(int base);
int array_type(int base, int count);
int func_type(int base);
int find_sym(char *name);
int find_struct(char *name, int isunion);
int add_struct(char *name, int isunion);
void next_tok(void);
int accept(int t);
void expect(int t, char *msg);
int tok_is(char *s);
void str_copy(char *dst, char *src);
void parse_struct_fields(int sid, int isunion);
int parse_enum(void);
int parse_params(int *param_types, char *param_names, int *is_variadic);
int const_expr(void);

int parse_type(int *unused)
{
    int sign;
    int size;
    int base;
    int seen;
    sign = 0;
    size = 0;
    base = -1;
    seen = 0;
    decl_is_static = 0;
    decl_is_extern = 0;
    decl_is_typedef = 0;
    while (tok == TK_ID) {
        if (tok_is("static")) {
            decl_is_static = 1;
            next_tok();
        } else if (tok_is("extern")) {
            decl_is_extern = 1;
            next_tok();
        } else if (tok_is("typedef")) {
            decl_is_typedef = 1;
            next_tok();
        } else if (tok_is("register") || tok_is("auto") ||
            tok_is("const") || tok_is("volatile")) {
            next_tok();
        } else if (tok_is("unsigned")) {
            sign = 1;
            seen = 1;
            next_tok();
        } else if (tok_is("signed")) {
            sign = 0;
            seen = 1;
            next_tok();
        } else if (tok_is("void")) {
            base = 0;
            seen = 1;
            next_tok();
        } else if (tok_is("char")) {
            size = 1;
            seen = 1;
            next_tok();
        } else if (tok_is("short")) {
            size = 2;
            seen = 1;
            next_tok();
        } else if (tok_is("int")) {
            if (size == 0)
                size = 3;
            seen = 1;
            next_tok();
        } else if (tok_is("long")) {
            size = 4;
            seen = 1;
            next_tok();
        } else if (tok_is("float") || tok_is("double")) {
            base = 9;
            seen = 1;
            next_tok();
        } else if (tok_is("struct") || tok_is("union")) {
            int isunion;
            int sid;
            char name[64];
            isunion = tok_is("union");
            next_tok();
            name[0] = 0;
            if (tok == TK_ID) {
                str_copy(name, tok_id);
                next_tok();
            }
            sid = -1;
            if (name[0])
                sid = find_struct(name, isunion);
            if (tok == '{') {
                if (sid < 0 || st_size[sid] == 0) {
                    if (sid < 0)
                        sid = add_struct(name, isunion);
                    st_fstart[sid] = nfield;
                    st_fcount[sid] = 0;
                    parse_struct_fields(sid, isunion);
                } else {
                    int depth;
                    depth = 0;
                    while (tok != TK_EOF) {
                        if (tok == '{')
                            depth++;
                        if (tok == '}') {
                            depth--;
                            next_tok();
                            if (depth == 0)
                                break;
                            continue;
                        }
                        next_tok();
                    }
                }
            } else if (sid < 0) {
                sid = add_struct(name, isunion);
            }
            base = new_type(isunion ? TY_UNION : TY_STRUCT,
                sid, st_size[sid], sid);
            seen = 1;
        } else if (tok_is("enum")) {
            next_tok();
            base = parse_enum();
            seen = 1;
        } else {
            int s;
            s = find_sym(tok_id);
            if (s >= 0 && sym_kind[s] == SY_TYPEDEF && base < 0 &&
                size == 0) {
                base = sym_type[s];
                seen = 1;
                next_tok();
            } else
                break;
        }
    }
    if (!seen)
        return -1;
    if (base >= 0)
        return base;
    if (size == 1)
        return sign ? 5 : 1;
    if (size == 2)
        return sign ? 6 : 2;
    if (size == 4)
        return sign ? 8 : 4;
    return sign ? 7 : 3;
}

/* declarator: pointers, name, suffixes. Returns type.
   name may be empty for abstract declarators. */
int parse_declarator(int basetype, char *name, int abstract_ok)
{
    int ptrs;
    int t;
    ptrs = 0;
    while (accept('*')) {
        ptrs++;
        while (tok_is("const") || tok_is("volatile"))
            next_tok();
    }
    if (tok == '(') {
        /* parenthesized declarator: parse inner with a
           placeholder, then apply suffixes, then rebuild.
           Simplified: collect inner pointers/name. */
        int inner_ptrs;
        char inner_name[64];
        int suffix_type;
        next_tok();
        inner_ptrs = 0;
        while (accept('*'))
            inner_ptrs++;
        inner_name[0] = 0;
        if (tok == TK_ID) {
            str_copy(inner_name, tok_id);
            next_tok();
        }
        expect(')', "expected ) in declarator");
        suffix_type = basetype;
        while (ptrs > 0) {
            suffix_type = ptr_type(suffix_type);
            ptrs--;
        }
        /* suffixes apply to the parenthesized part */
        while (tok == '[' || tok == '(') {
            if (accept('[')) {
                int n;
                n = -1;
                if (tok != ']')
                    n = const_expr();
                expect(']', "expected ]");
                suffix_type = array_type(suffix_type, n);
            } else {
                next_tok();
                decl_nparam = parse_params(decl_param_types,
                    decl_param_names, &decl_variadic);
                expect(')', "expected )");
                suffix_type = func_type(suffix_type);
            }
        }
        t = suffix_type;
        while (inner_ptrs > 0) {
            t = ptr_type(t);
            inner_ptrs--;
        }
        str_copy(name, inner_name);
        return t;
    }
    name[0] = 0;
    if (tok == TK_ID) {
        str_copy(name, tok_id);
        next_tok();
    } else if (!abstract_ok) {
        error("expected name in declarator");
    }
    t = basetype;
    /* suffixes bind tighter than prefix pointers:
       collect suffix list first */
    {
        int suf_kind[8];
        int suf_n[8];
        int nsuf;
        int i;
        nsuf = 0;
        while (tok == '[' || tok == '(') {
            if (accept('[')) {
                int n;
                n = -1;
                if (tok != ']')
                    n = const_expr();
                expect(']', "expected ]");
                if (nsuf < 8) {
                    suf_kind[nsuf] = 1;
                    suf_n[nsuf] = n;
                    nsuf++;
                }
            } else {
                next_tok();
                decl_nparam = parse_params(decl_param_types,
                    decl_param_names, &decl_variadic);
                expect(')', "expected )");
                if (nsuf < 8) {
                    suf_kind[nsuf] = 2;
                    suf_n[nsuf] = 0;
                    nsuf++;
                }
            }
        }
        while (ptrs > 0) {
            t = ptr_type(t);
            ptrs--;
        }
        i = nsuf - 1;
        while (i >= 0) {
            if (suf_kind[i] == 1)
                t = array_type(t, suf_n[i]);
            else
                t = func_type(t);
            i--;
        }
    }
    return t;
}

/* params: '(' already consumed. Fills types and names
   (names packed 16 bytes each). Returns count. */
void copy_param_name(char *dst, char *src)
{
    int i;
    i = 0;
    while (src[i] && i < 15) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

