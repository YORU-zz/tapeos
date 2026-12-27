/* m4e.c - M4 builtins, second half: eval,
 * incr/decr, len, substr, index, and (B32,
 * 2026-12-28) shift, translit, defn, indir,
 * format, errprint, m4exit, __file__ and
 * __line__.  Dispatched by index (see m4d.c).
 * Split for CC's per-file relocation cap.
 * NOTE: no adjacent-literal concatenation, and
 * locals only at function top (CC quirks). */
#include "m4.h"

static void out_num(long v)
{
    char num[16];
    m4_ltoa(v, num);
    process_string(num);
}

/* translit range expansion: a-z and z-a are
 * ranges; a dash first, last, or right after
 * a range end is a literal dash (the GNU
 * rule, so "+--1-5" is +, -, 1..5). */
static void expand_range(char *s, struct Buf *b)
{
    int i;
    int c;
    int e;
    int step;
    for (i = 0; s[i]; i++) {
        if (s[i + 1] == '-' && s[i + 2]) {
            c = s[i] & 255;
            for (;;) {
                e = s[i + 2] & 255;
                step = e >= c ? 1 : -1;
                for (;;) {
                    buf_putc(b, c);
                    if (c == e)
                        break;
                    c += step;
                }
                i += 2;
                /* back-to-back ranges share
                 * the endpoint: a-c-a is
                 * a b c b a, c once */
                if (s[i + 1] != '-' ||
                    !s[i + 2])
                    break;
                c = e + (s[i + 2] >= e
                             ? 1 : -1);
                if ((s[i + 2] & 255) == e) {
                    i += 2;
                    break;
                }
            }
        } else
            buf_putc(b, s[i] & 255);
    }
}

/* Returns 1 when the builtin was handled. */
int builtin2(int bi, char **args, int nargs,
             struct Src *src)
{
    int i;
    int ok;
    long v;
    long from;
    long ln;
    int sl;
    int pl;
    int j;
    int found;
    struct Buf b;
    struct Buf fb;
    struct Buf tb;
    buf_init(&b);
    if (bi == 14) {         /* eval */
        if (nargs < 1)
            return 1;
        expand_arg(args, 0);
        v = m4_eval(args[0], &ok);
        if (!ok) {
            m4_error("eval");
            v = 0;
        }
        out_num(v);
        return 1;
    }
    if (bi <= 16) {         /* incr/decr */
        if (nargs < 1)
            return 1;
        v = arg_long(args, 0, &ok);
        if (!ok) {
            m4_error("number");
            v = 0;
        }
        v += bi == 15 ? 1 : -1;
        out_num(v);
        return 1;
    }
    if (bi == 17) {         /* len */
        if (nargs < 1)
            return 1;
        expand_arg(args, 0);
        out_num((long)m4_slen(args[0]));
        return 1;
    }
    if (bi == 18) {         /* substr */
        if (nargs < 2)
            return 1;
        expand_arg(args, 0);
        from = arg_long(args, 1, &ok);
        if (!ok)
            from = 0;
        sl = m4_slen(args[0]);
        ln = sl;
        if (nargs >= 3) {
            ln = arg_long(args, 2, &ok);
            if (!ok)
                ln = 0;
        }
        if (from < 0)
            from = 0;
        if (from > sl)
            from = sl;
        if (ln < 0)
            ln = 0;
        if (from + ln > sl)
            ln = sl - from;
        buf_putn(&b, args[0] + (int)from,
                 (int)ln);
        rescan_buf(&b);
        return 1;
    }
    if (bi == 19) {         /* index */
        if (nargs < 2)
            return 1;
        expand_arg(args, 0);
        expand_arg(args, 1);
        sl = m4_slen(args[0]);
        pl = m4_slen(args[1]);
        found = -1;
        for (i = 0; i + pl <= sl; i++) {
            for (j = 0; j < pl; j++) {
                if (args[0][i + j] != args[1][j])
                    break;
            }
            if (j == pl) {
                found = i;
                break;
            }
        }
        out_num((long)found);
        return 1;
    }
    if (bi == 20) {         /* shift */
        /* Arguments 2.. verbatim, comma
         * separated, rescanned: with $@ as
         * the argument list this is the
         * usual recursion step, matching
         * this implementation's $@ (the
         * collected argument text, quotes
         * kept). */
        for (i = 1; i < nargs; i++) {
            if (i > 1)
                buf_putc(&b, ',');
            buf_puts(&b, args[i]);
        }
        rescan_buf(&b);
        return 1;
    }
    if (bi == 21) {         /* translit */
        if (nargs < 2)
            return 1;
        expand_arg(args, 0);
        expand_arg(args, 1);
        if (nargs >= 3)
            expand_arg(args, 2);
        buf_init(&fb);
        buf_init(&tb);
        expand_range(args[1], &fb);
        if (nargs >= 3)
            expand_range(args[2], &tb);
        sl = fb.len;
        pl = tb.len;
        for (i = 0; args[0][i]; i++) {
            found = -1;
            for (j = 0; j < sl; j++) {
                if (fb.p[j] == args[0][i]) {
                    found = j;
                    break;
                }
            }
            if (found < 0)
                buf_putc(&b, args[0][i] & 255);
            else if (found < pl)
                buf_putc(&b, tb.p[found] & 255);
            /* else: deleted (replacement
             * shorter than the source set) */
        }
        buf_free(&fb);
        buf_free(&tb);
        rescan_buf(&b);
        return 1;
    }



    if (bi == 22) {         /* errprint */
        /* Diagnostic channel (the console,
         * like m4_error but verbatim: no
         * prefix, no newline added).  Under
         * redirection this lands in the
         * data, as all diagnostics here do. */
        if (nargs >= 1) {
            expand_arg(args, 0);
            con_s(args[0]);
        }
        return 1;
    }
    if (bi == 23) {         /* m4exit */
        v = 0;
        if (nargs >= 1 && args[0][0]) {
            v = arg_long(args, 0, &ok);
            if (!ok) {
                m4_error("number");
                v = 1;
            }
        }
        m4_exit_code = (int)v;
        m4_exit_flag = 1;
        return 1;
    }


    return 0;
}
