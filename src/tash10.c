/* tash10.c - TASH test builtin */
#include "tash.h"
static int file_exists(char *name)
{
    char *buf;
    buf = test_buf;
    return load_file(name, buf, 36) >= 0;
}
static int test_primary(int argc, char **argv,
                        int *pos)
{
    char *a;
    if (*pos >= argc)
        return 0;
    a = argv[*pos];
    if (s_eq(a, "!")) {
        (*pos)++;
        return !test_primary(argc, argv, pos);
    }
    if (s_eq(a, "(")) {
        int v;
        (*pos)++;
        v = test_primary(argc, argv, pos);
        /* -a/-o inside parens: simple fold */
        while (*pos < argc &&
               (s_eq(argv[*pos], "-a") ||
                s_eq(argv[*pos], "-o"))) {
            int is_and;
            int r;
            is_and = s_eq(argv[*pos], "-a");
            (*pos)++;
            r = test_primary(argc, argv, pos);
            v = is_and ? (v && r) : (v || r);
        }
        if (*pos < argc && s_eq(argv[*pos], ")"))
            (*pos)++;
        return v;
    }
    if (a[0] == '-' && a[1] && !a[2] &&
        *pos + 1 < argc) {
        char *operand;
        operand = argv[*pos + 1];
        *pos += 2;
        if (a[1] == 'z')
            return operand[0] == 0;
        if (a[1] == 'n')
            return operand[0] != 0;
        if (a[1] == 'e' || a[1] == 'f' ||
            a[1] == 's')
            return file_exists(operand);
        if (a[1] == 'd')
            return operand[s_len(operand) - 1] ==
                '/' || s_eq(operand, "/");
        if (a[1] == 'r' || a[1] == 'w' ||
            a[1] == 'x')
            return file_exists(operand);
        return 0;
    }
    if (*pos + 2 < argc) {
        char *op;
        char *b;
        op = argv[*pos + 1];
        b = argv[*pos + 2];
        if (s_eq(op, "=") || s_eq(op, "==")) {
            *pos += 3;
            return s_eq(a, b);
        }
        if (s_eq(op, "!=")) {
            *pos += 3;
            return !s_eq(a, b);
        }
        if (s_eq(op, "-eq") || s_eq(op, "-ne") ||
            s_eq(op, "-lt") || s_eq(op, "-le") ||
            s_eq(op, "-gt") || s_eq(op, "-ge")) {
            int x;
            int y;
            x = atoi_(a);
            y = atoi_(b);
            *pos += 3;
            if (s_eq(op, "-eq"))
                return x == y;
            if (s_eq(op, "-ne"))
                return x != y;
            if (s_eq(op, "-lt"))
                return x < y;
            if (s_eq(op, "-le"))
                return x <= y;
            if (s_eq(op, "-gt"))
                return x > y;
            return x >= y;
        }
        if (s_eq(op, "<")) {
            *pos += 3;
            return s_cmp(a, b) < 0;
        }
        if (s_eq(op, ">")) {
            *pos += 3;
            return s_cmp(a, b) > 0;
        }
    }
    (*pos)++;
    return a[0] != 0;
}
int test_eval(int argc, char **argv)
{
    int pos;
    int v;
    if (argc == 0)
        return 1;
    pos = 0;
    v = test_primary(argc, argv, &pos);
    while (pos < argc) {
        if (s_eq(argv[pos], "-a")) {
            int r;
            pos++;
            r = test_primary(argc, argv, &pos);
            v = v && r;
        } else if (s_eq(argv[pos], "-o")) {
            int r;
            pos++;
            r = test_primary(argc, argv, &pos);
            v = v || r;
        } else
            break;
    }
    return v ? 0 : 1;
}

/* ---- builtins ---- */
