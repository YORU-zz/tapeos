/* tash3.c - TASH builtins, test, arithmetic,
 * pattern matching, command dispatch. */
#include "tash.h"

/* ---- pattern matching: * ? [class] [!class] ---- */
int pattern_match(char *pat, char *str)
{
    if (!*pat)
        return !*str;
    if (*pat == '*') {
        while (*pat == '*')
            pat++;
        if (!*pat)
            return 1;
        while (*str) {
            if (pattern_match(pat, str))
                return 1;
            str++;
        }
        return pattern_match(pat, str);
    }
    if (!*str)
        return 0;
    if (*pat == '?')
        return pattern_match(pat + 1, str + 1);
    if (*pat == '[') {
        char *p;
        int negate;
        int matched;
        p = pat + 1;
        negate = 0;
        matched = 0;
        if (*p == '!' || *p == '^') {
            negate = 1;
            p++;
        }
        if (*p == ']') {
            if (*str == ']')
                matched = 1;
            p++;
        }
        while (*p && *p != ']') {
            if (p[1] == '-' && p[2] &&
                p[2] != ']') {
                if (*str >= *p && *str <= p[2])
                    matched = 1;
                p += 3;
            } else {
                if (*str == *p)
                    matched = 1;
                p++;
            }
        }
        if (*p != ']')
            return *str == '[' &&
                pattern_match(pat + 1, str + 1);
        if (matched == negate)
            return 0;
        return pattern_match(p + 1, str + 1);
    }
    if (*pat == '\\' && pat[1])
        pat++;
    if (*pat != *str)
        return 0;
    return pattern_match(pat + 1, str + 1);
}

/* ---- arithmetic: + - * / % ( ) comparisons,
   && || ! ~ & | ^ << >>, ternary ?:, vars ---- */
