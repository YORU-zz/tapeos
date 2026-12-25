/* trust2.c - Tiny Rust lexer helpers, type
 * skipping and pattern parser.  Types are
 * parsed (so real Rust signatures read the
 * same) but only & / &mut / mut are checked;
 * i32/usize/bool/String/Vec<T>/Option<T>/
 * Result<T,E> annotations are documentation
 * here, as in the language spec. */
#include "trust.h"


static int is_alpha(int c)
{ return (c >= 'a' && c <= 'z') ||
         (c >= 'A' && c <= 'Z') || c == '_'; }
static int is_alnum(int c)
{ return is_alpha(c) || (c >= '0' && c <= '9'); }

void p_skip(void)
{
    for (;;) {
        while (*pp == ' ' || *pp == '\t' ||
               *pp == '\r' || *pp == '\n') {
            if (*pp == '\n') pline++;
            pp++;
        }
        if (pp[0] == '/' && pp[1] == '/') {
            while (*pp && *pp != '\n') pp++;
            continue;
        }
        if (pp[0] == '/' && pp[1] == '*') {
            int depth;
            depth = 1; pp += 2;
            while (*pp && depth > 0) {
                if (pp[0] == '/' && pp[1] == '*') {
                    depth++; pp += 2;
                } else if (pp[0] == '*' &&
                           pp[1] == '/') {
                    depth--; pp += 2;
                } else {
                    if (*pp == '\n') pline++;
                    pp++;
                }
            }
            continue;
        }
        return;
    }
}
int p_starts(char *s)
{
    int i;
    p_skip();
    for (i = 0; s[i]; i++)
        if (pp[i] != s[i]) return 0;
    return 1;
}
int p_eat(char *s)
{
    int i;
    if (!p_starts(s)) return 0;
    for (i = 0; s[i]; i++) pp++;
    return 1;
}
void p_expect(char *s)
{
    errline = pline;
    if (!p_eat(s)) seterr("expected token");
}
int p_keyword(char *kw)
{
    int i;
    p_skip();
    for (i = 0; kw[i]; i++)
        if (pp[i] != kw[i]) return 0;
    return !is_alnum(pp[i] & 255);
}
int p_eat_keyword(char *kw)
{
    int i;
    if (!p_keyword(kw)) return 0;
    for (i = 0; kw[i]; i++) pp++;
    return 1;
}
int p_peek_ident(char *buf)
{
    int i;
    p_skip(); i = 0;
    if (!is_alpha(*pp & 255)) { buf[0] = 0; return 0; }
    while (is_alnum(pp[i] & 255) && i < 31) {
        buf[i] = pp[i]; i++;
    }
    buf[i] = 0;
    return i;
}
int p_ident(void)
{
    char buf[32]; int n;
    n = p_peek_ident(buf);
    errline = pline;
    if (n == 0) { seterr("expected identifier"); return 0; }
    pp += n;
    while (is_alnum(*pp & 255)) pp++;
    return intern_name(buf, n);
}
int p_list_append(int head, int node)
{
    int t;
    if (head < 0) return node;
    t = head;
    while (nnext[t] >= 0) t = nnext[t];
    nnext[t] = node;
    return head;
}
/* skip a type: &mut T, &'a T, Vec<T>, [T; n],
 * (A, B), dyn Trait, impl Trait, fn(..) -> T */
