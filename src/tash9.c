/* tash9.c - TASH simple command */
#include "tash.h"
int exec_command(int s, int e)
{
    int i;
    int consumed;
    int status;
    char **argv;
    int argc;
    char *redir_out;
    char *redir_in;
    int redir_append;
    int has_out;
    int has_in;
    int ec;
    /* depth-2 resident slots: outer command
       uses slot 0, anything nested through
       dispatch / compound / $(...) / eval /
       function call uses slot 1 (deeper
       nesting shares slot 1, the same limit
       as the disp/pipe save buffers) */
    ec = (disp_depth + nested_depth +
          call_depth) > 0 ? 1 : 0;
    argv = ec_argv[ec];
    redir_out = ec_redir[ec][0];
    redir_in = ec_redir[ec][1];
    /* alias substitution at command position
       (not for compound keywords) */
    if (s < e && toktype[s] == TK_WORD &&
        !is_word(s, "if") && !is_word(s, "while") &&
        !is_word(s, "until") && !is_word(s, "for") &&
        !is_word(s, "case")) {
        if (alias_try(s, e, &status))
            return status;
    }
    /* compound? */
    if (s < e && (is_word(s, "if") ||
                  is_word(s, "while") ||
                  is_word(s, "until") ||
                  is_word(s, "for") ||
                  is_word(s, "case") ||
                  toktype[s] == TK_LB ||
                  toktype[s] == TK_LP)) {
        int end;
        int savecap;
        int savelen;
        char *savebuf;
        int saveinon;
        int saveinpos;
        int saveinlen;
        char *savein;
        int dd;
        /* compound end first, so trailing
           redirections (done >file, } <file,
           fi >>file) can be wired before the
           body runs: output is captured and
           written, input is fed, exactly as
           for a simple command. */
        if (is_word(s, "if"))
            end = compound_end(s, e, "if", NULL,
                               "fi");
        else if (is_word(s, "while") ||
                 is_word(s, "until"))
            end = compound_end(s, e, "while",
                               "until", "done");
        else if (is_word(s, "for"))
            end = compound_end(s, e, "for", NULL,
                               "done");
        else if (is_word(s, "case"))
            end = compound_end(s, e, "case", NULL,
                               "esac");
        else if (toktype[s] == TK_LB)
            end = brace_end(s, e, TK_LB, TK_RB);
        else
            end = brace_end(s, e, TK_LP, TK_RP);
        has_out = 0;
        has_in = 0;
        redir_append = 0;
        redir_out[0] = 0;
        redir_in[0] = 0;
        for (i = end; i < e; i++) {
            if (toktype[i] == TK_HEREDOC) {
                heredoc_idx =
                    (toktext[i][3] - '0') % 4;
                has_in = 2;
                continue;
            }
            if ((toktype[i] == TK_GT ||
                 toktype[i] == TK_APP ||
                 toktype[i] == TK_LT) &&
                i + 1 < e &&
                toktype[i + 1] == TK_WORD) {
                int save_glob;
                save_glob = glob_ok;
                glob_ok = 0;
                nfields = 0;
                expand_word(toktext[i + 1], 0);
                glob_ok = save_glob;
                if (toktype[i] == TK_LT) {
                    s_ncpy(redir_in,
                           nfields ? fields[0] : "",
                           FIELDSZ);
                    has_in = 1;
                } else {
                    s_ncpy(redir_out,
                           nfields ? fields[0] : "",
                           FIELDSZ);
                    has_out = 1;
                    redir_append =
                        toktype[i] == TK_APP;
                }
                i++;
                continue;
            }
            errflag = 1;
            s_cpy(errmsg,
                  "syntax after compound");
            return 2;
        }
        dd = disp_depth < 2 ? disp_depth : 1;
        disp_depth++;
        savebuf = disp_savebuf[dd];
        savein = disp_savein[dd];
        saveinon = inon;
        saveinpos = inpos;
        saveinlen = inlen;
        s_ncpy(savein, inbuf, INSZ);
        if (has_in == 2) {
            expand_heredoc(heredoc_idx, inbuf,
                           INSZ);
            inlen = s_len(inbuf);
            inpos = 0;
            inon = 1;
        } else if (has_in) {
            if (load_file(redir_in, inbuf,
                          INSZ) < 0) {
                out_s("TASH: cannot open ");
                out_s(redir_in);
                out_c('\n');
                inon = saveinon;
                inpos = saveinpos;
                inlen = saveinlen;
                s_ncpy(inbuf, savein, INSZ);
                disp_depth--;
                last_status = 1;
                return 1;
            }
            inlen = s_len(inbuf);
            inpos = 0;
            inon = 1;
        }
        savecap = capon;
        savelen = caplen;
        s_ncpy(savebuf, capbuf, CAPSZ);
        if (has_out) {
            capon = 1;
            caplen = 0;
            capbuf[0] = 0;
        }
        status = exec_compound(s, e, &consumed);
        if (has_out) {
            char *outdata;
            outdata = outdata_buf;
            s_ncpy(outdata, capbuf, CAPSZ);
            capon = savecap;
            caplen = savelen;
            s_ncpy(capbuf, savebuf, CAPSZ);
            if (write_file(redir_out, outdata,
                           redir_append) < 0) {
                out_s("TASH: cannot create ");
                out_s(redir_out);
                out_c('\n');
                status = 1;
            }
        }
        if (has_in) {
            inon = saveinon;
            inpos = saveinpos;
            inlen = saveinlen;
            s_ncpy(inbuf, savein, INSZ);
        }
        disp_depth--;
        last_status = status;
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
            /* inside $(...)/eval, redefining an
               outer function shadows it in a new
               slot instead of overwriting the
               outer token range */
            for (i = nested_depth ? outer_nfunc : 0;
                 i < nfunc; i++)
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
        int seen_cmd;
        int save_glob;
        int assign_builtin;
        word_start = s;
        seen_cmd = 0;
        assign_builtin = 0;
        save_glob = glob_ok;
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
                    glob_ok = 0;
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
            if (toktype[i] == TK_WORD) {
                /* no pathname expansion in
                   assignment values before the
                   command name */
                int j;
                int assign;
                assign = 0;
                if ((!seen_cmd || assign_builtin) &&
                    is_name_start(
                        toktext[i][0] & 255)) {
                    j = 0;
                    while (is_name_char(
                               toktext[i][j] &
                               255))
                        j++;
                    if (toktext[i][j] == '+' &&
                        toktext[i][j + 1] == '=')
                        j++;
                    assign =
                        toktext[i][j] == '=';
                }
                if (!assign && !seen_cmd) {
                    seen_cmd = 1;
                    /* assignment arguments of
                       export/readonly/local get
                       no field splitting or
                       pathname expansion */
                    assign_builtin =
                        s_eq(toktext[i],
                             "export") ||
                        s_eq(toktext[i],
                             "readonly") ||
                        s_eq(toktext[i], "local");
                }
                glob_ok = assign ? 0 : 1;
                expand_word(toktext[i],
                            assign ? 0 : 1);
            }
        }
        glob_ok = save_glob;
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
                    char *joined;
                    joined = ec_save_val[ec][0];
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
               apply, run, restore.  The first two
               are saved/restored (resident slots,
               not stack arrays); further ones are
               applied and stay (documented cap). */
            int save_has[2];
            int j;
            for (j = 0; j < nassign; j++) {
                char *val;
                char name[16];
                val = val_buf;
                int append;
                char *old;
                assign_split(argv[j], name, val,
                             &append);
                if (j < 2) {
                    s_cpy(ec_save_name[ec][j],
                          name);
                    old = get_var(name);
                    save_has[j] = old != NULL;
                    s_ncpy(ec_save_val[ec][j],
                           old ? old : "",
                           FIELDSZ);
                }
                set_var(name, val);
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
                    set_var(ec_save_name[ec][j],
                            ec_save_val[ec][j]);
                else
                    unset_var(ec_save_name[ec][j]);
            }
            return status;
        }
    }
    return exec_command_dispatch(argc, argv, has_out,
                                 redir_out,
                                 redir_append,
                                 has_in, redir_in);
}
