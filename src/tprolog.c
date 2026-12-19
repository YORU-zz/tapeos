/* tprolog.c - Tiny Prolog: a small Prolog
 * interpreter for TapeOS, written in C for CC.
 * Reproduction-side flavour (language shelf),
 * not a novel mechanism.
 *
 * Core: terms (atom / integer / variable /
 * compound / list), unification with occurs
 * check, SLD resolution with backtracking,
 * cut, negation as failure, disjunction,
 * if-then-else, once, findall, forall,
 * arithmetic, assert/retract, listing.
 * Integers are 16 bit.  No floats, modules,
 * DCG, tabling or attributed variables.
 *
 * Usage (82 argument convention; argument
 * form runs to completion, no interactive
 * input; stdout is the program's own output
 * plus query answers):
 *   TPROLOG FILE.PRO [ARGS...]
 *   TPROLOG -c 'parent(tom,bob). ?- parent(tom,X).'
 *   TPROLOG -V
 *   TPROLOG            (interactive ?- prompt)
 */
#include "tprolog.h"

int hx[HEAPN];
int hy[HEAPN];
int perm_top;
int heap_top;
int alloc_perm;
char atompool[ATOMPOOL];
int atomoff[MAXATOM];
int natom;
int bindv[MAXVARID];
int trail[MAXVARID];
int trail_top;
int var_top;
int chead[MAXCLAUSE];
int cbody[MAXCLAUSE];
int cdel[MAXCLAUSE];
int nclause;
int dynatom[32];
int dynarity[32];
int ndyn;
char srcbuf[SRCSZ];
char conbuf[CONSZ];
int errflag;
char errmsg[64];
int haltflag;
int haltcode;
int suppress;
int solcount;
int depth;
int frame_counter;
int cut_frame;
int stop_token;
int stop_active;
char qvname[MAXQVAR][16];
int qvvar[MAXQVAR];
int nqvar;
int progargc;
char **progargv;
int out_mode;
char collbuf[COLLBUF];
int coll_len;
int coll_off[MAXCOLL];
int ncoll;
int writeq_flag;
int atompool_top;

