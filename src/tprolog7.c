/* tprolog7.c - Tiny Prolog sentence
 * runner. */
#include "tprolog.h"

static void add_clause(int head, int body)
{
    int h;
    int b;
    if (nclause >= MAXCLAUSE) {
        seterr("too many clauses");
        return;
    }
    h = copy_term_perm(head);
    b = body >= 0 ? copy_term_perm(body) : -1;
    /* copy_term_perm resets the var map;
       head/body shared variables must keep
       identity, so copy as one :- term when
       a body exists.  Handled by caller. */
    chead[nclause] = h;
    cbody[nclause] = b;
    cdel[nclause] = 0;
    nclause++;
}
static int run_query_q(int goal, int quiet)
{
    int mark_t;
    int mark_h;
    int mark_v;
    int i;
    mark_t = trail_top;
    mark_h = heap_top;
    mark_v = var_top;
    solcount = 0;
    if (quiet)
        suppress++;
    solve(goal, -1, 0);
    if (quiet)
        suppress--;
    if (errflag)
        return -1;
    if (solcount == 0 && !haltflag && !quiet) {
        out_s("false.\r\n");
    }
    trail_mark_restore(mark_t);
    heap_top = mark_h;
    var_top = mark_v;
    for (i = 0; i < nqvar; i++)
        bindv[qvvar[i]] = -1;
    return solcount > 0 ? 0 : 1;
}
/* Parse and run sentences from text.
 * Returns 0 ok, 1 a query failed, -1 error. */
int run_text(char *text, int interactive)
{
    int result;
    char *outer_pp;
    result = 0;
    outer_pp = pp;
    pp = text;
    for (;;) {
        int t;
        int save_h;
        int save_v;
        skip_ws();
        if (*pp == 0)
            break;
        if (haltflag)
            break;
        npv = 0;
        nqvar = 0;
        parse_query_vars = 0;
        save_h = heap_top;
        save_v = var_top;
        /* look ahead for ?- to record vars */
        {
            char *save;
            save = pp;
            skip_ws();
            if (pp[0] == '?' && pp[1] == '-') {
                parse_query_vars = 1;
                if (interactive)
                    parse_query_vars = 1;
            }
            pp = save;
        }
        t = parse_term_prec(1200);
        skip_ws();
        if (*pp == '.') {
            pp++;
        } else if (*pp != 0) {
            seterr("missing . at end of clause");
        }
        if (errflag) {
            int i;
            int n;
            n = s_len(errmsg);
            if (n < 40) {
                errmsg[n] = ' ';
                errmsg[n + 1] = 'n';
                errmsg[n + 2] = 'e';
                errmsg[n + 3] = 'a';
                errmsg[n + 4] = 'r';
                errmsg[n + 5] = ' ';
                n += 6;
                for (i = 0; pp[i] && i < 16 &&
                     n < 62; i++) {
                    errmsg[n] =
                        pp[i] == '\n' ? ' ' : pp[i];
                    n++;
                }
                errmsg[n] = 0;
            }
            heap_top = save_h;
            var_top = save_v;
            pp = outer_pp;
            return -1;
        }
        t = deref(t);
        if (term_type(t) == T_COMP &&
            s_eq(atom_name(term_val(t)), "?-") &&
            term_arity(t) == 1) {
            int r;
            r = run_query_q(term_arg(t, 0), 0);
            if (r < 0) {
                pp = outer_pp;
                return -1;
            }
            if (r == 1)
                result = 1;
            heap_top = save_h;
            var_top = save_v;
        } else if (term_type(t) == T_COMP &&
                   s_eq(atom_name(term_val(t)),
                        ":-") &&
                   term_arity(t) == 1) {
            int r;
            nqvar = 0;
            r = run_query_q(term_arg(t, 0), 1);
            if (r < 0) {
                pp = outer_pp;
                return -1;
            }
            if (r == 1)
                result = 1;
            heap_top = save_h;
            var_top = save_v;
        } else if (term_type(t) == T_COMP &&
                   s_eq(atom_name(term_val(t)),
                        ":-") &&
                   term_arity(t) == 2) {
            /* copy whole :- term so head/body
               variables stay shared */
            int whole;
            whole = copy_term_perm(t);
            if (nclause >= MAXCLAUSE) {
                seterr("too many clauses");
                pp = outer_pp;
                return -1;
            }
            chead[nclause] = term_arg(whole, 0);
            cbody[nclause] = term_arg(whole, 1);
            cdel[nclause] = 0;
            nclause++;
            heap_top = save_h;
            var_top = save_v;
        } else {
            /* fact */
            if (term_type(t) != T_ATOM &&
                term_type(t) != T_COMP) {
                seterr("clause head must be callable");
                pp = outer_pp;
                return -1;
            }
            add_clause(t, -1);
            if (errflag) {
                pp = outer_pp;
                return -1;
            }
            heap_top = save_h;
            var_top = save_v;
        }
    }
    pp = outer_pp;
    return result;
}
int parse_text_term(char *text)
{
    int t;
    char *outer_pp;
    outer_pp = pp;
    pp = text;
    npv = 0;
    parse_query_vars = 0;
    t = parse_term_prec(1200);
    pp = outer_pp;
    return t;
}
