/* tash2.c - TASH parser/executor over token ranges.
 * Compound commands are executed by re-walking
 * their token ranges (loops, functions). */
#include "tash.h"

int exec_pipeline(int s, int e);
int exec_command(int s, int e);

/* split [s,e) by top-level pipes and run stages,
   capturing stdout of each but the last into the
   next stage stdin.  Builtins/functions only;
   external stages report 127 via exec_command. */
int exec_pipeline(int s, int e)
{
    int i;
    int depth;
    int stage_start;
    int status;
    int first;
    int case_depth;
    int have_pipe;
    status = 0;
    first = 1;
    have_pipe = 0;
    pipebuf[0] = 0;
    stage_start = s;
    depth = 0;
    case_depth = 0;
    for (i = s; i <= e; i++) {
        int at_pipe;
        at_pipe = 0;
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
            else if (depth == 0 &&
                     toktype[i] == TK_WORD &&
                     (s_eq(toktext[i], "if") ||
                      s_eq(toktext[i], "while") ||
                      s_eq(toktext[i], "until") ||
                      s_eq(toktext[i], "for") ||
                      s_eq(toktext[i], "case")))
                depth++;
            else if (depth > 0 &&
                     toktype[i] == TK_WORD &&
                     (s_eq(toktext[i], "fi") ||
                      s_eq(toktext[i], "done") ||
                      s_eq(toktext[i], "esac")))
                depth--;
            if (depth == 0 && toktype[i] == TK_PIPE)
                at_pipe = 1;
        }
        if (i == e || at_pipe) {
            int is_last;
            int savecap;
            int savelen;
            char *savebuf;
            int saveinon;
            int saveinpos;
            int saveinlen;
            char *savein;
            int pd;
            pd = pipe_depth < 2 ? pipe_depth : 1;
            pipe_depth++;
            savebuf = pipe_savebuf[pd];
            savein = pipe_savein[pd];
            is_last = (i == e);
            /* feed pipe input */
            saveinon = inon;
            saveinpos = inpos;
            saveinlen = inlen;
            s_ncpy(savein, inbuf, INSZ);
            if (have_pipe) {
                s_ncpy(inbuf, pipebuf, INSZ);
                inlen = s_len(inbuf);
                inpos = 0;
                inon = 1;
            }
            savecap = capon;
            savelen = caplen;
            s_ncpy(savebuf, capbuf, CAPSZ);
            if (!is_last) {
                capon = 1;
                caplen = 0;
                capbuf[0] = 0;
            }
            status = exec_command(stage_start, i);
            if (!is_last) {
                s_ncpy(pipebuf, capbuf, CAPSZ);
                have_pipe = 1;
                capon = savecap;
                caplen = savelen;
                s_ncpy(capbuf, savebuf, CAPSZ);
            }
            /* Restore only when this stage was
               fed pipe input; otherwise its
               consumption of an outer compound
               input must persist (while read). */
            if (have_pipe) {
                inon = saveinon;
                inpos = saveinpos;
                inlen = saveinlen;
                s_ncpy(inbuf, savein, INSZ);
            }
            pipe_depth--;
            if (flow)
                return status;
            stage_start = i + 1;
            first = 0;
        }
    }
    return status;
}

/* one AND-OR list element range already split;
   handles ! negation */
int exec_andor(int s, int e)
{
    int i;
    int depth;
    int status;
    int negate;
    int run_next;
    int seg_start;
    int case_depth;
    status = last_status;
    run_next = 1;
    seg_start = s;
    depth = 0;
    case_depth = 0;
    for (i = s; i <= e; i++) {
        int op;
        op = 0;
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
            if (depth == 0 && toktype[i] == TK_AND)
                op = 1;
            if (depth == 0 && toktype[i] == TK_OR)
                op = 2;
        }
        if (i == e || op) {
            if (run_next) {
                int a;
                a = seg_start;
                negate = 0;
                while (a < i && is_word(a, "!")) {
                    negate = !negate;
                    a++;
                }
                if (a < i) {
                    status = exec_pipeline(a, i);
                    if (negate)
                        status = status ? 0 : 1;
                    last_status = status;
                }
                if (flow)
                    return status;
                if (errexit && status != 0 &&
                    i == e)
                    flow = 4, exit_status = status;
            }
            if (op == 1)
                run_next = (status == 0);
            else if (op == 2)
                run_next = (status != 0);
            seg_start = i + 1;
        }
    }
    return status;
}

