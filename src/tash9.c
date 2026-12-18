/* tash9.c - TASH simple command */
#include "tash.h"
int exec_command(int s, int e)
{
    int i;
    int consumed;
    int status;
    char *argv[MAXFIELD];
    int argc;
    char redir_out[FIELDSZ];
    char redir_in[FIELDSZ];
    int redir_append;
    int has_out;
    int has_in;
    /* compound? */
    if (s < e && (is_word(s, "if") ||
                  is_word(s, "while") ||
                  is_word(s, "until") ||
                  is_word(s, "for") ||
                  is_word(s, "case") ||
                  toktype[s] == TK_LB ||
                  toktype[s] == TK_LP)) {
        status = exec_compound(s, e, &consumed);
        /* trailing redirections after compound:
           capture and write (simple form) */
        if (s + consumed < e &&
            (toktype[s + consumed] == TK_GT ||
             toktype[s + consumed] == TK_APP) &&
            s + consumed + 1 < e) {
            /* already printed; documented: not
               captured in this subset */
            errflag = 1;
            s_cpy(errmsg, "redirect after compound unsupported");
            return 2;
        }
        return status;
    }
    /* function definition: name ( ) { ... } */
    if (s + 2 < e && toktype[s] == TK_WORD &&
        toktype[s + 1] == TK_LP &&
        toktype[s + 2] == TK_RP) {
        int body_s;
        int body_e;
        int fi;
        body_s = skip_sep(s + 3, e);
        if (body_s < e && toktype[body_s] == TK_LB) {
            body_e = brace_end(body_s, e, TK_LB,
                               TK_RB);
            fi = -1;
            for (i = 0; i < nfunc; i++)
                if (s_eq(fname[i], toktext[s]))
                    fi = i;
            if (fi < 0 && nfunc < MAXFUNC) {
                fi = nfunc;
                nfunc++;
                s_ncpy(fname[fi], toktext[s], 16);
            }
            if (fi >= 0) {
                fstart[fi] = body_s + 1;
                fend[fi] = body_e - 1;
            }
            last_status = 0;
            return 0;
        }
    }
    /* collect words + redirections */
    nfields = 0;
    has_out = 0;
    has_in = 0;
    redir_append = 0;
    redir_out[0] = 0;
    redir_in[0] = 0;
    {
        /* assignments before command name are
           applied after expansion below */
        int word_start;
        word_start = s;
        for (i = s; i < e; i++) {
            if (toktype[i] == TK_HEREDOC) {
                int idx;
                idx = (toktext[i][3] - '0') % 4;
                heredoc_idx = idx;
                has_in = 2;
                continue;
            }
            if (toktype[i] == TK_GT ||
                toktype[i] == TK_APP ||
                toktype[i] == TK_LT) {
                if (i + 1 < e &&
                    toktype[i + 1] == TK_WORD) {
                    int save_nf;
                    save_nf = nfields;
                    expand_word(toktext[i + 1], 0);
                    if (toktype[i] == TK_LT) {
                        s_ncpy(redir_in,
                               fields[save_nf],
                               FIELDSZ);
                        has_in = 1;
                    } else {
                        s_ncpy(redir_out,
                               fields[save_nf],
                               FIELDSZ);
                        has_out = 1;
                        redir_append =
                            toktype[i] == TK_APP;
                    }
                    nfields = save_nf;
                    i++;
                }
                continue;
            }
            if (toktype[i] == TK_WORD)
                expand_word(toktext[i], 1);
        }
        (void)word_start;
    }
    argc = nfields;
    for (i = 0; i < argc; i++)
        argv[i] = fields[i];
    /* leading assignments */
    {
        int nassign;
        nassign = 0;
        while (nassign < argc) {
            char name[16];
            char *val;
            val = val_buf;
            int append;
            /* raw token check: use expanded field;
               NAME=value survives expansion unless
               value had spaces quoted (then field
               still holds it whole) */
            if (!assign_split(argv[nassign], name,
                              val, &append))
                break;
            nassign++;
        }
        if (nassign > 0 && nassign == argc) {
            for (i = 0; i < nassign; i++) {
                char name[16];
                char *val;
            val = val_buf;
                int append;
                assign_split(argv[i], name, val,
                             &append);
                if (append) {
                    char *old;
                    char joined[FIELDSZ];
                    old = get_var(name);
                    s_ncpy(joined, old ? old : "",
                           FIELDSZ);
                    {
                        int l;
                        l = s_len(joined);
                        s_ncpy(joined + l, val,
                               FIELDSZ - l);
                    }
                    set_var(name, joined);
                } else
                    set_var(name, val);
            }
            last_status = 0;
            return 0;
        }
        if (nassign > 0) {
            /* temporary assignments for command:
               apply, run, restore (approximation) */
            char save_val[8][FIELDSZ];
            char save_name[8][16];
            int save_has[8];
            int j;
            for (j = 0; j < nassign && j < 8; j++) {
                char *val;
            val = val_buf;
                int append;
                char *old;
                assign_split(argv[j],
                             save_name + j * 16, val,
                             &append);
                old = get_var(save_name + j * 16);
                save_has[j] = old != NULL;
                s_ncpy(save_val + j * FIELDSZ,
                       old ? old : "", FIELDSZ);
                set_var(save_name + j * 16, val);
            }
            /* shift argv */
            for (j = nassign; j < argc; j++)
                argv[j - nassign] = argv[j];
            argc -= nassign;
            status = exec_command_dispatch(
                argc, argv, has_out, redir_out,
                redir_append, has_in, redir_in);
            for (j = 0; j < nassign && j < 2; j++) {
                if (save_has[j])
                    set_var(save_name + j * 16,
                            save_val + j * FIELDSZ);
                else
                    unset_var(save_name + j * 16);
            }
            simple_depth--;
            return status;
        }
    }
    return exec_command_dispatch(argc, argv, has_out,
                                 redir_out,
                                 redir_append,
                                 has_in, redir_in);
}