static int arith_expr(void);
static void arith_skip(void)
{
    while (*ap == ' ' || *ap == '\t')
        ap++;
}
static int arith_primary(void)
{
    int v;
    arith_skip();
    if (*ap == '(') {
        ap++;
        v = arith_expr();
        arith_skip();
        if (*ap == ')')
            ap++;
        return v;
    }
    if (*ap == '$')
        ap++;
    if (is_name_start(*ap & 255)) {
        char name[16];
        int i;
        char *val;
        i = 0;
        while (is_name_char(*ap & 255) && i < 15) {
            name[i] = *ap;
            i++;
            ap++;
        }
        name[i] = 0;
        val = get_var(name);
        return val ? atoi_(val) : 0;
    }
    if (is_digit(*ap & 255)) {
        v = 0;
        if (ap[0] == '0' &&
            (ap[1] == 'x' || ap[1] == 'X')) {
            ap += 2;
            while (is_digit(*ap & 255) ||
                   (*ap >= 'a' && *ap <= 'f') ||
                   (*ap >= 'A' && *ap <= 'F')) {
                int d;
                if (is_digit(*ap & 255))
                    d = *ap - '0';
                else if (*ap >= 'a')
                    d = *ap - 'a' + 10;
                else
                    d = *ap - 'A' + 10;
                v = v * 16 + d;
                ap++;
            }
            return v;
        }
        while (is_digit(*ap & 255)) {
            v = v * 10 + (*ap - '0');
            ap++;
        }
        return v;
    }
    if (*ap)
        ap++;
    return 0;
}
static int arith_unary(void)
{
    arith_skip();
    if (*ap == '-') {
        ap++;
        return -arith_unary();
    }
    if (*ap == '+') {
        ap++;
        return arith_unary();
    }
    if (*ap == '!') {
        ap++;
        return !arith_unary();
    }
    if (*ap == '~') {
        ap++;
        return ~arith_unary();
    }
    return arith_primary();
}
static int arith_mul(void)
{
    int v;
    int r;
    v = arith_unary();
    for (;;) {
        arith_skip();
        if (*ap == '*') {
            ap++;
            v = v * arith_unary();
        } else if (*ap == '/') {
            ap++;
            r = arith_unary();
            v = r ? v / r : 0;
        } else if (*ap == '%') {
            ap++;
            r = arith_unary();
            v = r ? v % r : 0;
        } else
            return v;
    }
}
static int arith_add(void)
{
    int v;
    v = arith_mul();
    for (;;) {
        arith_skip();
        if (*ap == '+') {
            ap++;
            v = v + arith_mul();
        } else if (*ap == '-') {
            ap++;
            v = v - arith_mul();
        } else
            return v;
    }
}
static int arith_shift(void)
{
    int v;
    v = arith_add();
    for (;;) {
        arith_skip();
        if (ap[0] == '<' && ap[1] == '<') {
            ap += 2;
            v = v << arith_add();
        } else if (ap[0] == '>' && ap[1] == '>') {
            ap += 2;
            v = v >> arith_add();
        } else
            return v;
    }
}
static int arith_rel(void)
{
    int v;
    int r;
    v = arith_shift();
    for (;;) {
        arith_skip();
        if (ap[0] == '<' && ap[1] == '=') {
            ap += 2;
            r = arith_shift();
            v = v <= r;
        } else if (ap[0] == '>' && ap[1] == '=') {
            ap += 2;
            r = arith_shift();
            v = v >= r;
        } else if (*ap == '<') {
            ap++;
            r = arith_shift();
            v = v < r;
        } else if (*ap == '>') {
            ap++;
            r = arith_shift();
            v = v > r;
        } else
            return v;
    }
}
static int arith_eq(void)
{
    int v;
    int r;
    v = arith_rel();
    for (;;) {
        arith_skip();
        if (ap[0] == '=' && ap[1] == '=') {
            ap += 2;
            r = arith_rel();
            v = v == r;
        } else if (ap[0] == '!' && ap[1] == '=') {
            ap += 2;
            r = arith_rel();
            v = v != r;
        } else
            return v;
    }
}
static int arith_bit(void)
{
    int v;
    v = arith_eq();
    for (;;) {
        arith_skip();
        if (*ap == '&' && ap[1] != '&') {
            ap++;
            v = v & arith_eq();
        } else if (*ap == '^') {
            ap++;
            v = v ^ arith_eq();
        } else if (*ap == '|' && ap[1] != '|') {
            ap++;
            v = v | arith_eq();
        } else
            return v;
    }
}
static int arith_expr(void)
{
    int v;
    int r;
    v = arith_bit();
    for (;;) {
        arith_skip();
        if (ap[0] == '&' && ap[1] == '&') {
            ap += 2;
            r = arith_bit();
            v = v && r;
        } else if (ap[0] == '|' && ap[1] == '|') {
            ap += 2;
            r = arith_bit();
            v = v || r;
        } else if (*ap == '?') {
            int t;
            int f;
            ap++;
            t = arith_expr();
            arith_skip();
            if (*ap == ':')
                ap++;
            f = arith_expr();
            v = v ? t : f;
        } else
            return v;
    }
}
int arith_eval(char *expr)
{
    /* assignment inside arithmetic: NAME=expr,
       NAME+=expr etc (single, at top) */
    char *p;
    p = expr;
    while (*p == ' ')
        p++;
    if (is_name_start(*p & 255)) {
        char name[16];
        int i;
        char *q;
        i = 0;
        q = p;
        while (is_name_char(*q & 255) && i < 15) {
            name[i] = *q;
            i++;
            q++;
        }
        name[i] = 0;
        while (*q == ' ')
            q++;
        if (*q == '=' && q[1] != '=') {
            int v;
            char buf[16];
            ap = q + 1;
            v = arith_expr();
            itoa_(v, buf);
            set_var(name, buf);
            return v;
        }
        if ((q[0] == '+' || q[0] == '-' ||
             q[0] == '*' || q[0] == '/' ||
             q[0] == '%') && q[1] == '=') {
            int v;
            int old;
            char *val;
            char buf[16];
            val = get_var(name);
            old = val ? atoi_(val) : 0;
            ap = q + 2;
            v = arith_expr();
            if (q[0] == '+')
                v = old + v;
            else if (q[0] == '-')
                v = old - v;
            else if (q[0] == '*')
                v = old * v;
            else if (q[0] == '/')
                v = v ? old / v : 0;
            else
                v = v ? old % v : 0;
            itoa_(v, buf);
            set_var(name, buf);
            return v;
        }
    }
    ap = expr;
    return arith_expr();
}

/* ---- test / [ ---- */
