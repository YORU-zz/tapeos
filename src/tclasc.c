/* tclasc.c - Tiny Pascal type/var/const
 * declaration parsing, split from tclasa.c
 * for CC's per-file relocation cap (B37). */
#include "tclas.h"
#define MAXPROC 12
#define MAXTYPE 8
#define MAXFIELD 8
#define TK_RECORD 0
#define TK_SET 1
#define TK_PTR 2
#define TK_REAL 3
#define TK_TEXT 4
#define TK_INT 5
#define TK_STR 6
#define HEAPN 64
extern char tname[MAXTYPE][NAMELEN];
extern int tkind[MAXTYPE];
extern char tfield[MAXTYPE][MAXFIELD][NAMELEN];
extern int tfieldtype[MAXTYPE][MAXFIELD];
extern int tnfield[MAXTYPE];
extern int ntype;
extern int pas_flow;
int pas_find_type(char *name);
void pas_skip_sep(void);
int pas_pkw(char *w);
int pas_ppeek(char *w);
int pas_parse_type_spec(int ti)
{
    char name[NAMELEN];
    pas_skip_sep();
    if (pas_pkw("RECORD")) {
        int nf;
        nf = 0;
        for (;;) {
            static char fnames[MAXFIELD][NAMELEN];
            int nn;
            int i;
            int ft;
            pas_skip_sep();
            if (pas_ppeek("END")) {
                pas_pkw("END");
                break;
            }
            if (*ep == ';') {
                ep++;
                continue;
            }
            nn = 0;
            for (;;) {
                pas_skip_sep();
                read_name(name);
                if (!name[0])
                    break;
                if (nn < MAXFIELD)
                    s_ncpy(fnames[nn++], name,
                           NAMELEN);
                pas_skip_sep();
                if (*ep == ',') {
                    ep++;
                    continue;
                }
                break;
            }
            pas_skip_sep();
            if (*ep == ':')
                ep++;
            ft = pas_parse_type_spec(-1);
            if (ft != TK_STR && ft != TK_REAL)
                ft = TK_INT;
            for (i = 0; i < nn; i++) {
                if (ti >= 0 && nf < MAXFIELD) {
                    s_ncpy(tfield[ti][nf],
                           fnames[i], NAMELEN);
                    tfieldtype[ti][nf] = ft;
                    nf++;
                }
            }
            pas_skip_sep();
            if (*ep == ';')
                ep++;
        }
        if (ti >= 0)
            tnfield[ti] = nf;
        return TK_RECORD;
    }
    if (pas_pkw("SET")) {
        pas_pkw("OF");
        pas_skip_sep();
        read_name(name);
        return TK_SET;
    }
    if (*ep == '^') {
        ep++;
        pas_skip_sep();
        read_name(name);
        return TK_PTR;
    }
    if (pas_pkw("ARRAY")) {
        /* handled by the caller for dimension;
           here just consume the shape */
        int depth2;
        depth2 = 0;
        while (*ep) {
            if (*ep == '[')
                depth2++;
            else if (*ep == ']')
                depth2--;
            else if (depth2 == 0 &&
                     pas_ppeek("OF"))
                break;
            ep++;
        }
        pas_pkw("OF");
        return pas_parse_type_spec(-1);
    }
    pas_skip_sep();
    read_name(name);
    if (s_eq(name, "STRING") ||
        s_eq(name, "CHAR"))
        return TK_STR;
    if (s_eq(name, "REAL"))
        return TK_REAL;
    if (s_eq(name, "TEXT"))
        return TK_TEXT;
    if (s_eq(name, "INTEGER") ||
        s_eq(name, "BOOLEAN") ||
        s_eq(name, "BYTE") ||
        s_eq(name, "WORD"))
        return TK_INT;
    {
        int ti2;
        ti2 = pas_find_type(name);
        if (ti2 >= 0) {
            if (ti >= 0 &&
                tkind[ti2] == TK_RECORD) {
                int i;
                tnfield[ti] = tnfield[ti2];
                for (i = 0; i < tnfield[ti2];
                     i++) {
                    s_ncpy(tfield[ti][i],
                           tfield[ti2][i],
                           NAMELEN);
                    tfieldtype[ti][i] =
                        tfieldtype[ti2][i];
                }
            }
            return tkind[ti2];
        }
    }
    return TK_INT;
}
void pas_parse_type_decl(void)
{
    char name[NAMELEN];
    for (;;) {
        int ti;
        int kind;
        pas_skip_sep();
        read_name(name);
        if (!name[0])
            break;
        pas_skip_sep();
        if (*ep == '=')
            ep++;
        ti = pas_find_type(name);
        if (ti < 0 && ntype < MAXTYPE) {
            ti = ntype;
            ntype++;
            s_ncpy(tname[ti], name, NAMELEN);
            tnfield[ti] = 0;
        }
        kind = pas_parse_type_spec(ti);
        if (ti >= 0)
            tkind[ti] = kind;
        pas_skip_sep();
        if (*ep == ';')
            ep++;
        pas_skip_sep();
        if (pas_ppeek("BEGIN") ||
            pas_ppeek("PROCEDURE") ||
            pas_ppeek("FUNCTION") ||
            pas_ppeek("VAR") || pas_ppeek("CONST") ||
            pas_ppeek("TYPE") || *ep == 0)
            break;
    }
}
void pas_make_typed_var(char *name, int kind,
                           int dim, int ti)
{
    if (kind == TK_RECORD && ti >= 0) {
        int i;
        for (i = 0; i < tnfield[ti]; i++) {
            char full[NAMELEN];
            int j;
            int k;
            j = 0;
            while (name[j] && j < NAMELEN - 2) {
                full[j] = name[j];
                j++;
            }
            full[j] = '.';
            j++;
            k = 0;
            while (tfield[ti][i][k] &&
                   j < NAMELEN - 1) {
                full[j] = tfield[ti][i][k];
                j++;
                k++;
            }
            full[j] = 0;
            make_var(full,
                     tfieldtype[ti][i] == TK_STR
                         ? 1
                         : tfieldtype[ti][i] ==
                                   TK_REAL
                               ? 3
                               : 0,
                     0);
        }
        make_var(name, 4, 0);
        return;
    }
    /* vtype: 0 int 1 str 2 set 3 real
       4 record 5 text 6 pointer */
    make_var(name,
             kind == TK_STR ? 1 :
             kind == TK_SET ? 2 :
             kind == TK_REAL ? 3 :
             kind == TK_TEXT ? 5 :
             kind == TK_PTR ? 6 : 0,
             dim);
}
void pas_parse_var_decl(void)
{
    char name[NAMELEN];
    static char names[8][NAMELEN];
    for (;;) {
        int nn;
        int i;
        int kind;
        int dim;
        int ti;
        nn = 0;
        for (;;) {
            pas_skip_sep();
            read_name(name);
            if (!name[0])
                break;
            if (nn < 8)
                s_ncpy(names[nn++], name,
                       NAMELEN);
            pas_skip_sep();
            if (*ep == ',') {
                ep++;
                continue;
            }
            break;
        }
        pas_skip_sep();
        if (*ep == ':')
            ep++;
        kind = TK_INT;
        dim = 0;
        ti = -1;
        pas_skip_sep();
        if (pas_ppeek("ARRAY")) {
            int lo;
            int hi;
            pas_pkw("ARRAY");
            pas_skip_sep();
            if (*ep == '[')
                ep++;
            lo = parse_expr();
            pas_skip_sep();
            if (ep[0] == '.' && ep[1] == '.')
                ep += 2;
            hi = parse_expr();
            dim = hi + 1;
            if (dim > MAXARR)
                dim = MAXARR;
            pas_skip_sep();
            if (*ep == ']')
                ep++;
            pas_pkw("OF");
            kind = pas_parse_type_spec(-1);
            (void)lo;
        } else if (pas_ppeek("RECORD")) {
            /* anonymous record: park it in a
               scratch type slot */
            if (ntype < MAXTYPE) {
                ti = ntype;
                ntype++;
                tname[ti][0] = 0;
                tnfield[ti] = 0;
            }
            kind = pas_parse_type_spec(ti);
            if (ti >= 0)
                tkind[ti] = kind;
        } else {
            char *save;
            save = ep;
            read_name(name);
            ti = pas_find_type(name);
            ep = save;
            kind = pas_parse_type_spec(-1);
            if (kind != TK_RECORD)
                ti = -1;
        }
        for (i = 0; i < nn; i++)
            pas_make_typed_var(names[i], kind, dim,
                           ti);
        pas_skip_sep();
        if (*ep == ';')
            ep++;
        pas_skip_sep();
        if (pas_ppeek("BEGIN") ||
            pas_ppeek("PROCEDURE") ||
            pas_ppeek("FUNCTION") || pas_ppeek("VAR") ||
            pas_ppeek("CONST") || pas_ppeek("TYPE") ||
            *ep == 0)
            break;
    }
}
void pas_parse_const_decl(void)
{
    char name[NAMELEN];
    char buf[STRLEN];
    for (;;) {
        pas_skip_sep();
        read_name(name);
        if (!name[0])
            break;
        pas_skip_sep();
        if (*ep == '=')
            ep++;
        pas_skip_sep();
        if (is_str_start()) {
            parse_str(buf, STRLEN);
            make_var(name, 1, 0);
            set_sval(name, buf);
        } else {
            int v;
            v = parse_expr();
            make_var(name, 0, 0);
            set_ival(name, -1, v);
        }
        pas_skip_sep();
        if (*ep == ';')
            ep++;
        pas_skip_sep();
        if (pas_ppeek("BEGIN") || pas_ppeek("PROCEDURE") ||
            pas_ppeek("FUNCTION") || pas_ppeek("VAR") ||
            pas_ppeek("CONST") ||
            pas_ppeek("TYPE") || *ep == 0)
            break;
    }
}
static void parse_decls(void);
