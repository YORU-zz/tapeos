/* cc07.c - CC: handle_directive */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int pool_add(char *s);
int str_eq(char *a, char *b);
int find_macro(char *name);
int skip_ws(char *s, int i);
int read_id(char *s, int i, char *dst);
int eval_if(char *s);
int cond_is_active(void);
void add_macro(char *name, char *body, int nparam);
int preprocess_file(char *name, int depth);

void handle_directive(char *line, int depth)
{
    int i;
    char word[64];
    char id[64];
    i = skip_ws(line, 1);
    i = read_id(line, i, word);
    if (str_eq(word, "ifdef") || str_eq(word, "ifndef")) {
        int def;
        i = skip_ws(line, i);
        read_id(line, i, id);
        def = find_macro(id) >= 0;
        if (str_eq(word, "ifndef"))
            def = !def;
        if (cond_depth < 32) {
            cond_active[cond_depth] = def;
            cond_taken[cond_depth] = def;
            cond_else[cond_depth] = 0;
            cond_depth++;
        }
        return;
    }
    if (str_eq(word, "if")) {
        int v;
        v = cond_is_active() ? eval_if(line + i) : 0;
        if (cond_depth < 32) {
            cond_active[cond_depth] = v != 0;
            cond_taken[cond_depth] = v != 0;
            cond_else[cond_depth] = 0;
            cond_depth++;
        }
        return;
    }
    if (str_eq(word, "elif")) {
        int d;
        d = cond_depth - 1;
        if (d >= 0 && !cond_else[d]) {
            if (cond_taken[d]) {
                cond_active[d] = 0;
            } else {
                int save;
                save = cond_active[d];
                cond_active[d] = 1;
                cond_active[d] = eval_if(line + i) != 0;
                cond_taken[d] = cond_active[d];
            }
        }
        return;
    }
    if (str_eq(word, "else")) {
        int d;
        d = cond_depth - 1;
        if (d >= 0) {
            cond_active[d] = !cond_taken[d];
            cond_taken[d] = 1;
            cond_else[d] = 1;
        }
        return;
    }
    if (str_eq(word, "endif")) {
        if (cond_depth > 0)
            cond_depth--;
        return;
    }
    if (!cond_is_active())
        return;
    if (str_eq(word, "include")) {
        char fname[64];
        int j;
        i = skip_ws(line, i);
        if (line[i] == 34 || line[i] == '<') {
            int close;
            close = line[i] == 34 ? 34 : '>';
            i++;
            j = 0;
            while (line[i] && line[i] != close) {
                if (j < 63)
                    fname[j++] = line[i];
                i++;
            }
            fname[j] = 0;
            if (depth < 4)
                preprocess_file(fname, depth + 1);
            else
                error("include too deep");
        } else
            error("bad include");
        return;
    }
    if (str_eq(word, "define")) {
        int nparam;
        int m;
        i = skip_ws(line, i);
        i = read_id(line, i, id);
        nparam = -1;
        if (line[i] == '(') {
            char pname[64];
            nparam = 0;
            i++;
            i = skip_ws(line, i);
            if (line[i] != ')') {
                while (1) {
                    i = skip_ws(line, i);
                    i = read_id(line, i, pname);
                    m = find_macro(id);
                    if (m < 0) {
                        if (nmacro < MAXMACRO) {
                            m = nmacro;
                            nmacro++;
                            macro_name[m] = pool_add(id);
                            macro_body[m] = pool_add("");
                            macro_nparam[m] = -1;
                        }
                    }
                    if (m >= 0 && nparam < 4)
                        macro_param[m * 4 + nparam] = pool_add(pname);
                    nparam++;
                    i = skip_ws(line, i);
                    if (line[i] == ',') {
                        i++;
                        continue;
                    }
                    break;
                }
            }
            if (line[i] == ')')
                i++;
        }
        i = skip_ws(line, i);
        add_macro(id, line + i, nparam);
        return;
    }
    if (str_eq(word, "undef")) {
        int m;
        i = skip_ws(line, i);
        read_id(line, i, id);
        m = find_macro(id);
        if (m >= 0) {
            nmacro--;
            macro_name[m] = macro_name[nmacro];
            macro_body[m] = macro_body[nmacro];
            macro_nparam[m] = macro_nparam[nmacro];
            macro_param[m * 4] = macro_param[nmacro * 4];
            macro_param[m * 4 + 1] = macro_param[nmacro * 4 + 1];
            macro_param[m * 4 + 2] = macro_param[nmacro * 4 + 2];
            macro_param[m * 4 + 3] = macro_param[nmacro * 4 + 3];
        }
        return;
    }
    if (str_eq(word, "error")) {
        error(line + i);
        return;
    }
    /* pragma/line/ident: ignore */
}

