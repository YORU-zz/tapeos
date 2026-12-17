/* cpp03.c - CPP (split out of CC 2026-12-17; was cc07.c): handle_directive */
#include "cpp.h"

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
void undef_macro(char *name);
void str_copy(char *dst, char *src);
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
        i = skip_ws(line, i);
        read_id(line, i, id);
        undef_macro(id);
        return;
    }
    if (str_eq(word, "error")) {
        error(line + i);
        return;
    }
    if (str_eq(word, "line")) {
        /* #line N ["file"]: renumber CPP's own
           error reports.  No marker is emitted:
           CC reads plain preprocessed text, so
           CC error lines count output lines (the
           blank lines CPP leaves for directives
           keep them aligned with the main source
           until an #include inserts text). */
        int n;
        i = skip_ws(line, i);
        n = 0;
        while (line[i] >= '0' && line[i] <= '9') {
            n = n * 10 + line[i] - '0';
            i++;
        }
        if (n > 0)
            cpp_cur_line = n - 1;
        i = skip_ws(line, i);
        if (line[i] == 34) {
            int j;
            i++;
            j = 0;
            while (line[i] && line[i] != 34) {
                if (j < 63)
                    id[j++] = line[i];
                i++;
            }
            id[j] = 0;
            if (j > 0)
                str_copy(cpp_cur_file, id);
        }
        return;
    }
    /* pragma/ident and unknown directives: ignore,
       as the in-CC preprocessor did */
}

