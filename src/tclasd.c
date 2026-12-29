/* tclasd.c - Tiny Pascal WRITE/WRITELN and
 * READ/READLN statements (console forms),
 * split from tclas4.c for CC's per-file text
 * cap (B37).  Returns 1 when the statement
 * was one of these.  TEXT file forms stay an
 * empty cell (seat; see tclas4.c). */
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
extern int heap[HEAPN];
int pas_parse_real_expr(void);
void pas_out_real(int milli, int w, int d);
int pas_parse_set_expr(void);
void pas_out_set(int mask);
int pas_exec_io(void)
{
    char name[NAMELEN];
    int v;
    if (pas_ppeek("WRITELN") || pas_ppeek("WRITE")) {
        int nl;
        nl = pas_ppeek("WRITELN");
        if (nl)
            pas_pkw("WRITELN");
        else
            pas_pkw("WRITE");
        pas_skip_sep();
        if (*ep == '(') {
            ep++;
            /* typed list: real/set/string/int
               with optional :w[:d] */
            for (;;) {
                pas_skip_sep();
                if (*ep == ')' || *ep == 0)
                    break;
                if (is_str_start()) {
                    char item[STRLEN];
                    parse_str(item, STRLEN);
                    out_s(item);
                } else {
                    char *save;
                    char vn[NAMELEN];
                    int w;
                    int d;
                    w = 0;
                    d = -1;
                    save = ep;
                    read_name(vn);
                    pas_skip_sep();
                    if (*ep == '.' &&
                        ep[1] != '.') {
                        char fld[NAMELEN];
                        int j;
                        int k;
                        ep++;
                        read_name(fld);
                        j = s_len(vn);
                        if (j < NAMELEN - 2) {
                            vn[j] = '.';
                            j++;
                            k = 0;
                            while (fld[k] &&
                                   j < NAMELEN - 1) {
                                vn[j] = fld[k];
                                j++;
                                k++;
                            }
                            vn[j] = 0;
                        }
                        pas_skip_sep();
                    }
                    if (vn[0] &&
                        (*ep == ',' ||
                         *ep == ')' ||
                         *ep == ':')) {
                        int i;
                        if (*ep == ':') {
                            ep++;
                            w = parse_expr();
                            pas_skip_sep();
                            if (*ep == ':') {
                                ep++;
                                d = parse_expr();
                            }
                        }
                        i = find_var(vn);
                        if (i >= 0 &&
                            vtype[i] == 1) {
                            int l;
                            l = s_len(vsval[i]);
                            while (l < w) {
                                out_c(' ');
                                l++;
                            }
                            out_s(vsval[i]);
                        } else if (i >= 0 &&
                                   vtype[i] == 3)
                            pas_out_real(vival[i],
                                     w, d);
                        else if (i >= 0 &&
                                   vtype[i] == 2)
                            pas_out_set(vival[i]);
                        else {
                            /* integer with width */
                            char nb[16];
                            int v2;
                            int j;
                            int neg;
                            int l;
                            v2 = get_ival(vn, -1);
                            neg = v2 < 0;
                            if (neg)
                                v2 = -v2;
                            j = 15;
                            nb[j] = 0;
                            if (v2 == 0)
                                nb[--j] = '0';
                            while (v2 > 0) {
                                nb[--j] = '0' +
                                    v2 % 10;
                                v2 = v2 / 10;
                            }
                            if (neg)
                                nb[--j] = '-';
                            l = s_len(&nb[j]);
                            while (l < w) {
                                out_c(' ');
                                l++;
                            }
                            out_s(&nb[j]);
                        }
                    } else {
                        ep = save;
                        /* real literal or expr
                           with :w:d */
                        {
                            char *save2;
                            int isreal;
                            save2 = ep;
                            isreal = 0;
                            while (*ep &&
                                   *ep != ',' &&
                                   *ep != ')' &&
                                   *ep != ':') {
                                if (*ep == '.' &&
                                    ep[1] >= '0' &&
                                    ep[1] <= '9')
                                    isreal = 1;
                                ep++;
                            }
                            ep = save2;
                            if (isreal) {
                                int mv;
                                mv =
                                  pas_parse_real_expr();
                                pas_skip_sep();
                                if (*ep == ':') {
                                    ep++;
                                    w =
                                      parse_expr();
                                    pas_skip_sep();
                                    if (*ep ==
                                        ':') {
                                        ep++;
                                        d =
                                          parse_expr();
                                    }
                                }
                                pas_out_real(mv, w, d);
                            } else {
                                v = parse_expr();
                                pas_skip_sep();
                                if (*ep == ':') {
                                    ep++;
                                    w =
                                      parse_expr();
                                    pas_skip_sep();
                                    if (*ep ==
                                        ':') {
                                        ep++;
                                        d =
                                          parse_expr();
                                    }
                                }
                                if (d >= 0)
                                    pas_out_real(
                                        v * 1000,
                                        w, d);
                                else {
                                    char nb[16];
                                    int v2;
                                    int j;
                                    int neg;
                                    int l;
                                    v2 = v;
                                    neg = v2 < 0;
                                    if (neg)
                                        v2 = -v2;
                                    j = 15;
                                    nb[j] = 0;
                                    if (v2 == 0)
                                        nb[--j] =
                                            '0';
                                    while (v2 > 0) {
                                        nb[--j] =
                                            '0' +
                                            v2 % 10;
                                        v2 =
                                            v2 / 10;
                                    }
                                    if (neg)
                                        nb[--j] =
                                            '-';
                                    l = s_len(
                                        &nb[j]);
                                    while (l < w) {
                                        out_c(' ');
                                        l++;
                                    }
                                    out_s(&nb[j]);
                                }
                            }
                        }
                    }
                }
                pas_skip_sep();
                if (*ep == ',') {
                    ep++;
                    continue;
                }
                break;
            }
            pas_skip_sep();
            if (*ep == ')')
                ep++;
        }
        if (nl)
            out_s("\r\n");
        return 1;
    }
    if (pas_ppeek("READLN") || pas_ppeek("READ")) {
        if (pas_ppeek("READLN"))
            pas_pkw("READLN");
        else
            pas_pkw("READ");
        pas_skip_sep();
        if (*ep == '(') {
            ep++;
            for (;;) {
                int ok;
                read_name(name);
                if (!name[0])
                    break;
                v = next_arg_int(&ok);
                if (!ok)
                    seterr("READLN needs an "
                           "argument");
                else
                    set_ival(name, -1, v);
                pas_skip_sep();
                if (*ep == ',') {
                    ep++;
                    continue;
                }
                break;
            }
            pas_skip_sep();
            if (*ep == ')')
                ep++;
        }
        return 1;
    }    return 0;
}
