/* tash8.c - TASH compound commands */
#include "tash.h"
int exec_compound(int s, int e, int *consumed)
{
    int status;
    status = 0;
    *consumed = 0;
    if (s >= e)
        return 0;
    if (is_word(s, "if")) {
        int end;
        int then_i;
        int else_i;
        int elif_i;
        end = compound_end(s, e, "if", NULL, "fi");
        *consumed = end - s;
        then_i = find_kw(s + 1, end - 1, "then");
        if (then_i < 0) {
            errflag = 1;
            s_cpy(errmsg, "if without then");
            return 2;
        }
        status = exec_list(s + 1, then_i);
        if (flow)
            return status;
        /* find elif/else at this level */
        elif_i = find_kw(then_i + 1, end - 1,
                         "elif");
        else_i = find_kw(then_i + 1, end - 1,
                         "else");
        if (status == 0) {
            int body_end;
            body_end = end - 1;
            if (elif_i >= 0)
                body_end = elif_i;
            else if (else_i >= 0)
                body_end = else_i;
            status = exec_list(then_i + 1, body_end);
        } else if (elif_i >= 0) {
            /* re-dispatch as if from elif */
            int save_type;
            save_type = toktype[elif_i];
            s_cpy(toktext[elif_i], "if");
            status = exec_compound(elif_i, end,
                                   consumed);
            s_cpy(toktext[elif_i], "elif");
            toktype[elif_i] = save_type;
            *consumed = end - s;
        } else if (else_i >= 0) {
            status = exec_list(else_i + 1, end - 1);
        } else
            status = 0;
        last_status = status;
        return status;
    }
    if (is_word(s, "while") || is_word(s, "until")) {
        int end;
        int do_i;
        int until;
        until = is_word(s, "until");
        end = compound_end(s, e, "while", "until",
                           "done");
        *consumed = end - s;
        do_i = find_kw(s + 1, end - 1, "do");
        if (do_i < 0) {
            errflag = 1;
            s_cpy(errmsg, "while without do");
            return 2;
        }
        status = 0;
        loop_depth++;
        for (;;) {
            int cond;
            cond = exec_list(s + 1, do_i);
            if (flow)
                break;
            if (until ? cond == 0 : cond != 0)
                break;
            status = exec_list(do_i + 1, end - 1);
            if (flow == 1) {
                flow_n--;
                if (flow_n <= 0) {
                    flow = 0;
                    break;
                }
                break;
            }
            if (flow == 2) {
                flow_n--;
                if (flow_n <= 0)
                    flow = 0;
                else
                    break;
                continue;
            }
            if (flow)
                break;
        }
        loop_depth--;
        if (flow == 1 || flow == 2) {
            /* break/continue for outer loop */
            if (flow_n > 1)
                flow_n--;
            else
                flow = 0;
        }
        last_status = status;
        return status;
    }
    if (is_word(s, "for")) {
        int end;
        int do_i;
        int in_i;
        char varname[16];
        char item[FIELDSZ];
        int nitems;
        int i;
        end = compound_end(s, e, "for", NULL,
                           "done");
        *consumed = end - s;
        do_i = find_kw(s + 1, end - 1, "do");
        if (do_i < 0 || s + 1 >= e) {
            errflag = 1;
            s_cpy(errmsg, "for without do");
            return 2;
        }
        s_ncpy(varname, toktext[s + 1], 16);
        in_i = find_kw(s + 2, do_i, "in");
        /* count items by expanding once; each
           iteration re-expands and picks item i
           (no items array on the small stack;
           expansion side effects repeat) */
        nitems = 0;
        if (in_i >= 0) {
            for (i = in_i + 1; i < do_i; i++) {
                if (toktype[i] != TK_WORD)
                    continue;
                nfields = 0;
                expand_word(toktext[i], 1);
                nitems += nfields;
            }
        } else {
            nitems = npos;
        }
        if (nitems > 10)
            nitems = 10;
        status = 0;
        loop_depth++;
        for (i = 0; i < nitems; i++) {
            int idx;
            int j;
            idx = 0;
            item[0] = 0;
            if (in_i >= 0) {
                for (j = in_i + 1; j < do_i; j++) {
                    int k;
                    if (toktype[j] != TK_WORD)
                        continue;
                    nfields = 0;
                    expand_word(toktext[j], 1);
                    for (k = 0; k < nfields; k++) {
                        if (idx == i)
                            s_ncpy(item, fields[k],
                                   FIELDSZ);
                        idx++;
                    }
                }
            } else {
                s_ncpy(item, posargs[i], FIELDSZ);
            }
            set_var(varname, item);
            status = exec_list(do_i + 1, end - 1);
            if (flow == 1) {
                if (flow_n <= 1)
                    flow = 0;
                break;
            }
            if (flow == 2) {
                if (flow_n <= 1) {
                    flow = 0;
                    continue;
                }
                break;
            }
            if (flow)
                break;
        }
        loop_depth--;
        if ((flow == 1 || flow == 2) &&
            flow_n > 1)
            flow_n--;
        else if (flow == 1 || flow == 2)
            flow = 0;
        last_status = status;
        return status;
    }
    if (is_word(s, "case")) {
        int end;
        int in_i;
        char subject[FIELDSZ];
        int i;
        end = compound_end(s, e, "case", NULL,
                           "esac");
        *consumed = end - s;
        in_i = find_kw(s + 1, end - 1, "in");
        if (in_i < 0 || s + 1 >= e) {
            errflag = 1;
            s_cpy(errmsg, "case without in");
            return 2;
        }
        nfields = 0;
        expand_word(toktext[s + 1], 0);
        s_ncpy(subject, nfields ? fields[0] : "",
               FIELDSZ);
        status = 0;
        i = skip_sep(in_i + 1, end - 1);
        while (i < end - 1) {
            /* pattern list up to TK_RP */
            int rp;
            int matched;
            int body_end;
            rp = i;
            while (rp < end - 1 &&
                   toktype[rp] != TK_RP)
                rp++;
            if (rp >= end - 1)
                break;
            matched = 0;
            {
                int j;
                for (j = i; j < rp; j++) {
                    char *pat;
                    char *bar;
                    if (toktype[j] != TK_WORD)
                        continue;
                    pat = toktext[j];
                    /* split a|b patterns */
                    while (pat) {
                        char *one;
                        one = dollar_buf;
                        int k;
                        bar = NULL;
                        for (k = 0; pat[k]; k++)
                            if (pat[k] == '|') {
                                bar = pat + k;
                                break;
                            }
                        if (bar) {
                            int n;
                            n = bar - pat;
                            if (n > 63)
                                n = 63;
                            for (k = 0; k < n; k++)
                                one[k] = pat[k];
                            one[n] = 0;
                        } else
                            s_ncpy(one, pat, 64);
                        nfields = 0;
                        expand_word(one, 0);
                        if (pattern_match(
                                nfields ? fields[0]
                                        : one,
                                subject))
                            matched = 1;
                        pat = bar ? bar + 1 : NULL;
                    }
                }
            }
            body_end = rp + 1;
            while (body_end < end - 1 &&
                   toktype[body_end] != TK_DSEMI)
                body_end++;
            if (matched) {
                status = exec_list(rp + 1, body_end);
                last_status = status;
                return status;
            }
            i = skip_sep(body_end + 1, end - 1);
        }
        last_status = 0;
        return 0;
    }
    if (toktype[s] == TK_LB) {
        int end;
        end = brace_end(s, e, TK_LB, TK_RB);
        *consumed = end - s;
        status = exec_list(s + 1, end - 1);
        last_status = status;
        return status;
    }
    if (toktype[s] == TK_LP) {
        int end;
        /* subshell: variables, positional
           parameters, functions, aliases, traps
           and set flags roll back (tash21.c);
           exit/break/return inside end only
           the subshell. */
        end = brace_end(s, e, TK_LP, TK_RP);
        *consumed = end - s;
        status = subshell_exec(s + 1, end - 1);
        last_status = status;
        return status;
    }
    return 0;
}

/* simple command: assignments, redirections,
   builtin/function/external dispatch */
