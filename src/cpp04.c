/* cpp04.c - CPP (split out of CC 2026-12-17;
   was cc08.c): preprocess_file, cpp_reset.
   Changes from the in-CC form: output streams
   through pp_putc (cpp00.c) instead of filling
   the RG_PP big buffer, directive lines leave a
   blank line so output line numbers stay aligned
   with the main source until an #include inserts
   text, the current file/line is tracked for
   error messages, and -I prefixes join the
   include search after the including file's own
   directory. */
#include "cpp.h"

/* defined in other TUs (or below) */
void error(char *msg);
void error_id(char *msg, char *id);
void str_copy(char *dst, char *src);
void pp_putc(int c);
void pp_puts(char *s);
int skip_ws(char *s, int i);
void expand_text(char *s, int depth);
int cond_is_active(void);
void add_macro(char *name, char *body, int nparam);
void handle_directive(char *line, int depth);

/* Try prefix + name (a '/' is inserted unless the
   prefix already ends in '/' or ':').  On success
   path holds the name that opened. */
static int open_with_prefix(char *prefix, char *name,
                            char *path)
{
    int i;
    int len;
    i = 0;
    while (prefix[i] && i < 100) {
        path[i] = prefix[i];
        i++;
    }
    if (i > 0 && path[i - 1] != '/' &&
        path[i - 1] != ':' && i < 126)
        path[i++] = '/';
    len = 0;
    while (name[len] && i < 126) {
        path[i] = name[len];
        i++;
        len++;
    }
    path[i] = 0;
    return pf_read_open(path) == 0;
}

static void copy64(char *dst, char *src)
{
    int i;
    i = 0;
    while (src[i] && i < 63) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

int preprocess_file(char *name, int depth)
{
    int c;
    int len;
    int i;
    char path[128];
    char save_dir[64];
    char save_file[64];
    int save_line;
    if (depth > 0)
        pf_read_save(depth - 1);
    str_copy(save_file, cpp_cur_file);
    save_line = cpp_cur_line;
    str_copy(path, name);
    if (pf_read_open(path) != 0) {
        /* retry relative to the including file's
           directory (inc_dir, with trailing / or :),
           then each -I prefix in order */
        int ok;
        ok = 0;
        if (name[0] != '/' &&
            !(name[0] && name[1] && name[2] &&
              name[3] == ':')) {
            if (inc_dir[0])
                ok = open_with_prefix(inc_dir, name,
                                      path);
            i = 0;
            while (!ok && i < cpp_ninc) {
                ok = open_with_prefix(cpp_inc[i],
                                      name, path);
                i++;
            }
        }
        if (!ok) {
            if (depth > 0)
                pf_read_restore(depth - 1);
            error_id("cannot open ", name);
            return -1;
        }
    }
    copy64(cpp_cur_file, path);
    cpp_cur_line = 1;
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
            if (c2 == 10) {
                cpp_cur_line++;
                continue;
            }
            if (c2 == 13) {
                c2 = pf_read_getc();
                if (c2 == 10) {
                    cpp_cur_line++;
                    continue;
                }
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
                /* blank line for the directive, so
                   output lines track the main source
                   (an #include's inserted text is
                   the remaining drift) */
                pp_putc(10);
            } else if (cond_is_active()) {
                expand_text(line_buf, 0);
                pp_puts(exp_buf);
                pp_putc(10);
            } else {
                pp_putc(10);
            }
            cpp_cur_line++;
            continue;
        }
        if (len < 510)
            line_buf[len++] = c;
    }
    if (len > 0) {
        line_buf[len] = 0;
        i = skip_ws(line_buf, 0);
        if (line_buf[i] == '#') {
            handle_directive(line_buf + i, depth);
            pp_putc(10);
        } else if (cond_is_active()) {
            expand_text(line_buf, 0);
            pp_puts(exp_buf);
            pp_putc(10);
        }
    }
    if (depth == 0) {
        if (in_comment)
            error("unterminated comment");
        if (cond_depth > 0)
            error("unterminated #if");
    }
    pf_read_close();
    str_copy(inc_dir, save_dir);
    str_copy(cpp_cur_file, save_file);
    cpp_cur_line = save_line;
    if (depth > 0)
        pf_read_restore(depth - 1);
    return 0;
}

/* Reset all preprocessor state and install the
   predefined macros.  __CC__ keeps the meaning it
   had inside CC (this text is headed for CC);
   __CPP__ marks the separate preprocessor.  The
   caller applies -D/-U after this, in argument
   order, then runs preprocess_file. */
void cpp_reset(void)
{
    nmacro = 0;
    pool_len = 0;
    cond_depth = 0;
    in_comment = 0;
    err_count = 0;
    inc_dir[0] = 0;
    cpp_cur_file[0] = 0;
    cpp_cur_line = 0;
    cpp_out_file = 0;
    cpp_out_len = 0;
    cpp_ninc = 0;
    str_copy(line_buf, "__CC__");
    str_copy(exp_buf, "1");
    add_macro(line_buf, exp_buf, -1);
    str_copy(line_buf, "__CPP__");
    add_macro(line_buf, exp_buf, -1);
}
