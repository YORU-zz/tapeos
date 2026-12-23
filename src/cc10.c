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

/* parse one parameter list (the '(' is already
   consumed) for a declarator suffix.  Only the outermost
   list -- the declared function's own parameters -- is
   published in decl_param_*; a nested list (the pointed-
   to function of a function-pointer parameter, or the
   outer suffix of a parenthesized declarator) parses
   into the nest_* scratch buffers so it cannot clobber
   the outer list still being built.  Before this, an
   ANSI definition with a function-pointer parameter
   (qsort) silently corrupted the earlier parameters. */
static void parse_suffix_params(void)
{
    int var;
    if (param_depth == 0) {
        decl_nparam = parse_params(decl_param_types,
            decl_param_names, &decl_variadic);
    } else {
        parse_params(nest_param_types,
            nest_param_names, &var);
    }
    expect(')', "expected )");
}

/* collect declarator suffixes ([n] / (params)) into
   kind/n arrays; returns the count (at most 8 kept). */
static int collect_suffixes(int *suf_kind, int *suf_n)
{
    int nsuf;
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
            parse_suffix_params();
            if (nsuf < 8) {
                suf_kind[nsuf] = 2;
                suf_n[nsuf] = 0;
                nsuf++;
            }
        }
    }
    return nsuf;
}

/* wrap t in the collected suffixes, last suffix first
   (suffixes bind tighter than prefix pointers, and the
   first suffix is the outermost constructor). */
static int apply_suffixes(int t, int *suf_kind,
    int *suf_n, int nsuf)
{
    int i;
    i = nsuf - 1;
    while (i >= 0) {
        if (suf_kind[i] == 1)
            t = array_type(t, suf_n[i]);
        else
            t = func_type(t);
        i--;
    }
    return t;
}

/* declarator: pointers, name, suffixes. Returns type.
   name may be empty for abstract declarators. */
int parse_declarator(int basetype, char *name, int abstract_ok)
{
    int ptrs;
    int t;
    int suf_kind[8];
    int suf_n[8];
    int nsuf;
    ptrs = 0;
    while (accept('*')) {
        ptrs++;
        while (tok_is("const") || tok_is("volatile"))
            next_tok();
    }
    if (tok == '(') {
        /* Parenthesized declarator, e.g. the array of
           function pointers in void (*fns[8])(void), a
           pointer to an array int (*a)[8], or a function
           returning a function pointer (signal).  Parse
           the inner declarator recursively with void (type
           0) as a placeholder base, apply the prefix
           pointers and outer suffixes to the real base,
           then substitute that type for the placeholder
           by rebuilding the inner wrapper chain (ptr /
           array / func constructors) around it.  The old
           code collected only inner pointers and the name,
           so an inner suffix ([8] above) was never
           consumed and the caller looped forever.
           The inner list of a declared function (signal's
           own parameters) publishes decl_param_* as usual;
           the outer suffix parameters belong to the
           pointed-to function, so they are forced into
           the nest_* scratch by raising param_depth. */
        int inner;
        int suffix_type;
        int wrap_kind[16];
        int wrap_n[16];
        int nwrap;
        int i;
        next_tok();
        name[0] = 0;
        inner = parse_declarator(0, name, 1);
        expect(')', "expected ) in declarator");
        suffix_type = basetype;
        while (ptrs > 0) {
            suffix_type = ptr_type(suffix_type);
            ptrs--;
        }
        param_depth++;
        nsuf = collect_suffixes(suf_kind, suf_n);
        param_depth--;
        suffix_type = apply_suffixes(suffix_type,
            suf_kind, suf_n, nsuf);
        nwrap = 0;
        t = inner;
        while (t != 0 && nwrap < 16) {
            wrap_kind[nwrap] = ty_kind[t];
            wrap_n[nwrap] = ty_count[t];
            nwrap++;
            t = ty_base[t];
        }
        t = suffix_type;
        i = nwrap - 1;
        while (i >= 0) {
            if (wrap_kind[i] == TY_PTR)
                t = ptr_type(t);
            else if (wrap_kind[i] == TY_ARRAY)
                t = array_type(t, wrap_n[i]);
            else if (wrap_kind[i] == TY_FUNC)
                t = func_type(t);
            else
                error("bad parenthesized declarator");
            i--;
        }
        return t;
    }
    name[0] = 0;
    if (tok == TK_ID) {
        str_copy(name, tok_id);
        next_tok();
    } else if (!abstract_ok) {
        error("expected name in declarator");
    }
    nsuf = collect_suffixes(suf_kind, suf_n);
    t = basetype;
    while (ptrs > 0) {
        t = ptr_type(t);
        ptrs--;
    }
    return apply_suffixes(t, suf_kind, suf_n, nsuf);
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