int s_len(char *s)
{
    int n;
    n = 0;
    while (s[n])
        n++;
    return n;
}
int s_eq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return a[i] == b[i];
}
void s_cpy(char *d, char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
void out_c(int c)
{
    if (out_mode == 1) {
        if (coll_len < COLLBUF - 1) {
            collbuf[coll_len] = c;
            coll_len++;
            collbuf[coll_len] = 0;
        }
        return;
    }
    __cc_conout(c & 255);
}
void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++)
        out_c(s[i] & 255);
}
void out_i(int v)
{
    char buf[8];
    int n;
    int neg;
    n = 0;
    neg = 0;
    if (v == 0) {
        out_c('0');
        return;
    }
    if (v < 0) {
        neg = 1;
        v = -v;
        if (v < 0) { /* -32768 */
            out_s("-32768");
            return;
        }
    }
    while (v > 0) {
        buf[n] = '0' + (v % 10);
        n++;
        v = v / 10;
    }
    if (neg)
        out_c('-');
    while (n > 0) {
        n--;
        out_c(buf[n]);
    }
}
void seterr(char *m)
{
    if (!errflag) {
        int i;
        errflag = 1;
        /* copy: the literal may live in an
           overlay that gets swapped out */
        for (i = 0; m[i] && i < 63; i++)
            errmsg[i] = m[i];
        errmsg[i] = 0;
    }
}
int atom_intern(char *s, int len)
{
    int i;
    int j;
    for (i = 0; i < natom; i++) {
        char *p;
        p = atompool + atomoff[i];
        j = 0;
        while (j < len && p[j] == s[j])
            j++;
        if (j == len && p[j] == 0)
            return i;
    }
    if (natom >= MAXATOM ||
        atompool_top + len + 1 >= ATOMPOOL) {
        seterr("atom table full");
        return 0;
    }
    atomoff[natom] = atompool_top;
    for (j = 0; j < len; j++)
        atompool[atompool_top + j] = s[j];
    atompool_top += len;
    atompool[atompool_top] = 0;
    atompool_top++;
    natom++;
    return natom - 1;
}
char *atom_name(int a)
{
    if (a < 0 || a >= natom)
        return "?";
    return atompool + atomoff[a];
}
int mk_node(int t, int v, int y)
{
    int idx;
    if (alloc_perm) {
        if (perm_top >= PERMN) {
            seterr("clause space full");
            return 0;
        }
        idx = perm_top;
        perm_top++;
    } else {
        if (heap_top >= HEAPN) {
            seterr("term heap full");
            return 0;
        }
        idx = heap_top;
        heap_top++;
    }
    hx[idx] = t * 4096 + v;
    hy[idx] = y;
    return idx;
}
int mk_var(void)
{
    int id;
    if (var_top >= MAXVARID) {
        seterr("too many variables");
        id = 0;
    } else {
        id = var_top;
        var_top++;
        bindv[id] = -1;
    }
    return mk_node(T_VAR, id, 0);
}
int mk_int(int v)
{
    return mk_node(T_INT, 0, v);
}
int mk_atom(int a)
{
    return mk_node(T_ATOM, a, 0);
}
int mk_comp(int a, int arity, int first)
{
    return mk_node(T_COMP, a, arity * 2048 + first);
}
int term_type(int t)
{
    return hx[t] / 4096;
}
int term_val(int t)
{
    return hx[t] % 4096;
}
int term_arity(int t)
{
    if (term_type(t) != T_COMP)
        return 0;
    return hy[t] / 2048;
}
int term_arg(int t, int i)
{
    return hy[t] % 2048 + i;
}
int deref(int t)
{
    while (term_type(t) == T_VAR &&
           bindv[term_val(t)] >= 0)
        t = bindv[term_val(t)];
    return t;
}
static int occurs(int varid, int t)
{
    int i;
    t = deref(t);
    if (term_type(t) == T_VAR)
        return term_val(t) == varid;
    if (term_type(t) == T_COMP) {
        for (i = 0; i < term_arity(t); i++)
            if (occurs(varid, term_arg(t, i)))
                return 1;
    }
    return 0;
}
static int bind_var(int varid, int t)
{
    if (occurs(varid, t))
        return 0;
    bindv[varid] = t;
    if (trail_top < MAXVARID) {
        trail[trail_top] = varid;
        trail_top++;
    }
    return 1;
}
void trail_mark_restore(int mark)
{
    while (trail_top > mark) {
        trail_top--;
        bindv[trail[trail_top]] = -1;
    }
}
int unify(int a, int b)
{
    int i;
    a = deref(a);
    b = deref(b);
    if (term_type(a) == T_VAR) {
        if (term_type(b) == T_VAR &&
            term_val(a) == term_val(b))
            return 1;
        return bind_var(term_val(a), b);
    }
    if (term_type(b) == T_VAR)
        return bind_var(term_val(b), a);
    if (term_type(a) != term_type(b))
        return 0;
    if (term_type(a) == T_INT)
        return hy[a] == hy[b];
    if (term_type(a) == T_ATOM)
        return term_val(a) == term_val(b);
    if (term_type(a) == T_COMP) {
        if (term_val(a) != term_val(b) ||
            term_arity(a) != term_arity(b))
            return 0;
        for (i = 0; i < term_arity(a); i++)
            if (!unify(term_arg(a, i),
                       term_arg(b, i)))
                return 0;
        return 1;
    }
    return 0;
}
int term_equal(int a, int b)
{
    int i;
    a = deref(a);
    b = deref(b);
    if (term_type(a) != term_type(b))
        return 0;
    if (term_type(a) == T_VAR)
        return term_val(a) == term_val(b);
    if (term_type(a) == T_INT)
        return hy[a] == hy[b];
    if (term_type(a) == T_ATOM)
        return term_val(a) == term_val(b);
    if (term_type(a) == T_COMP) {
        if (term_val(a) != term_val(b) ||
            term_arity(a) != term_arity(b))
            return 0;
        for (i = 0; i < term_arity(a); i++)
            if (!term_equal(term_arg(a, i),
                            term_arg(b, i)))
                return 0;
        return 1;
    }
    return 0;
}
static int atom_cmp(int a, int b)
{
    char *x;
    char *y;
    int i;
    x = atom_name(a);
    y = atom_name(b);
    i = 0;
    while (x[i] && x[i] == y[i])
        i++;
    if ((x[i] & 255) < (y[i] & 255))
        return -1;
    if ((x[i] & 255) > (y[i] & 255))
        return 1;
    return 0;
}
static int type_rank(int t)
{
    /* var < int < atom < compound */
    if (t == T_VAR)
        return 0;
    if (t == T_INT)
        return 1;
    if (t == T_ATOM)
        return 2;
    return 3;
}
int term_compare(int a, int b)
{
    int ra;
    int rb;
    int i;
    int c;
    a = deref(a);
    b = deref(b);
    ra = type_rank(term_type(a));
    rb = type_rank(term_type(b));
    if (ra != rb)
        return ra < rb ? -1 : 1;
    if (term_type(a) == T_VAR) {
        if (term_val(a) == term_val(b))
            return 0;
        return term_val(a) < term_val(b) ? -1 : 1;
    }
    if (term_type(a) == T_INT) {
        if (hy[a] == hy[b])
            return 0;
        return hy[a] < hy[b] ? -1 : 1;
    }
    if (term_type(a) == T_ATOM)
        return atom_cmp(term_val(a), term_val(b));
    if (term_arity(a) != term_arity(b))
        return term_arity(a) < term_arity(b) ? -1 : 1;
    c = atom_cmp(term_val(a), term_val(b));
    if (c)
        return c;
    for (i = 0; i < term_arity(a); i++) {
        c = term_compare(term_arg(a, i),
                         term_arg(b, i));
        if (c)
            return c;
    }
    return 0;
}
int is_list_term(int t)
{
    int dot;
    dot = atom_intern(".", 1);
    for (;;) {
        t = deref(t);
        if (term_type(t) == T_ATOM &&
            s_eq(atom_name(term_val(t)), "[]"))
            return 1;
        if (term_type(t) == T_COMP &&
            term_val(t) == dot &&
            term_arity(t) == 2) {
            t = term_arg(t, 1);
            continue;
        }
        return 0;
    }
}
int list_len(int t)
{
    int dot;
    int n;
    dot = atom_intern(".", 1);
    n = 0;
    for (;;) {
        t = deref(t);
        if (term_type(t) == T_ATOM &&
            s_eq(atom_name(term_val(t)), "[]"))
            return n;
        if (term_type(t) == T_COMP &&
            term_val(t) == dot &&
            term_arity(t) == 2) {
            n++;
            t = term_arg(t, 1);
            continue;
        }
        return -1;
    }
}
char pvname[32][16];
int pvvar[32];
int neg_found;
int forall_failed;
int cut_lo[64];
int cut_hi[64];
int ncut;
int copy_map_old[64];
int copy_map_new[64];
int copy_map_n;
char inbuf[128];
int inpos;
int inlen;
int rand_state;
int consult_depth;
char *pp;
int npv;
int parse_query_vars;
int arith_ok;
