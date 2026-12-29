/* tclas10.c - Tiny FORTRAN PRINT/WRITE/READ
 * statements (console, FORMAT by label),
 * split from tclas3.c via tclas9.c for CC's
 * per-file relocation cap (B37).  Unit file
 * IO is an empty cell: the TFORT image has
 * no seat room for the shared file layer
 * next to FORMAT/COMMON (receiver: a later
 * OVLA migration of the Tiny languages). */
#include "tclas.h"
#define MAXFMT 8
extern int fmtlabel[MAXFMT];
extern char fmttext[MAXFMT][80];
extern int nfmt;
extern char fmtbuf[160];
extern char fmt_strs[16][STRLEN];
extern int fmt_isstr[16];
extern int fmt_nval;
extern int fmt_vals[16];
void fort_format_record(char *fmt);
char *fort_find_fmt(int label);
void fort_parse_value_list(void);
extern int fort_flow;
extern int fort_goto_label;
/* PRINT/WRITE/READ statements, moved out
   of exec_stmt (tclas3.c) for CC's per-file
   relocation cap.  Returns 1 when the
   statement was one of these. */
int fort_exec_io(int *pc, int end)
{
    char name[NAMELEN];
    char buf[STRLEN];
    int v;
    if (kw("PRINT")) {
        int label;
        label = -1;
        skip_ws();
        if (*ep == '*') {
            ep++;
        } else if (*ep >= '0' && *ep <= '9') {
            label = parse_expr();
        }
        skip_ws();
        if (*ep == ',')
            ep++;
        if (label >= 0 && fort_find_fmt(label)) {
            fort_parse_value_list();
            fort_format_record(fort_find_fmt(label));
            out_s(fmtbuf);
            out_s("\r\n");
        } else {
            print_expr_list(1);
            out_s("\r\n");
        }
        return 1;
    }
    if (kw("WRITE")) {
        int unit;
        int label;
        unit = -1;
        label = -1;
        skip_ws();
        if (*ep == '(') {
            ep++;
            skip_ws();
            if (*ep == '*') {
                ep++;
                unit = -1;
            } else
                unit = parse_expr();
            skip_ws();
            if (*ep == ',') {
                ep++;
                skip_ws();
                if (*ep == '*')
                    ep++;
                else if (*ep >= '0' &&
                         *ep <= '9')
                    label = parse_expr();
                else
                    read_name(name);
            }
            skip_ws();
            if (*ep == ')')
                ep++;
        }
        if (unit >= 0) {
            seterr("unit IO not supported");
            return 1;
        }
        if (label >= 0 && fort_find_fmt(label)) {
            fort_parse_value_list();
            fort_format_record(fort_find_fmt(label));
            out_s(fmtbuf);
            out_s("\r\n");
            return 1;
        }
        print_expr_list(1);
        out_s("\r\n");
        return 1;
    }
    if (kw("READ")) {
        int ok;
        int unit;
        int label;
        int endlabel;
        unit = -1;
        label = -1;
        endlabel = -1;
        skip_ws();
        if (*ep == '(') {
            ep++;
            skip_ws();
            if (*ep == '*') {
                ep++;
            } else
                unit = parse_expr();
            for (;;) {
                skip_ws();
                if (*ep == ',') {
                    ep++;
                    skip_ws();
                    if (*ep == '*') {
                        ep++;
                    } else if (kw("END")) {
                        skip_ws();
                        if (*ep == '=')
                            ep++;
                        endlabel =
                            parse_expr();
                    } else if (*ep >= '0' &&
                               *ep <= '9')
                        label = parse_expr();
                    else
                        read_name(name);
                    continue;
                }
                break;
            }
            skip_ws();
            if (*ep == ')')
                ep++;
        } else if (*ep == '*') {
            ep++;
            skip_ws();
            if (*ep == ',')
                ep++;
        }
        if (unit >= 0) {
            seterr("unit IO not supported");
            return 1;
        }
        for (;;) {
            read_name(name);
            if (!name[0])
                break;
            v = next_arg_int(&ok);
            if (!ok)
                seterr("READ needs an argument");
            else
                set_ival(name, -1, v);
            skip_ws();
            if (*ep == ',') {
                ep++;
                continue;
            }
            break;
        }
        return 1;
    }    return 0;
}
