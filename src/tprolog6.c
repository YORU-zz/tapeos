/* tprolog6.c - Tiny Prolog term copy,
 * printing, arithmetic, init. */
#include "tprolog.h"

/* Copy a term, renaming variables through a
 * small map.  to_perm selects the clause
 * region; clause-template variables (small
 * local ids) become fresh search variables,
 * and search variables become template ids. */
static int copy_rec(int t, int to_perm, int do_deref)
{
    int i;
    int first;
    int arity;
    int saved_perm;
    if (do_deref)
        t = deref(t);
    if (term_type(t) == T_VAR) {
        int id;
        id = term_val(t);
        for (i = 0; i < copy_map_n; i++)
            if (copy_map_old[i] == id)
                return copy_map_new[i];
        saved_perm = alloc_perm;
        alloc_perm = to_perm;
        if (to_perm) {
            int nid;
            nid = copy_map_n;
            first = mk_node(T_VAR, nid, 0);
        } else {
            first = mk_var();
        }
        alloc_perm = saved_perm;
        if (copy_map_n < 64) {
            copy_map_old[copy_map_n] = id;
            copy_map_new[copy_map_n] = first;
            copy_map_n++;
        }
        return first;
    }
    if (term_type(t) == T_INT) {
        saved_perm = alloc_perm;
        alloc_perm = to_perm;
        first = mk_int(hy[t]);
        alloc_perm = saved_perm;
        return first;
    }
    if (term_type(t) == T_ATOM) {
        saved_perm = alloc_perm;
        alloc_perm = to_perm;
        first = mk_atom(term_val(t));
        alloc_perm = saved_perm;
        return first;
    }
    arity = term_arity(t);
    /* reserve argument slots first so they
       stay contiguous */
    saved_perm = alloc_perm;
    alloc_perm = to_perm;
    first = to_perm ? perm_top : heap_top;
    for (i = 0; i < arity; i++)
        mk_node(T_INT, 0, 0);
    alloc_perm = saved_perm;
    for (i = 0; i < arity; i++) {
        int sub;
        sub = copy_rec(term_arg(t, i), to_perm, do_deref);
        hx[first + i] = hx[sub];
        hy[first + i] = hy[sub];
    }
    saved_perm = alloc_perm;
    alloc_perm = to_perm;
    i = mk_comp(term_val(t), arity, first);
    alloc_perm = saved_perm;
    return i;
}
int copy_term_search(int t)
{
    /* clause template -> search: no deref */
    copy_map_n = 0;
    return copy_rec(t, 0, 0);
}
int copy_term_fresh(int t)
{
    copy_map_n = 0;
    return copy_rec(t, 0, 1);
}
int copy_term_perm(int t)
{
    copy_map_n = 0;
    return copy_rec(t, 1, 1);
}
int copy_clause_pair(int head, int body)
{
    int args[2];
    int first;
    int i;
    copy_map_n = 0;
    args[0] = copy_rec(head, 0, 0);
    args[1] = copy_rec(body, 0, 0);
    first = heap_top;
    for (i = 0; i < 2; i++)
        mk_node(T_INT, 0, 0);
    for (i = 0; i < 2; i++) {
        hx[first + i] = hx[args[i]];
        hy[first + i] = hy[args[i]];
    }
    return mk_comp(atom_intern(":-", 2), 2, first);
}
static int atom_needs_quote(char *s)
{
    int i;
    if (s[0] == 0)
        return 1;
    if (s_eq(s, "[]") || s_eq(s, "{}") ||
        s_eq(s, "!") || s_eq(s, ";"))
        return 0;
    if (!(s[0] >= 'a' && s[0] <= 'z'))
        return 1;
    for (i = 0; s[i]; i++) {
        int c;
        c = s[i] & 255;
        if (!((c >= 'a' && c <= 'z') ||
              (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '_'))
            return 1;
    }
    return 0;
}
static void print_atom(int a)
{
    char *s;
    int i;
    s = atom_name(a);
    if ((writeq_flag || s[0] == 0) &&
        atom_needs_quote(s)) {
        out_c('\'');
        for (i = 0; s[i]; i++) {
            if (s[i] == '\'' || s[i] == '\\')
                out_c('\\');
            out_c(s[i] & 255);
        }
        out_c('\'');
        return;
    }
    out_s(s);
}
void print_term(int t)
{
    int i;
    int dot;
    t = deref(t);
    if (term_type(t) == T_VAR) {
        out_c('_');
        out_i(term_val(t));
        return;
    }
    if (term_type(t) == T_INT) {
        out_i(hy[t]);
        return;
    }
    if (term_type(t) == T_ATOM) {
        print_atom(term_val(t));
        return;
    }
    dot = atom_intern(".", 1);
    if (term_val(t) == dot && term_arity(t) == 2) {
        out_c('[');
        for (;;) {
            print_term(term_arg(t, 0));
            t = deref(term_arg(t, 1));
            if (term_type(t) == T_ATOM &&
                s_eq(atom_name(term_val(t)),
                     "[]"))
                break;
            if (term_type(t) == T_COMP &&
                term_val(t) == dot &&
                term_arity(t) == 2) {
                out_s(", ");
                continue;
            }
            out_s("|");
            print_term(t);
            break;
        }
        out_c(']');
        return;
    }
    print_atom(term_val(t));
    out_c('(');
    for (i = 0; i < term_arity(t); i++) {
        if (i)
            out_s(", ");
        print_term(term_arg(t, i));
    }
    out_c(')');
}
void print_term_q(int t)
{
    int saved;
    saved = writeq_flag;
    writeq_flag = 1;
    print_term(t);
    writeq_flag = saved;
}
