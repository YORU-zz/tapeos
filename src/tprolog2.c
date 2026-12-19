/* tprolog2.c - Tiny Prolog parser and
 * sentence runner. */
#include "tprolog.h"


int is_alpha(int c)
{
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') || c == '_';
}
int is_alnum(int c)
{
    return is_alpha(c) || (c >= '0' && c <= '9');
}
int is_sym(int c)
{
    return c == '#' || c == '$' || c == '&' ||
           c == '*' || c == '+' || c == '-' ||
           c == '.' || c == '/' || c == ':' ||
           c == '<' || c == '=' || c == '>' ||
           c == '?' || c == '@' || c == '^' ||
           c == '\\' || c == '~';
}
void skip_ws(void)
{
    for (;;) {
        while (*pp == ' ' || *pp == '\t' ||
               *pp == '\r' || *pp == '\n')
            pp++;
        if (*pp == '%') {
            while (*pp && *pp != '\n')
                pp++;
            continue;
        }
        if (pp[0] == '/' && pp[1] == '*') {
            pp += 2;
            while (*pp &&
                   !(pp[0] == '*' && pp[1] == '/'))
                pp++;
            if (*pp)
                pp += 2;
            continue;
        }
        if (pp[0] == '#' && pp[1] == '!') {
            while (*pp && *pp != '\n')
                pp++;
            continue;
        }
        break;
    }
}

int mk_comp_args(int atom, int *args,
                        int nargs)
{
    int first;
    int i;
    first = heap_top;
    if (alloc_perm)
        first = perm_top;
    for (i = 0; i < nargs; i++)
        mk_node(T_INT, 0, 0);
    for (i = 0; i < nargs; i++) {
        hx[first + i] = hx[args[i]];
        hy[first + i] = hy[args[i]];
    }
    return mk_comp(atom, nargs, first);
}
static int find_pvar(char *name)
{
    int i;
    for (i = 0; i < npv; i++)
        if (s_eq(pvname[i], name))
            return pvvar[i];
    if (npv >= 32) {
        seterr("too many variables in clause");
        return mk_var();
    }
    s_cpy(pvname[npv], name);
    pvvar[npv] = mk_var();
    npv++;
    if (parse_query_vars && nqvar < MAXQVAR &&
        !s_eq(name, "_")) {
        s_cpy(qvname[nqvar], name);
        qvvar[nqvar] = term_val(pvvar[npv - 1]);
        nqvar++;
    }
    return pvvar[npv - 1];
}
int parse_primary(void)
{
    int c;
    skip_ws();
    c = *pp & 255;
    if (c == '(') {
        int t;
        pp++;
        t = parse_term_prec(1200);
        skip_ws();
        if (*pp == ')')
            pp++;
        else
            seterr("missing )");
        return t;
    }
    if (c == '{') {
        int t;
        int args[1];
        pp++;
        skip_ws();
        if (*pp == '}') {
            pp++;
            return mk_atom(atom_intern("{}", 2));
        }
        t = parse_term_prec(1200);
        skip_ws();
        if (*pp == '}')
            pp++;
        else
            seterr("missing }");
        args[0] = t;
        return mk_comp_args(atom_intern("{}", 2),
                            args, 1);
    }
    if (c == '[') {
        int elems[32];
        int n;
        int tail;
        int i;
        pp++;
        skip_ws();
        if (*pp == ']') {
            pp++;
            return mk_atom(atom_intern("[]", 2));
        }
        n = 0;
        tail = -1;
        for (;;) {
            if (n >= 32) {
                seterr("list literal too long");
                break;
            }
            elems[n] = parse_term_prec(999);
            n++;
            skip_ws();
            if (*pp == ',') {
                pp++;
                continue;
            }
            if (*pp == '|') {
                pp++;
                tail = parse_term_prec(999);
            }
            break;
        }
        skip_ws();
        if (*pp == ']')
            pp++;
        else
            seterr("missing ]");
        if (tail < 0)
            tail = mk_atom(atom_intern("[]", 2));
        for (i = n - 1; i >= 0; i--) {
            int args[2];
            args[0] = elems[i];
            args[1] = tail;
            tail = mk_comp_args(
                atom_intern(".", 1), args, 2);
        }
        return tail;
    }
    if (c >= '0' && c <= '9') {
        int v;
        v = 0;
        if (pp[0] == '0' && pp[1] == 'x') {
            pp += 2;
            while (is_alnum(*pp & 255)) {
                int d;
                d = *pp & 255;
                if (d >= '0' && d <= '9')
                    d -= '0';
                else if (d >= 'a' && d <= 'f')
                    d -= 'a' - 10;
                else if (d >= 'A' && d <= 'F')
                    d -= 'A' - 10;
                else
                    break;
                v = v * 16 + d;
                pp++;
            }
            return mk_int(v);
        }
        if (pp[0] == '0' && pp[1] == '\'') {
            v = pp[2] & 255;
            pp += 3;
            return mk_int(v);
        }
        while (*pp >= '0' && *pp <= '9') {
            v = v * 10 + (*pp - '0');
            pp++;
        }
        return mk_int(v);
    }
    if (c == '"') {
        /* double-quoted: list of codes */
        int codes[64];
        int n;
        int tail;
        int i;
        pp++;
        n = 0;
        while (*pp && *pp != '"' && n < 64) {
            if (*pp == '\\' && pp[1]) {
                pp++;
                if (*pp == 'n')
                    codes[n] = '\n';
                else if (*pp == 't')
                    codes[n] = '\t';
                else if (*pp == 'r')
                    codes[n] = '\r';
                else
                    codes[n] = *pp & 255;
            } else
                codes[n] = *pp & 255;
            n++;
            pp++;
        }
        if (*pp == '"')
            pp++;
        tail = mk_atom(atom_intern("[]", 2));
        for (i = n - 1; i >= 0; i--) {
            int args[2];
            args[0] = mk_int(codes[i]);
            args[1] = tail;
            tail = mk_comp_args(
                atom_intern(".", 1), args, 2);
        }
        return tail;
    }
    if (c == '\'') {
        char buf[48];
        int n;
        pp++;
        n = 0;
        while (*pp && n < 47) {
            if (*pp == '\'') {
                if (pp[1] == '\'') {
                    buf[n] = '\'';
                    n++;
                    pp += 2;
                    continue;
                }
                pp++;
                break;
            }
            if (*pp == '\\' && pp[1]) {
                pp++;
                if (*pp == 'n')
                    buf[n] = '\n';
                else if (*pp == 't')
                    buf[n] = '\t';
                else
                    buf[n] = *pp;
                n++;
                pp++;
                continue;
            }
            buf[n] = *pp;
            n++;
            pp++;
        }
        buf[n] = 0;
        return mk_atom(atom_intern(buf, n));
    }
    return parse_name_primary(c);
}

