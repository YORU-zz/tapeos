/* tash13.c - TASH builtins (second half) */
#include "tash.h"
int run_builtin2(int argc, char **argv, int *handled)
{
    int i;
    *handled = 1;
    if (s_eq(argv[0], "read")) {
        char *line;
        int n;
        line = line_buf;
        n = read_line_stdin(line, 128);
        if (n < 0) {
            for (i = 1; i < argc; i++)
                set_var(argv[i], "");
            return 1;
        }
        if (argc < 2) {
            set_var("REPLY", line);
            return 0;
        }
        {
            char *p;
            p = line;
            for (i = 1; i < argc; i++) {
                char word[FIELDSZ];
                int j;
                while (*p == ' ' || *p == '\t')
                    p++;
                if (i == argc - 1) {
                    s_ncpy(word, p, FIELDSZ);
                } else {
                    j = 0;
                    while (*p && *p != ' ' &&
                           *p != '\t' &&
                           j < FIELDSZ - 1) {
                        word[j] = *p;
                        j++;
                        p++;
                    }
                    word[j] = 0;
                }
                set_var(argv[i], word);
            }
        }
        return 0;
    }
    if (s_eq(argv[0], "eval")) {
        char *joined;
        int l;
        joined = line_buf;
        joined[0] = 0;
        l = 0;
        for (i = 1; i < argc; i++) {
            if (i > 1 && l < 126) {
                joined[l] = ' ';
                l++;
            }
            s_ncpy(joined + l, argv[i], 128 - l);
            l = s_len(joined);
        }
        return exec_list_str(joined);
    }
    if (s_eq(argv[0], ".")) {
        char *buf;
        buf = dot_buf;
        if (argc < 2)
            return 2;
        if (load_file(argv[1], buf, SRCSZ) < 0) {
            out_s("TASH: .: cannot open ");
            out_s(argv[1]);
            out_c('\n');
            return 1;
        }
        return exec_list_str(buf);
    }
    if (s_eq(argv[0], "cat")) {
        char *buf;
        buf = cat_buf;
        if (argc < 2 ||
            (argc == 2 && s_eq(argv[1], "-"))) {
            char *line;
        line = line_buf;
            while (read_line_stdin(line, 128) >= 0) {
                out_s(line);
                out_c('\n');
            }
            return 0;
        }
        for (i = 1; i < argc; i++) {
            if (load_file(argv[i], buf, 512) < 0) {
                out_s("TASH: cat: ");
                out_s(argv[i]);
                out_s(": no such file\n");
                return 1;
            }
            out_s(buf);
        }
        return 0;
    }
    return run_builtin3(argc, argv, handled);
}