void p_type(void)
{
    char buf[32];
    p_skip();
    if (p_eat("&")) {
        if (p_eat("'")) { p_ident(); }
        p_eat_keyword("mut");
        p_type();
        return;
    }
    if (p_eat("*")) {
        p_eat_keyword("const");
        p_eat_keyword("mut");
        p_type();
        return;
    }
    if (p_eat("[")) {
        p_type();
        if (p_eat(";")) {
            while (*pp && *pp != ']') pp++;
        }
        p_expect("]");
        return;
    }
    if (p_eat("(")) {
        while (!p_starts(")") && *pp && !err) {
            p_type();
            if (!p_eat(",")) break;
        }
        p_expect(")");
        return;
    }
    if (p_eat_keyword("dyn") ||
        p_eat_keyword("impl")) {
        p_type();
        return;
    }
    if (p_keyword("fn")) {
        p_eat_keyword("fn");
        if (p_eat("(")) {
            int depth; depth = 1;
            while (*pp && depth > 0) {
                if (*pp == '(') depth++;
                if (*pp == ')') depth--;
                if (*pp == '\n') pline++;
                pp++;
            }
        }
        if (p_eat("->")) p_type();
        return;
    }
    if (p_eat("!")) return;
    if (p_eat("_")) return;
    p_peek_ident(buf);
    if (buf[0]) {
        p_ident();
        while (p_eat("::")) {
            if (p_starts("<")) break;
            p_ident();
        }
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
}
/* pattern: _ | mut name | literal | Some(p) |
 * None | Ok(p) | Err(p) | a..=b | p | p |
 * Path::Variant.  N_PAT: a=kind b=arg c=arg2 */
int p_pattern(void)
{
    int node, name, v, sign;
    char buf[32];
    errline = pline;
    if (p_eat("(")) {
        int head, inner;
        head = -1;
        if (!p_starts(")")) {
            for (;;) {
                inner = p_pattern();
                head = p_list_append(head, inner);
                if (!p_eat(",")) break;
                if (p_starts(")")) break;
            }
        }
        p_expect(")");
        node = newnode(N_PAT, P_TUPLE, head, 0);
        return p_pattern_or(node);
    }
    if (p_eat("_")) {
        node = newnode(N_PAT, P_WILD, 0, 0);
    } else if (p_keyword("mut") ||
               p_keyword("ref")) {
        int ismut;
        ismut = p_eat_keyword("mut");
        if (!ismut) p_eat_keyword("ref");
        p_eat_keyword("mut");
        name = p_ident();
        node = newnode(N_PAT, P_BIND, name,
                       ismut ? 1 : 0);
        return p_pattern_or(node);
    } else if (*pp == '"' || *pp == '\'') {
        /* string/char pattern: reuse expr parser
         * through a literal node */
        v = p_expr();
        node = newnode(N_PAT, P_LIT, v, 0);
        return p_pattern_or(node);
    } else if ((*pp >= '0' && *pp <= '9') ||
               (pp[0] == '-' && pp[1] >= '0' &&
                pp[1] <= '9')) {
        sign = 1;
        if (p_eat("-")) sign = -1;
        v = 0;
        while (*pp >= '0' && *pp <= '9') {
            v = v * 10 + (*pp - '0'); pp++;
        }
        while (is_alnum(*pp & 255)) pp++;
        if (p_eat("..=") || p_eat("..")) {
            int hi, hs;
            hs = 1;
            if (p_eat("-")) hs = -1;
            hi = 0;
            while (*pp >= '0' && *pp <= '9') {
                hi = hi * 10 + (*pp - '0'); pp++;
            }
            node = newnode(N_PAT, P_RANGE,
                           sign * v, hs * hi);
        } else {
            node = newnode(N_PAT, P_LIT,
                           newnode(N_NUM, sign * v,
                                   0, 0), 0);
        }
        return p_pattern_or(node);
    } else {
        p_peek_ident(buf);
        if (s_eq(buf, "true") || s_eq(buf, "false")) {
            p_ident();
            node = newnode(N_PAT, P_LIT,
                newnode(N_BOOL,
                        s_eq(buf, "true") ? 1 : 0,
                        0, 0), 0);
            return p_pattern_or(node);
        }
        if (s_eq(buf, "Some") || s_eq(buf, "Ok") ||
            s_eq(buf, "Err")) {
            int kind, inner;
            kind = s_eq(buf, "Some") ? P_SOME :
                   s_eq(buf, "Ok") ? P_OK : P_ERR;
            p_ident();
            p_expect("(");
            inner = p_pattern();
            p_expect(")");
            node = newnode(N_PAT, kind, inner, 0);
            return p_pattern_or(node);
        }
        if (s_eq(buf, "None")) {
            p_ident();
            node = newnode(N_PAT, P_NONE, 0, 0);
            return p_pattern_or(node);
        }
        name = p_ident();
        if (p_starts("::")) {
            char full[48]; int i, j;
            i = 0;
            for (j = 0; namebuf[name][j]; j++)
                full[i++] = namebuf[name][j];
            while (p_eat("::")) {
                int part;
                part = p_ident();
                full[i++] = ':'; full[i++] = ':';
                for (j = 0; namebuf[part][j] &&
                     i < 46; j++)
                    full[i++] = namebuf[part][j];
            }
            full[i] = 0;
            name = intern_name(full, i);
            if (p_eat("(")) {
                int inner;
                inner = p_pattern();
                p_expect(")");
                node = newnode(N_PAT, P_SOME,
                               inner, name);
            } else {
                node = newnode(N_PAT, P_PATH,
                               name, 0);
            }
            return p_pattern_or(node);
        }
        if (p_eat("@")) {
            int inner;
            inner = p_pattern();
            node = newnode(N_PAT, P_BIND, name, 0);
            nnext[node] = inner;
            return node;
        }
        node = newnode(N_PAT, P_BIND, name, 0);
        return p_pattern_or(node);
    }
    return p_pattern_or(node);
}
int p_pattern_or(int node)
{
    if (p_starts("||")) return node;
    if (p_eat("|")) {
        int rhs;
        rhs = p_pattern();
        return newnode(N_PAT, P_OR, node, rhs);
    }
    return node;
}