int parse_name_primary(int c)
{
    if (c == '!' || c == ';') {
        pp++;
        return mk_atom(atom_intern(pp - 1, 1));
    }
    if (is_alpha(c)) {
        char buf[48];
        int n;
        n = 0;
        while (is_alnum(*pp & 255) && n < 47) {
            buf[n] = *pp;
            n++;
            pp++;
        }
        buf[n] = 0;
        if ((buf[0] >= 'A' && buf[0] <= 'Z') ||
            buf[0] == '_') {
            if (s_eq(buf, "_"))
                return mk_var();
            return find_pvar(buf);
        }
        skip_ws();
        if (*pp == '(') {
            int args[15];
            int nargs;
            int atom;
            atom = atom_intern(buf, n);
            pp++;
            nargs = 0;
            for (;;) {
                if (nargs >= 15) {
                    seterr("too many arguments");
                    break;
                }
                args[nargs] = parse_term_prec(999);
                nargs++;
                skip_ws();
                if (*pp == ',') {
                    pp++;
                    continue;
                }
                break;
            }
            skip_ws();
            if (*pp == ')')
                pp++;
            else
                seterr("missing )");
            return mk_comp_args(atom, args, nargs);
        }
        return mk_atom(atom_intern(buf, n));
    }
    if (is_sym(c)) {
        char buf[8];
        int n;
        n = 0;
        while (is_sym(*pp & 255) && n < 7) {
            /* stop before comment start */
            if (pp[0] == '/' && pp[1] == '*')
                break;
            buf[n] = *pp;
            n++;
            pp++;
        }
        buf[n] = 0;
        /* a lone '.' ends the sentence */
        if (s_eq(buf, ".")) {
            pp--;
            seterr("unexpected .");
            return mk_atom(atom_intern("true", 4));
        }
        skip_ws();
        if (*pp == '(') {
            int args[15];
            int nargs;
            int atom;
            atom = atom_intern(buf, n);
            pp++;
            nargs = 0;
            for (;;) {
                if (nargs >= 15)
                    break;
                args[nargs] = parse_term_prec(999);
                nargs++;
                skip_ws();
                if (*pp == ',') {
                    pp++;
                    continue;
                }
                break;
            }
            skip_ws();
            if (*pp == ')')
                pp++;
            else
                seterr("missing )");
            return mk_comp_args(atom, args, nargs);
        }
        return mk_atom(atom_intern(buf, n));
    }
    seterr("syntax error");
    if (*pp)
        pp++;
    return mk_atom(atom_intern("true", 4));
}
