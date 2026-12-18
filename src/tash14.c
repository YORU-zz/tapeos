/* tash14.c - TASH nested exec */
#include "tash.h"
int exec_list_str(char *src)
{
    int save_nfields;
    int save_ntok;
    int save_tokp;
    int i;
    int status;
    s_ncpy(local_src, src, 768);
    s_ncpy(save_pool, tokpool, TOKPOOL);
    save_ntok = ntok;
    save_tokp = tokp;
    for (i = 0; i < ntok; i++) {
        save_type[i] = toktype[i];
        save_text[i] = toktext[i];
    }
    /* function ranges point into old tokens;
       they are invalid during nested exec, which
       only matters for calls inside $(...)/eval
       of previously defined functions: documented
       limitation, ranges restored after. */
    for (i = 0; i < nfunc; i++) {
        save_func_s[i] = fstart[i];
        save_func_e[i] = fend[i];
    }
    save_nfields = nfields;
    for (i = 0; i < nfields; i++)
        s_ncpy(save_fields[i], fields[i], FIELDSZ);
    {
        int save_explen;
        exp_save(save_exp, &save_explen);
        tokenize(local_src);
        status = exec_list(0, ntok);
        exp_restore(save_exp, save_explen);
    }
    nfields = save_nfields;
    for (i = 0; i < nfields; i++)
        s_ncpy(fields[i], save_fields[i], FIELDSZ);
    s_ncpy(tokpool, save_pool, TOKPOOL);
    ntok = save_ntok;
    tokp = save_tokp;
    for (i = 0; i < ntok; i++) {
        toktype[i] = save_type[i];
        toktext[i] = save_text[i];
    }
    for (i = 0; i < nfunc; i++) {
        fstart[i] = save_func_s[i];
        fend[i] = save_func_e[i];
    }
    return status;
}

/* assignment word? NAME=value or NAME+=value */
int assign_split(char *w, char *name,
                        char *val, int *append)
{
    int i;
    i = 0;
    if (!is_name_start(w[0] & 255))
        return 0;
    while (is_name_char(w[i] & 255))
        i++;
    *append = 0;
    if (w[i] == '+' && w[i + 1] == '=') {
        *append = 1;
        i++;
    }
    if (w[i] != '=')
        return 0;
    {
        int j;
        for (j = 0; j < i - *append && j < 15; j++)
            name[j] = w[j];
        name[j] = 0;
    }
    s_ncpy(val, w + i + 1, 256);
    return 1;
}

int call_function(int fi, int argc,
                         char **argv)
{
    char *save_args;
    char save_name[16];
    int cd;
    cd = call_depth < 2 ? call_depth : 1;
    call_depth++;
    save_args = save_args_buf + cd * 180;
    int save_npos;
    int save_frame;
    int i;
    int status;
    save_npos = npos;
    s_ncpy(save_name, posname, 16);
    for (i = 0; i < npos; i++)
        s_ncpy(save_args + i * FIELDSZ, posargs[i], FIELDSZ);
    npos = 0;
    for (i = 1; i < argc && npos < 5; i++) {
        s_ncpy(posargs[npos], argv[i], FIELDSZ);
        npos++;
    }
    save_frame = curframe;
    curframe = nextframe;
    nextframe++;
    func_depth++;
    status = exec_list(fstart[fi], fend[fi]);
    func_depth--;
    if (flow == 3) {
        status = ret_status;
        flow = 0;
    }
    /* drop locals of this frame */
    for (i = 0; i < nvar; i++)
        if (vframe[i] == curframe) {
            vframe[i] = -1;
            vname[i][0] = 0;
        }
    curframe = save_frame;
    npos = save_npos;
    s_ncpy(posname, save_name, 16);
    for (i = 0; i < npos; i++)
        s_ncpy(posargs[i], save_args + i * FIELDSZ, FIELDSZ);
    last_status = status;
    call_depth--;
    return status;
}

