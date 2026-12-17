/* cc08.c - CC: preprocess_file, preprocess */
#include "cc.h"

/* defined in other TUs (or below) */
void error_id(char *msg, char *id);
void str_copy(char *dst, char *src);
void pp_putc(int c);
void pp_puts(char *s);
int skip_ws(char *s, int i);
void expand_text(char *s, int depth);
int cond_is_active(void);
void add_macro(char *name, char *body, int nparam);
void handle_directive(char *line, int depth);

int preprocess_file(char *name, int depth)
{
    int c;
    int len;
    int i;
    char path[128];
    char save_dir[64];
    if (depth > 0)
        pf_read_save(depth - 1);
    str_copy(path, name);
    if (pf_read_open(path) != 0) {
        /* retry relative to the including file's
           directory (inc_dir, with trailing / or :) */
        int ok;
        ok = 0;
        if (inc_dir[0] && name[0] != '/' &&
            name[0] != ':') {
            i = 0;
            while (inc_dir[i] && i < 100) {
                path[i] = inc_dir[i];
                i++;
            }
            len = 0;
            while (name[len] && i < 126) {
                path[i] = name[len];
                i++;
                len++;
            }
            path[i] = 0;
            if (pf_read_open(path) == 0)
                ok = 1;
        }
        if (!ok) {
            if (depth > 0)
                pf_read_restore(depth - 1);
            error_id("cannot open ", name);
            return -1;
        }
    }
    /* nested includes resolve against this file */
    str_copy(save_dir, inc_dir);
    inc_dir[0] = 0;
    i = 0;
    len = 0;
    while (path[i]) {
        if (path[i] == '/' || path[i] == ':')
            len = i + 1;
        i++;
    }
    i = 0;
    while (i < len && i < 63) {
        inc_dir[i] = path[i];
        i++;
    }
    inc_dir[i] = 0;
    len = 0;
    while (1) {
        c = pf_read_getc();
        if (c < 0)
            break;
        if (c == 92 && !in_comment) {
            /* line splicing: backslash-newline joins
               lines (also inside #define); without
               this a continued macro body hangs the
               expander */
            int c2;
            c2 = pf_read_getc();
            if (c2 == 10)
                continue;
            if (c2 == 13) {
                c2 = pf_read_getc();
                if (c2 == 10)
                    continue;
            }
            if (len < 510)
                line_buf[len++] = 92;
            c = c2;
            if (c < 0)
                break;
        }
        if (in_comment) {
            if (c == '*' ) {
                int c2;
                c2 = pf_read_getc();
                if (c2 == '/') {
                    in_comment = 0;
                    c = 32;
                } else {
                    if (c2 >= 0 && len < 500) {
                        /* keep scanning: push back not
                           available, treat as space */
                    }
                    continue;
                }
            } else {
                if (c == 10) {
                    /* newline inside comment ends line */
                } else
                    continue;
            }
        }
        if (c == '/' && !in_comment) {
            int c2;
            c2 = pf_read_getc();
            if (c2 == '*') {
                in_comment = 1;
                c = 32;
            } else if (c2 == '/') {
                while (c >= 0 && c != 10)
                    c = pf_read_getc();
                if (c < 0)
                    break;
            } else {
                if (len < 510)
                    line_buf[len++] = '/';
                c = c2;
                if (c < 0)
                    break;
            }
        }
        if (c == 13)
            continue;
        if (c == 10) {
            line_buf[len] = 0;
            len = 0;
            i = skip_ws(line_buf, 0);
            if (line_buf[i] == '#') {
                handle_directive(line_buf + i, depth);
            } else if (cond_is_active()) {
                expand_text(line_buf, 0);
                pp_puts(exp_buf);
                pp_putc(10);
            } else {
                pp_putc(10);
            }
            continue;
        }
        if (len < 510)
            line_buf[len++] = c;
    }
    if (len > 0) {
        line_buf[len] = 0;
        i = skip_ws(line_buf, 0);
        if (line_buf[i] == '#')
            handle_directive(line_buf + i, depth);
        else if (cond_is_active()) {
            expand_text(line_buf, 0);
            pp_puts(exp_buf);
            pp_putc(10);
        }
    }
    pf_read_close();
    str_copy(inc_dir, save_dir);
    if (depth > 0)
        pf_read_restore(depth - 1);
    return 0;
}

int preprocess(char *inname)
{
    nmacro = 0;
    cond_depth = 0;
    in_comment = 0;
    pp_len = 0;
    inc_dir[0] = 0;
    /* add_macro is in another overlay: string
       literals in this overlay would be overwritten
       when it loads, so pass resident buffers. */
    str_copy(line_buf, "__CC__");
    str_copy(exp_buf, "1");
    add_macro(line_buf, exp_buf, -1);
    return preprocess_file(inname, 0);
}

