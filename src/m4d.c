/* m4d.c - M4 builtin macros, first half:
 * define family, ifdef/ifelse, include, dnl,
 * divert/undivert, changequote/changecom.
 * Builtins are dispatched by index into the
 * name table below (is_builtin returns index+1)
 * instead of string compares at every branch:
 * the image must stay below the 0x9000 CFIO
 * pool seat.  Split from m4.c for CC's per-file
 * relocation cap; see src/m4.h.
 * NOTE: no adjacent-literal concatenation, and
 * locals only at function top (CC quirks). */
#include "m4.h"

/* Index order is the dispatch contract with
 * builtin()/builtin2() (m4e.c):
 * 0 define 1 pushdef 2 undefine 3 popdef
 * 4 ifdef 5 ifelse 6 include 7 sinclude 8 dnl
 * 9 divert 10 undivert 11 changequote
 * 12 changecom 13 eval 14 incr 15 decr 16 len
 * 17 substr 18 index 19 shift 20 translit
 * 21 errprint 22 m4exit
 * (19..22 landed B32, 2026-12-28; format,
 * regexp, syscmd, defn, indir and
 * __file__/__line__ stay out for image
 * size: see docs/programs/m4.md) */
static char *bi_names = "define\0pushdef\0undefine\0popdef\0ifdef\0ifelse\0include\0sinclude\0dnl\0divert\0undivert\0changequote\0changecom\0eval\0incr\0decr\0len\0substr\0index\0shift\0translit\0errprint\0m4exit\0";

int is_builtin(char *name)
{
    char *p;
    int i;
    p = bi_names;
    i = 1;
    while (*p) {
        if (m4_seq(p, name))
            return i;
        p += m4_slen(p) + 1;
        i++;
    }
    return 0;
}

/* Builtins that act without parentheses:
 * dnl, divert, undivert, changequote,
 * changecom (indices 8..12, +1 here). */
int bare_builtin(int bi)
{
    return bi >= 9 && bi <= 13;
}

void set_delim(char *dst, char *src)
{
    int i;
    for (i = 0; i < 8 && src[i]; i++)
        dst[i] = src[i];
    dst[i] = 0;
}

/* Result text of a builtin is rescanned. */
void rescan_buf(struct Buf *b)
{
    if (b->p) {
        process_string(b->p);
        free(b->p);
    }
    buf_init(b);
}

/* Expand args[i] and parse it as a number. */
long arg_long(char **args, int i, int *ok)
{
    expand_arg(args, i);
    return m4_atol(args[i], ok);
}

/* Rescan a selected ifdef/ifelse branch: one
 * quote level is removed first, then the text
 * is processed (so a quoted eval(...) in the
 * branch still runs, matching GNU m4 where
 * collection strips the quotes and the selected
 * argument is rescanned). */
void rescan_arg(char *arg)
{
    int start;
    int len;
    strip_bounds(arg, &start, &len);
    process_string_n(arg + start, len);
}

void builtin(int bi, char **args, int nargs,
             int has_paren, struct Src *src)
{
    int i;
    int ok;
    long v;
    char *t;
    char *dopen;
    char *dclose;
    if (bi == 9) {          /* dnl */
        i = src_getc(src);
        while (i >= 0 && i != '\n')
            i = src_getc(src);
        return;
    }
    if (bi <= 2) {          /* define/pushdef */
        if (nargs < 1) {
            m4_error("name");
            return;
        }
        t = strip_quotes(args[0]);
        if (t == 0) {
            heap_fail();
            return;
        }
        if (!valid_name(t)) {
            m4_error("name");
            free(t);
            return;
        }
        if (nargs >= 2)
            expand_arg(args, 1);
        if (!mac_define(t,
                        nargs >= 2 ? args[1] : "",
                        bi == 2, nargs >= 2))
            heap_fail();
        if (nargs >= 2)
            args[1] = 0;    /* stolen */
        free(t);
        return;
    }
    if (bi <= 4) {          /* undefine/popdef */
        for (i = 0; i < nargs; i++) {
            t = strip_quotes(args[i]);
            if (t == 0) {
                heap_fail();
                continue;
            }
            mac_remove(t, bi == 3);
            free(t);
        }
        return;
    }
    if (bi == 5) {          /* ifdef */
        if (nargs < 1)
            return;
        t = strip_quotes(args[0]);
        if (t == 0) {
            heap_fail();
            return;
        }
        i = mac_find(t) != 0;
        free(t);
        if (i) {
            if (nargs >= 2)
                rescan_arg(args[1]);
        } else if (nargs >= 3)
            rescan_arg(args[2]);
        return;
    }
    if (bi == 6) {          /* ifelse */
        i = 0;
        while (i + 2 < nargs) {
            expand_arg(args, i);
            expand_arg(args, i + 1);
            if (m4_seq(args[i], args[i + 1])) {
                rescan_arg(args[i + 2]);
                return;
            }
            i += 3;
        }
        if (i < nargs)
            rescan_arg(args[i]);
        return;
    }
    if (bi <= 8) {          /* include/sinclude */
        if (nargs >= 1) {
            expand_arg(args, 0);
            do_include(args[0], bi == 8);
        }
        return;
    }
    if (bi == 10) {         /* divert */
        if (!has_paren || nargs < 1 ||
            args[0][0] == 0) {
            cur_divert = 0;
            return;
        }
        v = arg_long(args, 0, &ok);
        if (!ok || v < -1 || v >= DIVN)
            m4_error("divert");
        else
            cur_divert = (int)v;
        return;
    }
    if (bi == 11) {         /* undivert */
        if (!has_paren || nargs < 1 ||
            args[0][0] == 0) {
            for (i = 1; i < DIVN; i++) {
                if (divbuf[i].p &&
                    i != cur_divert) {
                    out_n(divbuf[i].p,
                          divbuf[i].len);
                    buf_free(&divbuf[i]);
                }
            }
            return;
        }
        for (i = 0; i < nargs; i++) {
            v = arg_long(args, i, &ok);
            if (!ok || v < 1 || v >= DIVN) {
                m4_error("divert");
                continue;
            }
            if ((int)v == cur_divert)
                continue;   /* into itself: keep */
            if (divbuf[v].p) {
                out_n(divbuf[v].p,
                      divbuf[v].len);
                buf_free(&divbuf[v]);
            }
        }
        return;
    }
    if (bi <= 13) {     /* changequote/changecom */
        dopen = bi == 12 ? qopen : copen;
        dclose = bi == 12 ? qclose : cclose;
        if (!has_paren || nargs < 1) {
            set_delim(dopen,
                      bi == 12 ? "`" : "#");
            set_delim(dclose,
                      bi == 12 ? "'" : "\n");
            return;
        }
        expand_arg(args, 0);
        set_delim(dopen, args[0]);
        if (nargs >= 2) {
            expand_arg(args, 1);
            set_delim(dclose, args[1]);
        } else
            set_delim(dclose,
                      bi == 12 ? "" : "\n");
        return;
    }
    builtin2(bi, args, nargs, src);
}
