/* trust14.c - primary/postfix/unary/binary/stmt parser. */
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
int p_primary(void)
{
    char buf[32];
    int node, name, args;
    errline = pline;
    p_skip();
    if (*pp >= '0' && *pp <= '9')
        return p_postfix(p_number());
    if (*pp == '"')
        return p_postfix(p_string_lit());
    if (*pp == '\'') {
        int c;
        pp++;
        if (*pp == '\\') {
            pp++; c = *pp & 255; pp++;
            if (c == 'n') c = '\n';
            if (c == 't') c = '\t';
        } else {
            c = *pp & 255; pp++;
        }
        p_expect("'");
        return p_postfix(newnode(N_NUM, c, 0, 0));
    }
    if (p_keyword("true") || p_keyword("false")) {
        int v;
        v = p_keyword("true");
        p_ident();
        return p_postfix(newnode(N_BOOL, v, 0, 0));
    }
    if (p_keyword("if")) return p_postfix(p_if());
    if (p_keyword("match"))
        return p_postfix(p_match());
    if (p_keyword("loop")) {
        p_ident();
        return p_postfix(newnode(N_LOOP,
                                 p_block(), 0, 0));
    }
    if (p_keyword("while")) {
        int cond, body, pat;
        p_ident();
        if (p_eat_keyword("let")) {
            pat = p_pattern();
            p_expect("=");
            no_struct++;
            cond = p_expr();
            no_struct--;
            body = p_block();
            return p_postfix(newnode(N_WHILELET,
                                     pat, cond, body));
        }
        no_struct++;
        cond = p_expr();
        no_struct--;
        body = p_block();
        return p_postfix(newnode(N_WHILE, cond,
                                 body, 0));
    }
    if (p_keyword("for")) {
        int pat, iter, body;
        p_ident();
        pat = p_pattern();
        p_expect("in");
        no_struct++;
        iter = p_expr();
        no_struct--;
        body = p_block();
        return p_postfix(newnode(N_FOR, pat,
                                 iter, body));
    }
    if (p_keyword("move") || *pp == '|')
        return p_postfix(p_closure());
    if (p_eat("(")) {
        int head, cnt;
        head = -1; cnt = 0;
        if (!p_starts(")")) {
            for (;;) {
                node = p_expr();
                head = p_list_append(head, node);
                cnt++;
                if (!p_eat(",")) break;
                if (p_starts(")")) break;
            }
        }
        p_expect(")");
        if (cnt == 1) return p_postfix(head);
        return p_postfix(newnode(N_VEC, head, 1, 0));
    }
    if (p_eat("[")) {
        int head;
        head = -1;
        if (!p_starts("]")) {
            for (;;) {
                node = p_expr();
                if (p_eat(";")) {
                    int cnt;
                    cnt = p_expr();
                    node = newnode(N_RANGE, node,
                                   cnt, 2);
                }
                head = p_list_append(head, node);
                if (!p_eat(",")) break;
                if (p_starts("]")) break;
            }
        }
        p_expect("]");
        return p_postfix(newnode(N_VEC, head, 0, 0));
    }
    if (p_starts("{")) return p_postfix(p_block());
    if (p_keyword("unsafe")) {
        errline = pline;
        seterr("error: unsafe is an empty cell "
               "in Tiny Rust (no raw pointers)");
        p_ident();
        return newnode(N_NUM, 0, 0, 0);
    }
    p_peek_ident(buf);
    if (buf[0]) {
        char full[48]; int i, j, ismacro;
        name = p_ident();
        i = 0;
        for (j = 0; namebuf[name][j]; j++)
            full[i++] = namebuf[name][j];
        while (p_starts("::") &&
               pp[2] != '<') {
            int part;
            pp += 2;
            part = p_ident();
            full[i++] = ':'; full[i++] = ':';
            for (j = 0; namebuf[part][j] &&
                 i < 46; j++)
                full[i++] = namebuf[part][j];
        }
        full[i] = 0;
        name = intern_name(full, i);
        if (p_starts("::")) { pp += 2; p_generics(); }
        ismacro = 0;
        if (*pp == '!' && pp[1] != '=') {
            ismacro = 1; pp++;
        }
        if (ismacro) {
            if (p_starts("(")) args = p_args();
            else if (p_eat("[")) {
                int head;
                head = -1;
                if (!p_starts("]")) {
                    for (;;) {
                        node = p_expr();
                        head = p_list_append(head,
                                             node);
                        if (!p_eat(",")) break;
                        if (p_starts("]")) break;
                    }
                }
                p_expect("]");
                args = head;
            } else if (p_starts("{")) {
                args = p_block();
            } else {
                errline = pline;
                seterr("expected macro body");
                args = -1;
            }
            return p_postfix(newnode(N_MACRO, name,
                                     args, 0));
        }
        if (!no_struct && is_struct_name(name) &&
            p_starts("{")) {
            int fields, fname, fval;
            fields = -1;
            pp++;
            while (!p_starts("}") && *pp && !err) {
                if (p_eat("..")) {
                    fval = p_expr();
                    node = newnode(N_FIELDINIT, -1,
                                   fval, 0);
                    fields = p_list_append(fields,
                                           node);
                } else {
                    fname = p_ident();
                    if (p_eat(":")) fval = p_expr();
                    else fval = newnode(N_VAR,
                                        fname, 0, 0);
                    node = newnode(N_FIELDINIT,
                                   fname, fval, 0);
                    fields = p_list_append(fields,
                                           node);
                }
                if (!p_eat(",")) break;
            }
            p_expect("}");
            return p_postfix(newnode(N_STRUCTLIT,
                                     name, fields, 0));
        }
        if (p_starts("(")) {
            args = p_args();
            return p_postfix(newnode(N_CALL, name,
                                     args, 0));
        }
        return p_postfix(newnode(N_VAR, name, 0, 0));
    }
    errline = pline;
    seterr("expected expression");
    if (*pp) pp++;
    return newnode(N_NUM, 0, 0, 0);
}
int p_unary(void)
{
    errline = pline;
    if (p_eat("-"))
        return newnode(N_UN, U_NEG, p_unary(), 0);
    if (p_eat("!"))
        return newnode(N_UN, U_NOT, p_unary(), 0);
    if (p_starts("&")) {
        pp++;
        if (p_eat_keyword("mut"))
            return newnode(N_UN, U_REFMUT,
                           p_unary(), 0);
        return newnode(N_UN, U_REF, p_unary(), 0);
    }
    if (p_eat("*"))
        return newnode(N_UN, U_DEREF, p_unary(), 0);
    return p_primary();
}
int p_binlevel(int level)
{
    int left, right, op;
    if (level > 7) return p_unary();
    left = p_binlevel(level + 1);
    for (;;) {
        op = 0;
        if (level == 0) {
            if (p_starts("||")) { pp += 2; op = OP_OR; }
        } else if (level == 1) {
            if (p_starts("&&")) { pp += 2; op = OP_AND; }
        } else if (level == 2) {
            if (p_starts("==")) { pp += 2; op = OP_EQ; }
            else if (p_starts("!=")) { pp += 2; op = OP_NE; }
            else if (p_starts("<=")) { pp += 2; op = OP_LE; }
            else if (p_starts(">=")) { pp += 2; op = OP_GE; }
            else if (p_starts("<") &&
                     !p_starts("<<")) { pp++; op = OP_LT; }
            else if (p_starts(">") &&
                     !p_starts(">>")) { pp++; op = OP_GT; }
        } else if (level == 3) {
            if (p_starts("|") && !p_starts("||")) {
                pp++; op = OP_BITOR;
            }
        } else if (level == 4) {
            if (p_starts("^")) { pp++; op = OP_BITXOR; }
        } else if (level == 5) {
            if (p_starts("&") && !p_starts("&&")) {
                pp++; op = OP_BITAND;
            }
        } else if (level == 6) {
            if (p_starts("<<")) { pp += 2; op = OP_SHL; }
            else if (p_starts(">>")) { pp += 2; op = OP_SHR; }
            else if (p_starts("+") &&
                     !p_starts("+=")) { pp++; op = OP_ADD; }
            else if (p_starts("-") &&
                     !p_starts("->") &&
                     !p_starts("-=")) { pp++; op = OP_SUB; }
        } else if (level == 7) {
            if (p_starts("*") &&
                !p_starts("*=")) { pp++; op = OP_MUL; }
            else if (p_starts("/") &&
                     !p_starts("/=")) { pp++; op = OP_DIV; }
            else if (p_starts("%") &&
                     !p_starts("%=")) { pp++; op = OP_MOD; }
        }
        if (!op) return left;
        right = p_binlevel(level + 1);
        left = newnode(N_BIN, op, left, right);
    }
}
int p_expr(void)
{
    int left, right, incl;
    if (p_starts("..")) {
        incl = 0;
        pp += 2;
        if (p_eat("=")) incl = 1;
        if (p_starts("{") || p_starts(")") ||
            p_starts(",") || p_starts(";") ||
            p_starts("]")) {
            return newnode(N_RANGE, -1, -1, incl);
        }
        right = p_binlevel(0);
        return newnode(N_RANGE, -1, right, incl);
    }
    left = p_binlevel(0);
    if (p_starts("..")) {
        incl = 0;
        pp += 2;
        if (p_eat("=")) incl = 1;
        if (p_starts("{") || p_starts(")") ||
            p_starts(",") || p_starts(";") ||
            p_starts("]")) {
            return newnode(N_RANGE, left, -1, incl);
        }
        right = p_binlevel(0);
        return newnode(N_RANGE, left, right, incl);
    }
    return left;
}
int p_stmt(void)
{
    int node, pat, init, ismut;
    errline = pline;
    p_skip();
    if (p_starts("#")) {
        while (*pp && *pp != '\n') pp++;
        return newnode(N_EXPR, -1, 0, 1);
    }
    if (p_keyword("fn")) return p_fn(-1);
    if (p_keyword("pub")) {
        char savebuf[32];
        char *save;
        save = pp;
        p_ident();
        if (p_starts("(")) {
            int depth; depth = 0;
            while (*pp) {
                if (*pp == '(') depth++;
                if (*pp == ')') {
                    depth--; pp++;
                    if (!depth) break;
                    continue;
                }
                pp++;
            }
        }
        p_peek_ident(savebuf);
        pp = save;
        if (s_eq(savebuf, "fn")) return p_fn(-1);
        if (s_eq(savebuf, "struct"))
            return p_struct_def();
        if (s_eq(savebuf, "enum"))
            return p_enum_def();
        if (s_eq(savebuf, "const") ||
            s_eq(savebuf, "static")) {
            p_ident();
            goto const_stmt;
        }
        p_ident();
        return p_stmt();
    }
    if (p_keyword("struct")) return p_struct_def();
    if (p_keyword("enum")) return p_enum_def();
    if (p_keyword("impl")) return p_impl();
    if (p_keyword("trait") || p_keyword("mod") ||
        p_keyword("async")) {
        errline = pline;
        seterr("error: trait/mod/async is an "
               "empty cell in Tiny Rust");
        while (*pp && *pp != '\n') pp++;
        return newnode(N_EXPR, -1, 0, 1);
    }
    if (p_keyword("use") || p_keyword("type") ||
        p_keyword("extern")) {
        while (*pp && *pp != ';') {
            if (*pp == '\n') pline++;
            pp++;
        }
        p_eat(";");
        return newnode(N_EXPR, -1, 0, 1);
    }
    if (p_keyword("const") || p_keyword("static")) {
    const_stmt:
        p_ident();
        ismut = p_eat_keyword("mut") ? 1 : 2;
        pat = p_pattern();
        if (p_eat(":")) p_type();
        init = -1;
        if (p_eat("=")) init = p_expr();
        p_eat(";");
        return newnode(N_LET, pat, init, ismut);
    }
    if (p_eat_keyword("let")) {
        ismut = 0;
        pat = p_pattern();
        if (p_eat(":")) p_type();
        init = -1;
        if (p_eat("=")) init = p_expr();
        if (p_eat_keyword("else")) {
            p_block();
        }
        p_expect(";");
        return newnode(N_LET, pat, init, ismut);
    }
    if (p_eat_keyword("return")) {
        init = -1;
        if (!p_starts(";") && !p_starts("}"))
            init = p_expr();
        p_eat(";");
        return newnode(N_RETURN, init, 0, 0);
    }
    if (p_eat_keyword("break")) {
        init = -1;
        if (!p_starts(";") && !p_starts("}"))
            init = p_expr();
        p_eat(";");
        return newnode(N_BREAK, init, 0, 0);
    }
    if (p_eat_keyword("continue")) {
        p_eat(";");
        return newnode(N_CONTINUE, 0, 0, 0);
    }
    node = p_expr();
    if (p_starts("=") && !p_starts("==") &&
        !p_starts("=>")) {
        pp++;
        init = p_expr();
        p_expect(";");
        return newnode(N_ASSIGN, node, init, 0);
    }
    if (p_starts("+=") || p_starts("-=") ||
        p_starts("*=") || p_starts("/=") ||
        p_starts("%=")) {
        int op;
        op = *pp == '+' ? OP_ADD :
             *pp == '-' ? OP_SUB :
             *pp == '*' ? OP_MUL :
             *pp == '/' ? OP_DIV : OP_MOD;
        pp += 2;
        init = p_expr();
        p_expect(";");
        return newnode(N_ASSIGN, node, init, op);
    }
    if (p_eat(";"))
        return newnode(N_EXPR, node, 0, 1);
    if (is_blocklike(node))
        return newnode(N_EXPR, node, 0, 2);
    return newnode(N_EXPR, node, 0, 0);
}
int parse_program(char *src)
{
    int head, node;
    pp = src; pline = 1; errline = 1;
    head = -1;
    while (*pp && !err) {
        p_skip();
        if (!*pp) break;
        if (p_eat(";")) continue;
        node = p_stmt();
        if (node >= 0)
            head = p_list_append(head, node);
    }
    if (err) return -1;
    return head;
}
