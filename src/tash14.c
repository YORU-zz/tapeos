/* tash14.c - TASH nested exec */
#include "tash.h"
/* tokpool holds NUL-separated token texts:
   copy it byte-wise, never with s_ncpy. */
static void pool_copy(char *dst, char *src)
{
    int i;
    for (i = 0; i < TOKPOOL; i++)
        dst[i] = src[i];
}
/* Byte-wise swap with no scratch buffer:
   the obvious cleanbuf scratch sits in the
   stack growth path (0xD600) and writing
   768 bytes there overwrote live frames of
   the nested exec (xmil: $(f world) gained
   two garbage bytes, printf in a function
   under $(...) crashed). */
static void pool_swap(void)
{
    int i;
    char t;
    for (i = 0; i < TOKPOOL; i++) {
        t = tokpool[i];
        tokpool[i] = save_pool[i];
        save_pool[i] = t;
    }
}
int exec_list_str(char *src)
{
    int save_nfields;
    int save_nfunc;
    int save_outer;
    int i;
    int status;
    s_ncpy(local_src, src, 768);
    pool_copy(save_pool, tokpool);
    save_ntok_g = ntok;
    save_tokp_g = tokp;
    for (i = 0; i < ntok; i++) {
        save_type[i] = toktype[i];
        save_text[i] = toktext[i];
    }
    /* Function ranges point into the outer
       tokens.  During nested exec an existing
       function (index < outer_nfunc) is called
       by swapping the token arrays back in
       (call_function below), so $(...)/eval can
       call previously defined functions.  One
       save level: a function body that itself
       uses $(...)/eval/dot/alias expansion
       overwrites the saved inner tokens and
       the swap-back then restores the wrong
       set (documented residual). */
    save_nfunc = nfunc;
    save_outer = outer_nfunc;
    outer_nfunc = nfunc;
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
        nested_depth++;
        status = exec_list(0, ntok);
        nested_depth--;
        exp_restore(save_exp, save_explen);
    }
    nfields = save_nfields;
    for (i = 0; i < nfields; i++)
        s_ncpy(fields[i], save_fields[i], FIELDSZ);
    pool_copy(tokpool, save_pool);
    ntok = save_ntok_g;
    tokp = save_tokp_g;
    for (i = 0; i < ntok; i++) {
        toktype[i] = save_type[i];
        toktext[i] = save_text[i];
    }
    for (i = 0; i < save_nfunc; i++) {
        fstart[i] = save_func_s[i];
        fend[i] = save_func_e[i];
    }
    outer_nfunc = save_outer;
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
    if (nested_depth > 0 && fi < outer_nfunc) {
        /* existing function called from nested
           exec: swap the outer tokens back in
           for the body, then swap back. */
        int t;
        char *tp;
        pool_swap();
        for (i = 0; i < MAXTOK; i++) {
            t = toktype[i];
            toktype[i] = save_type[i];
            save_type[i] = t;
            tp = toktext[i];
            toktext[i] = save_text[i];
            save_text[i] = tp;
        }
        t = ntok;
        ntok = save_ntok_g;
        save_ntok_g = t;
        t = tokp;
        tokp = save_tokp_g;
        save_tokp_g = t;
        status = exec_list(fstart[fi], fend[fi]);
        pool_swap();
        for (i = 0; i < MAXTOK; i++) {
            t = toktype[i];
            toktype[i] = save_type[i];
            save_type[i] = t;
            tp = toktext[i];
            toktext[i] = save_text[i];
            save_text[i] = tp;
        }
        t = ntok;
        ntok = save_ntok_g;
        save_ntok_g = t;
        t = tokp;
        tokp = save_tokp_g;
        save_tokp_g = t;
    } else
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

