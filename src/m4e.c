/* m4e.c - M4 builtins, second half: eval,
 * incr/decr, len, substr, index.  Dispatched by index (see m4d.c).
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

/* Returns 1 when the builtin was handled. */
int builtin2(int bi, char **args, int nargs)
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
    buf_init(&b);
    if (bi == 14) {         /* eval */
        if (nargs < 1)
            return 1;
        expand_arg(args, 0);
        v = m4_eval(args[0], &ok);
        if (!ok) {
            m4_error("bad eval");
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
            m4_error("bad number");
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
    return 0;
}
