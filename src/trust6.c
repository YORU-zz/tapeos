/* trust6.c - Tiny Rust expression and
 * statement parser.  fn / let / let mut /
 * match / if / while / loop / for / closures,
 * macros println! print! eprintln! format!
 * vec! assert! assert_eq! panic! dbg!. */
#include "trust.h"
int p_args(void);
int is_blocklike(int node);
int p_params(void);
void p_generics(void);
int p_enum_def(void);
int p_impl(void);
int p_postfix(int node);
int p_string_lit(void);
int p_number(void);
int p_closure(void);
int p_if(void);
int p_match(void);
int p_primary(void);
int p_unary(void);
int p_binlevel(int level);

int p_args(void)
{
    int head, node;
    head = -1;
    p_expect("(");
    if (!p_starts(")")) {
        for (;;) {
            node = p_expr();
            head = p_list_append(head, node);
            if (!p_eat(",")) break;
            if (p_starts(")")) break;
        }
    }
    p_expect(")");
    return head;
}
int is_blocklike(int node)
{
    int t;
    t = ntype[node];
    return t == N_IF || t == N_MATCH ||
           t == N_WHILE || t == N_LOOP ||
           t == N_FOR || t == N_BLOCK ||
           t == N_WHILELET || t == N_IFLET;
}
int p_block(void)
{
    int head, node;
    head = -1;
    p_expect("{");
    while (!p_starts("}") && *pp && !err) {
        if (p_eat(";")) continue;
        node = p_stmt();
        if (node >= 0)
            head = p_list_append(head, node);
    }
    p_expect("}");
    return newnode(N_BLOCK, head, 0, 0);
}
int p_params(void)
{
    int head, node, name, refk, ismut;
    char buf[32];
    head = -1;
    p_expect("(");
    if (!p_starts(")")) {
        for (;;) {
            refk = 0; ismut = 0;
            if (p_eat("&")) {
                refk = 1;
                if (p_eat_keyword("mut")) refk = 2;
                if (p_keyword("self")) {
                    p_ident();
                    name = intern_name("self", 4);
                    node = newnode(N_PARAM, name,
                                   refk + 2, 0);
                    head = p_list_append(head, node);
                    goto next_param;
                }
            }
            if (p_keyword("self")) {
                p_ident();
                name = intern_name("self", 4);
                node = newnode(N_PARAM, name, 5, 0);
                head = p_list_append(head, node);
                goto next_param;
            }
            if (p_eat_keyword("mut")) ismut = 1;
            p_peek_ident(buf);
            if (buf[0] == 0) {
                /* pattern param: skip to ':' */
                p_pattern();
                name = intern_name("_", 1);
            } else {
                name = p_ident();
            }
            if (p_eat(":")) {
                /* detect & / &mut in type */
                p_skip();
                if (*pp == '&') {
                    refk = 1;
                    pp++;
                    if (p_eat("'")) p_ident();
                    if (p_eat_keyword("mut"))
                        refk = 2;
                    p_type();
                } else {
                    p_type();
                }
            }
            node = newnode(N_PARAM, name, refk,
                           ismut);
            head = p_list_append(head, node);
        next_param:
            if (!p_eat(",")) break;
            if (p_starts(")")) break;
        }
    }
    p_expect(")");
    return head;
}
void p_generics(void)
{
    if (p_eat("<")) {
        int depth; depth = 1;
        while (*pp && depth > 0) {
            if (*pp == '<') depth++;
            else if (*pp == '>') depth--;
            else if (*pp == '\n') pline++;
            pp++;
        }
    }
}
int p_fn(int owner)
{
    int name, params, body, node;
    char full[48]; int i, j;
    p_eat_keyword("pub");
    if (p_starts("(")) {
        int depth; depth = 0;
        while (*pp) {
            if (*pp == '(') depth++;
            if (*pp == ')') { depth--; pp++; if (!depth) break; continue; }
            pp++;
        }
    }
    p_eat_keyword("const");
    p_eat_keyword("async");
    p_eat_keyword("unsafe");
    p_eat_keyword("extern");
    if (p_starts("\"")) { p_expr(); }
    p_expect("fn");
    name = p_ident();
    if (owner >= 0) {
        i = 0;
        for (j = 0; namebuf[owner][j]; j++)
            full[i++] = namebuf[owner][j];
        full[i++] = '.';
        for (j = 0; namebuf[name][j] && i < 46; j++)
            full[i++] = namebuf[name][j];
        full[i] = 0;
        name = intern_name(full, i);
    }
    p_generics();
    params = p_params();
    if (p_eat("->")) p_type();
    if (p_eat_keyword("where")) {
        while (*pp && *pp != '{' && *pp != ';')
            pp++;
    }
    if (p_eat(";")) {
        body = newnode(N_BLOCK, -1, 0, 0);
    } else {
        body = p_block();
    }
    node = newnode(N_FNDEF, name, params, body);
    reg_fn(node);
    return node;
}
int p_struct_def(void)
{
    int name, fields, node;
    p_eat_keyword("pub");
    p_expect("struct");
    name = p_ident();
    p_generics();
    fields = -1;
    if (p_eat("{")) {
        while (!p_starts("}") && *pp && !err) {
            int fname;
            p_eat_keyword("pub");
            fname = p_ident();
            p_expect(":");
            p_type();
            node = newnode(N_PARAM, fname, 0, 0);
            fields = p_list_append(fields, node);
            if (!p_eat(",")) break;
        }
        p_expect("}");
    } else if (p_eat("(")) {
        int idx; char b[4];
        idx = 0;
        while (!p_starts(")") && *pp && !err) {
            p_eat_keyword("pub");
            p_type();
            b[0] = '0' + idx; b[1] = 0;
            node = newnode(N_PARAM,
                           intern_name(b, 1), 0, 0);
            fields = p_list_append(fields, node);
            idx++;
            if (!p_eat(",")) break;
        }
        p_expect(")");
        p_eat(";");
    } else {
        p_eat(";");
    }
    reg_struct(name, fields);
    return newnode(N_EXPR, -1, 0, 1);
}
int p_enum_def(void)
{
    int name, idx;
    p_eat_keyword("pub");
    p_expect("enum");
    name = p_ident();
    p_generics();
    p_expect("{");
    idx = 0;
    while (!p_starts("}") && *pp && !err) {
        int var, i, j;
        char full[48];
        var = p_ident();
        i = 0;
        for (j = 0; namebuf[name][j]; j++)
            full[i++] = namebuf[name][j];
        full[i++] = ':'; full[i++] = ':';
        for (j = 0; namebuf[var][j] && i < 46; j++)
            full[i++] = namebuf[var][j];
        full[i] = 0;
        reg_enum_variant(intern_name(full, i), idx);
        idx++;
        if (p_eat("(")) {
            int depth; depth = 1;
            while (*pp && depth > 0) {
                if (*pp == '(') depth++;
                if (*pp == ')') depth--;
                pp++;
            }
        } else if (p_eat("{")) {
            int depth; depth = 1;
            while (*pp && depth > 0) {
                if (*pp == '{') depth++;
                if (*pp == '}') depth--;
                pp++;
            }
        }
        if (p_eat("=")) {
            while (*pp && *pp != ',' && *pp != '}')
                pp++;
        }
        if (!p_eat(",")) break;
    }
    p_expect("}");
    return newnode(N_EXPR, -1, 0, 1);
}
int p_impl(void)
{
    int owner;
    p_expect("impl");
    p_generics();
    owner = p_ident();
    while (p_eat("::")) owner = p_ident();
    p_generics();
    if (p_eat_keyword("for")) {
        errline = pline;
        seterr("error: trait impl is an empty "
               "cell in Tiny Rust (inherent "
               "impl only); see lang-tinyrust.md");
        return newnode(N_EXPR, -1, 0, 1);
    }
    p_expect("{");
    while (!p_starts("}") && *pp && !err) {
        if (p_starts("#")) {
            while (*pp && *pp != '\n') pp++;
            continue;
        }
        p_fn(owner);
    }
    p_expect("}");
    return newnode(N_EXPR, -1, 0, 1);
}
int p_primary(void);
int p_postfix(int node)
{
    for (;;) {
        if (p_eat("?")) {
            node = newnode(N_UN, U_TRY, node, 0);
        } else if (p_starts(".") &&
                   !p_starts("..")) {
            int name, args;
            char buf[32];
            pp++;
            if (*pp >= '0' && *pp <= '9') {
                buf[0] = *pp; buf[1] = 0; pp++;
                name = intern_name(buf, 1);
                node = newnode(N_FIELD, node, name, 0);
            } else {
                name = p_ident();
                p_generics();
                if (p_starts("(")) {
                    args = p_args();
                    node = newnode(N_METHOD, node,
                                   name, args);
                } else {
                    node = newnode(N_FIELD, node,
                                   name, 0);
                }
            }
        } else if (p_starts("[")) {
            int idx;
            pp++;
            idx = p_expr();
            p_expect("]");
            node = newnode(N_INDEX, node, idx, 0);
        } else if (p_keyword("as")) {
            p_eat_keyword("as");
            p_type();
        } else if (p_eat_keyword("await")) {
            errline = pline;
            seterr("error: async/.await is an "
                   "empty cell in Tiny Rust");
            return node;
        } else {
            return node;
        }
    }
}
int p_string_lit(void)
{
    char buf[256]; int n, c;
    pp++; n = 0;
    while (*pp && *pp != '"' && n < 255) {
        c = *pp & 255; pp++;
        if (c == '\\' && *pp) {
            c = *pp & 255; pp++;
            if (c == 'n') c = '\n';
            else if (c == 't') c = '\t';
            else if (c == 'r') c = '\r';
            else if (c == '0') c = 0;
        }
        if (c == '\n') pline++;
        buf[n++] = (char)c;
    }
    p_expect("\"");
    return newnode(N_STR, intern_str(buf, n), 0, 0);
}
int p_number(void)
{
    int v, base, c;
    v = 0; base = 10;
    if (pp[0] == '0' && (pp[1] == 'x' ||
        pp[1] == 'X')) { base = 16; pp += 2; }
    else if (pp[0] == '0' && pp[1] == 'b') {
        base = 2; pp += 2;
    } else if (pp[0] == '0' && pp[1] == 'o') {
        base = 8; pp += 2;
    }
    for (;;) {
        c = *pp & 255;
        if (c == '_') { pp++; continue; }
        if (c >= '0' && c <= '9') c = c - '0';
        else if (c >= 'a' && c <= 'f')
            c = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F')
            c = c - 'A' + 10;
        else break;
        if (c >= base) break;
        v = v * base + c; pp++;
    }
    while ((*pp >= 'a' && *pp <= 'z') ||
           (*pp >= '0' && *pp <= '9')) pp++;
    if (p_starts(".")) {
        char save;
        save = pp[1];
        if (save >= '0' && save <= '9') {
            errline = pline;
            seterr("error: floating point is an "
                   "empty cell in Tiny Rust "
                   "(integers only)");
        }
    }
    return newnode(N_NUM, v, 0, 0);
}
int p_closure(void)
{
    int params, body, head, node, name, ismut;
    p_eat_keyword("move");
    head = -1;
    p_expect("|");
    if (!p_starts("|")) {
        for (;;) {
            ismut = p_eat_keyword("mut");
            name = p_ident();
            if (p_eat(":")) p_type();
            node = newnode(N_PARAM, name, 0, ismut);
            head = p_list_append(head, node);
            if (!p_eat(",")) break;
        }
    }
    p_expect("|");
    if (p_eat("->")) p_type();
    if (p_starts("{")) body = p_block();
    else body = p_expr();
    params = head;
    return newnode(N_CLOSURE, params, body, 0);
}
int p_if(void)
{
    int cond, thenb, elseb, pat;
    p_expect("if");
    if (p_eat_keyword("let")) {
        pat = p_pattern();
        p_expect("=");
        no_struct++;
        cond = p_expr();
        no_struct--;
        thenb = p_block();
        elseb = -1;
        if (p_eat_keyword("else")) {
            if (p_keyword("if")) elseb = p_if();
            else elseb = p_block();
        }
        {
            int node;
            node = newnode(N_IFLET, pat, cond,
                           thenb);
            nnext[node] = elseb;
            return node;
        }
    }
    no_struct++;
    cond = p_expr();
    no_struct--;
    thenb = p_block();
    elseb = -1;
    if (p_eat_keyword("else")) {
        if (p_keyword("if")) elseb = p_if();
        else elseb = p_block();
    }
    {
        int node;
        node = newnode(N_IF, cond, thenb, elseb);
        return node;
    }
}
int p_match(void)
{
    int scrut, arms, node, pat, guard, body;
    p_expect("match");
    no_struct++;
    scrut = p_expr();
    no_struct--;
    p_expect("{");
    arms = -1;
    while (!p_starts("}") && *pp && !err) {
        pat = p_pattern();
        guard = -1;
        if (p_eat_keyword("if")) guard = p_expr();
        p_expect("=>");
        body = p_expr();
        node = newnode(N_ARM, pat, guard, body);
        arms = p_list_append(arms, node);
        p_eat(",");
    }
    p_expect("}");
    return newnode(N_MATCH, scrut, arms, 0);
}
