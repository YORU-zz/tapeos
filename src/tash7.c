/* tash7.c - TASH list execution */
#include "tash.h"
int exec_list(int s, int e)
{
    int i;
    int depth;
    int status;
    int seg_start;
    int case_depth;
    status = last_status;
    seg_start = skip_sep(s, e);
    depth = 0;
    case_depth = 0;
    for (i = seg_start; i <= e; i++) {
        int is_sep;
        is_sep = 0;
        if (i < e) {
            if (toktype[i] == TK_WORD &&
                s_eq(toktext[i], "case"))
                case_depth++;
            else if (toktype[i] == TK_WORD &&
                     s_eq(toktext[i], "esac"))
                case_depth--;
            if ((toktype[i] == TK_LP &&
                 case_depth == 0) ||
                toktype[i] == TK_LB)
                depth++;
            else if ((toktype[i] == TK_RP &&
                      case_depth == 0) ||
                     toktype[i] == TK_RB)
                depth--;
            else if (toktype[i] == TK_WORD &&
                     (s_eq(toktext[i], "if") ||
                      s_eq(toktext[i], "while") ||
                      s_eq(toktext[i], "until") ||
                      s_eq(toktext[i], "for") ||
                      s_eq(toktext[i], "case")))
                depth++;
            else if (toktype[i] == TK_WORD &&
                     (s_eq(toktext[i], "fi") ||
                      s_eq(toktext[i], "done") ||
                      s_eq(toktext[i], "esac")))
                depth--;
            if (depth == 0 &&
                (toktype[i] == TK_SEMI ||
                 toktype[i] == TK_NL ||
                 toktype[i] == TK_AMP))
                is_sep = 1;
        }
        if (i == e || is_sep) {
            if (seg_start < i) {
                status = exec_andor(seg_start, i);
                last_status = status;
                if (flow)
                    return status;
            }
            seg_start = skip_sep(i + 1, e);
            i = seg_start - 1;
            depth = 0;
            case_depth = 0;
        }
    }
    return status;
}

/* execute source text (command substitution, eval,
   interactive line): save/restore token state */
