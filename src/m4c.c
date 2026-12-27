/* m4c.c - M4 eval() expression parser.
 * Precedence climbing over long arithmetic.
 * Operators, loosest first: ?:  ||  &&  |  ^
 * &  == !=  < <= > >=  << >>  + -  * / %
 * ** (right associative)  unary - + ! ~
 * and parentheses (B32: the bitwise, shift
 * and power operators landed 2026-12-28,
 * funded by trimming ccrt_m4).  ev_dead suppresses
 * value computation (and division by zero) in
 * the untaken arm of ?: / && / || while the
 * tokens are still consumed.  Split from m4b.c
 * for CC's per-file relocation cap; see m4.h.
 * NOTE: no adjacent-literal concatenation, and
 * locals only at function top (CC quirks). */
#include "m4.h"

static char *ev_p;
static int ev_err;
static int ev_dead;
static int ev_depth;

static long ev_expr(int min_prec);

static void ev_skip(void)
{
    while (*ev_p == ' ' || *ev_p == '\t' ||
           *ev_p == '\r' || *ev_p == '\n')
        ev_p++;
}

static int ev_accept(char *op)
{
    int i;
    ev_skip();
    for (i = 0; op[i]; i++) {
        if (ev_p[i] != op[i])
            return 0;
    }
    ev_p += i;
    return 1;
}

/* Operator table: text, precedence, code.
 * Codes: the operator itself for one-char ops,
 * else a letter (see ev_apply). */
/* Longest operator first where one is a
 * prefix of another (|| before |, ** before
 * *, << before <= and <).  Codes: p = **,
 * s/S = << and >>, else the operator char
 * or a letter (L/A/E/N/l/g above). */
static char *ev_ops = "||\001L\0&&\002A\0**\013p\0<<\010s\0>>\010S\0<=\007l\0>=\007g\0==\006E\0!=\006N\0<\007<\0>\007>\0|\003|\0^\004^\0&\005&\0+\011+\0-\011-\0*\012*\0/\012/\0%\012%\0";
static long ev_apply(int code, long v, long w)
{
    long r;
    if (ev_dead)
        return 0;
    if (code == '+')
        return v + w;
    if (code == '-')
        return v - w;
    if (code == '*')
        return v * w;
    if (code == '/') {
        if (w == 0) {
            ev_err = 1;
            return 0;
        }
        return v / w;
    }
    if (code == '%') {
        if (w == 0) {
            ev_err = 1;
            return 0;
        }
        return v % w;
    }
    if (code == '<')
        return v < w;
    if (code == '>')
        return v > w;
    if (code == 'l')
        return v <= w;
    if (code == 'g')
        return v >= w;
    if (code == 'E')
        return v == w;
    if (code == 'N')
        return v != w;
    if (code == 'A')
        return (v != 0) && (w != 0);
    if (code == '|')
        return v | w;
    if (code == '^')
        return v ^ w;
    if (code == '&')
        return v & w;
    if (code == 's' || code == 'S') {
        if (w < 0 || w >= 32) {
            ev_err = 1;
            return 0;
        }
        return code == 's' ? v << w : v >> w;
    }
    if (code == 'p') {
        if (w < 0) {
            ev_err = 1;
            return 0;
        }
        r = 1;
        while (w-- > 0)
            r *= v;
        return r;
    }
    return (v != 0) || (w != 0);    /* 'L' */
}

static long ev_primary(void)
{
    long v;
    int any;
    int d;
    ev_skip();
    if (ev_accept("(")) {
        v = ev_expr(0);
        if (!ev_accept(")"))
            ev_err = 1;
        return v;
    }
    v = 0;
    any = 0;
    if (ev_p[0] == '0' && (ev_p[1] == 'x' ||
                           ev_p[1] == 'X')) {
        ev_p += 2;
        while (1) {
            d = *ev_p & 255;
            if (d >= '0' && d <= '9')
                d = d - '0';
            else if (d >= 'a' && d <= 'f')
                d = d - 'a' + 10;
            else if (d >= 'A' && d <= 'F')
                d = d - 'A' + 10;
            else
                break;
            v = v * 16 + d;
            any = 1;
            ev_p++;
        }
    } else {
        while (*ev_p >= '0' && *ev_p <= '9') {
            v = v * 10 + (*ev_p - '0');
            any = 1;
            ev_p++;
        }
    }
    if (!any)
        ev_err = 1;
    return ev_dead ? 0 : v;
}

static long ev_unary(void)
{
    long v;
    ev_skip();
    if (ev_accept("-")) {
        v = ev_unary();
        return ev_dead ? 0 : -v;
    }
    if (ev_accept("+"))
        return ev_unary();
    if (ev_accept("!")) {
        v = ev_unary();
        return ev_dead ? 0 : (v == 0);
    }
    if (ev_accept("~")) {
        v = ev_unary();
        return ev_dead ? 0 : ~v;
    }
    return ev_primary();
}

static long ev_expr(int min_prec)
{
    long v;
    long w;
    long a;
    char *p;
    int prec;
    int code;
    int saved;
    int oplen;
    int i;
    if (++ev_depth > 64) {
        ev_err = 1;
        ev_depth--;
        return 0;
    }
    v = ev_unary();
    while (1) {
        ev_skip();
        if (min_prec == 0 && *ev_p == '?') {
            ev_p++;
            saved = ev_dead;
            if (!ev_dead && v == 0)
                ev_dead = 1;
            a = ev_expr(0);
            ev_dead = saved;
            if (!ev_accept(":"))
                ev_err = 1;
            if (!ev_dead && v != 0)
                ev_dead = 1;
            w = ev_expr(0);
            ev_dead = saved;
            if (!ev_dead)
                v = v ? a : w;
            continue;
        }
        /* find the operator at ev_p; the table
         * is ordered longest-first within each
         * precedence group that needs it (||/&&
         * before |/&, <=/>=/<< />> before </>) */
        p = ev_ops;
        prec = 0;
        code = 0;
        oplen = 0;
        while (*p) {
            i = 0;
            while (p[i] && p[i] == ev_p[i])
                i++;
            if (p[i] == 0 || p[i] < 16) {
                /* matched operator text p[0..i) */
                if (i > 0 && p[i] < 16) {
                    prec = p[i];
                    code = p[i + 1] & 255;
                    oplen = i;
                    break;
                }
            }
            while (*p)
                p++;
            p++;
        }
        if (prec == 0 || prec < min_prec)
            break;
        ev_p += oplen;
        saved = ev_dead;
        if (!ev_dead &&
            ((code == 'A' && v == 0) ||
             (code == 'L' && v != 0)))
            ev_dead = 1;
        w = ev_expr(code == 'p' ? prec
                                : prec + 1);
        ev_dead = saved;
        v = ev_apply(code, v, w);
    }
    ev_depth--;
    return v;
}

long m4_eval(char *s, int *ok)
{
    long v;
    ev_p = s;
    ev_err = 0;
    ev_dead = 0;
    ev_depth = 0;
    v = ev_expr(0);
    ev_skip();
    if (*ev_p != 0)
        ev_err = 1;
    *ok = !ev_err;
    return v;
}
