/* tprolog13.c - Tiny Prolog operator
 * parser. */
#include "tprolog.h"

static char opnames[] =
    ":- :- ?- ; -> *-> , \\+ = \\= == \\== @< @> @=< @>= is =:= =\\= < > =< >= =.. : + - /\\ \\/ * \057\057 / mod rem div << >> ** ^";
static int op_eq(int idx, char *buf)
{
    int i;
    int j;
    i = 0;
    while (idx > 0) {
        while (opnames[i] && opnames[i] != ' ')
            i++;
        i++;
        idx--;
    }
    j = 0;
    while (buf[j] && opnames[i + j] == buf[j])
        j++;
    return buf[j] == 0 &&
        (opnames[i + j] == ' ' ||
         opnames[i + j] == 0);
}

static int opprec[] = {1200,1200,1200,1100,1050,1050,1000,900,700,700,700,700,700,700,700,700,700,700,700,700,700,700,700,700,600,500,500,500,500,400,400,400,400,400,400,400,400,200,200, 0};
static int opkind[] = {0,3,3,1,1,1,1,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,2,2,2,2,2,2,2,2,2,2,2,2,1,1, 0};
static int peek_op(char *buf, int *len)
{
    char *save;
    int i;
    int n;
    save = pp;
    skip_ws();
    n = 0;
    if (*pp == ';' || *pp == ',') {
        buf[0] = *pp;
        buf[1] = 0;
        *len = 1;
        pp = save;
        return 1;
    }
    if (is_alpha(*pp & 255) &&
        *pp >= 'a' && *pp <= 'z') {
        while (is_alnum(*pp & 255) && n < 7) {
            buf[n] = *pp;
            n++;
            pp++;
        }
        buf[n] = 0;
        *len = n;
        pp = save;
        for (i = 0; i < 39; i++)
            if (op_eq(i, buf))
                return 1;
        return 0;
    }
    while (is_sym(*pp & 255) && n < 7) {
        if (pp[0] == '/' && pp[1] == '*')
            break;
        buf[n] = *pp;
        n++;
        pp++;
    }
    buf[n] = 0;
    *len = n;
    pp = save;
    if (n == 0)
        return 0;
    for (i = 0; i < 39; i++)
        if (op_eq(i, buf))
            return 1;
    return 0;
}
int parse_term_prec(int maxprec)
{
    int left;
    char buf[8];
    int len;
    int i;
    skip_ws();
    /* prefix operators */
    if (peek_op(buf, &len)) {
        for (i = 0; i < 39; i++) {
            if (op_eq(i, buf) &&
                (opkind[i] == 3 ||
                 opkind[i] == 4) &&
                opprec[i] <= maxprec) {
                int arg;
                int args[1];
                int subprec;
                skip_ws();
                pp += len;
                subprec = opkind[i] == 3 ?
                    opprec[i] - 1 : opprec[i];
                arg = parse_term_prec(subprec);
                args[0] = arg;
                left = mk_comp_args(
                    atom_intern(buf, len), args, 1);
                goto infix;
            }
        }
        if ((s_eq(buf, "-") || s_eq(buf, "+") ||
             s_eq(buf, "\\")) && 200 <= maxprec) {
            int arg;
            int args[1];
            skip_ws();
            pp += len;
            arg = parse_term_prec(200);
            args[0] = arg;
            left = mk_comp_args(
                atom_intern(buf, len), args, 1);
            goto infix;
        }
    }
    left = parse_primary();
infix:
    for (;;) {
        int found;
        if (errflag)
            return left;
        if (!peek_op(buf, &len))
            return left;
        found = -1;
        for (i = 0; i < 39; i++) {
            if (op_eq(i, buf) &&
                opkind[i] <= 2 &&
                opprec[i] <= maxprec) {
                found = i;
                break;
            }
        }
        if (found < 0)
            return left;
        {
            int right;
            int args[2];
            int subprec;
            skip_ws();
            pp += len;
            if (opkind[found] == 0)
                subprec = opprec[found] - 1;
            else if (opkind[found] == 1)
                subprec = opprec[found];
            else
                subprec = opprec[found] - 1;
            right = parse_term_prec(subprec);
            args[0] = left;
            args[1] = right;
            left = mk_comp_args(
                atom_intern(buf, len), args, 2);
        }
    }
}
