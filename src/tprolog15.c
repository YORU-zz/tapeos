/* tprolog15.c - Tiny Prolog built-in
 * helpers. */
#include "tprolog.h"



int det(int ok, int rest, int barrier)
{
    if (errflag || haltflag)
        return 0;
    if (!ok)
        return 1;
    return solve_rest(rest, barrier);
}
int arg_d(int t, int i)
{
    return deref(term_arg(t, i));
}
int mk_list2(int a, int b)
{
    int first;
    first = heap_top;
    mk_node(T_INT, 0, 0);
    mk_node(T_INT, 0, 0);
    hx[first] = hx[a];
    hy[first] = hy[a];
    hx[first + 1] = hx[b];
    hy[first + 1] = hy[b];
    return mk_comp(atom_intern(".", 1), 2, first);
}
int empty_list(void)
{
    return mk_atom(atom_intern("[]", 2));
}
int list_from_atoms(char *s, int codes)
{
    int tail;
    int i;
    int n;
    n = s_len(s);
    tail = empty_list();
    for (i = n - 1; i >= 0; i--) {
        int e;
        if (codes) {
            e = mk_int(s[i] & 255);
        } else {
            char b[2];
            b[0] = s[i];
            b[1] = 0;
            e = mk_atom(atom_intern(b, 1));
        }
        tail = mk_list2(e, tail);
    }
    return tail;
}
int codes_to_buf(int t, char *buf, int cap,
                        int atoms)
{
    int n;
    n = 0;
    for (;;) {
        int h;
        t = deref(t);
        if (term_type(t) == T_ATOM &&
            s_eq(atom_name(term_val(t)), "[]"))
            break;
        if (term_type(t) != T_COMP ||
            term_arity(t) != 2 ||
            !s_eq(atom_name(term_val(t)), "."))
            return -1;
        h = deref(term_arg(t, 0));
        if (atoms) {
            char *s;
            if (term_type(h) != T_ATOM)
                return -1;
            s = atom_name(term_val(h));
            if (s_len(s) != 1)
                return -1;
            if (n < cap - 1)
                buf[n] = s[0];
        } else {
            if (term_type(h) != T_INT)
                return -1;
            if (n < cap - 1)
                buf[n] = hy[h] & 255;
        }
        n++;
        t = term_arg(t, 1);
    }
    if (n >= cap)
        return -1;
    buf[n] = 0;
    return n;
}
int sort_list_term(int t, int dedup)
{
    int elems[64];
    int n;
    int i;
    int j;
    int list;
    n = 0;
    while (term_type(deref(t)) == T_COMP &&
           term_arity(deref(t)) == 2 &&
           s_eq(atom_name(term_val(deref(t))),
                ".") &&
           n < 64) {
        elems[n] = term_arg(deref(t), 0);
        n++;
        t = term_arg(deref(t), 1);
    }
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (term_compare(elems[j], elems[i]) < 0) {
                int tmp;
                tmp = elems[i];
                elems[i] = elems[j];
                elems[j] = tmp;
            }
    list = empty_list();
    for (i = n - 1; i >= 0; i--) {
        if (dedup && i + 1 < n &&
            term_compare(elems[i], elems[i + 1]) == 0)
            continue;
        list = mk_list2(elems[i], list);
    }
    return list;
}
int is_ground(int t)
{
    int i;
    t = deref(t);
    if (term_type(t) == T_VAR)
        return 0;
    if (term_type(t) == T_COMP)
        for (i = 0; i < term_arity(t); i++)
            if (!is_ground(term_arg(t, i)))
                return 0;
    return 1;
}
int collect_vars(int t, int *vars, int n)
{
    int i;
    int j;
    t = deref(t);
    if (term_type(t) == T_VAR) {
        for (j = 0; j < n; j++)
            if (vars[j] == term_val(t))
                return n;
        if (n < 32) {
            vars[n] = term_val(t);
            n++;
        }
        return n;
    }
    if (term_type(t) == T_COMP)
        for (i = 0; i < term_arity(t); i++)
            n = collect_vars(term_arg(t, i),
                             vars, n);
    return n;
}
void print_clause(int i)
{
    int saved;
    saved = writeq_flag;
    writeq_flag = 1;
    print_term(chead[i]);
    if (cbody[i] >= 0) {
        out_s(" :-\r\n    ");
        print_term(cbody[i]);
    }
    out_s(".\r\n");
    writeq_flag = saved;
}
int next_char(void)
{
    if (inpos >= inlen) {
        int n;
        n = __cc_getlin(inbuf, 127);
        if (n < 0)
            return -1;
        inlen = n;
        inpos = 0;
        if (inlen == 0)
            return '\n';
    }
    return inbuf[inpos++] & 255;
}
