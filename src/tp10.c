#include "tperl.h"
int tp_rx_strip_x(char *pat, int len,
                  int xmode);
Val *regex_op(Val *lhs, int negate, int ctx)
{
    int kind = 'm';     /* m s t */
    int close, len, icase = 0, global = 0;
    int eflag = 0;
    int xflag = 0;
    int tr_del = 0, tr_sq = 0, tr_comp = 0;
    char *pat_raw, *repl_raw = 0;
    int repl_len = 0;
    Val *patv;
    LvEnt save_lv;
    int save_kind = lv_kind;
    save_lv.kind = lv_kind;
    save_lv.sym = lv_sym;
    save_lv.arr = lv_arr;
    save_lv.hash = lv_hash;
    save_lv.idx = lv_idx;
    save_lv.key = lv_key;
    skip();
    if (*p == 'm' && !isalnum_(p[1])) {
        p++;
    } else if (*p == 's' && !isalnum_(p[1])) {
        kind = 's';
        p++;
    } else if ((p[0] == 't' && p[1] == 'r') ||
               *p == 'y') {
        kind = 't';
        p += (*p == 'y') ? 1 : 2;
    }
    close = close_delim((unsigned char)*p);
    p++;
    pat_raw = read_delimited(close, &len);
    if (kind == 's' || kind == 't') {
        int close2;
        if (close == ')' || close == ']' ||
            close == '}' || close == '>') {
            /* s{pat}{repl} form */
            close2 = close_delim(
                (unsigned char)*p);
            p++;
            repl_raw = read_delimited(close2,
                                      &repl_len);
        } else {
            repl_raw = read_delimited(close,
                                      &repl_len);
        }
    }
    while (*p && isalpha_(*p)) {
        if (*p == 'i') icase = 1;
        else if (*p == 'g') global = 1;
        else if (*p == 'e') eflag = 1;
        else if (*p == 'd') tr_del = 1;
        else if (*p == 's' && kind == 't')
            tr_sq = 1;
        else if (*p == 'c') tr_comp = 1;
        else if (*p == 'x' && kind != 't')
            xflag = 1;
        /* m s o flags accepted, ignored;
         * x strips whitespace (B37) */
        p++;
    }
    if (!lhs) lhs = vstr("");
    if (kind == 't') {
        /* transliteration */
        char from[256], to[256];
        int nf = 0, nt = 0, i, count = 0;
        /* expand ranges */
        {
            int j;
            for (j = 0; j < len && nf < 255; j++) {
                if (pat_raw[j] == '\\' &&
                    j + 1 < len) {
                    from[nf++] =
                        rx_escape_char(pat_raw[++j]);
                } else if (pat_raw[j] == '-' &&
                           nf > 0 && j + 1 < len) {
                    int hi = (unsigned char)
                        pat_raw[++j];
                    int lo = (unsigned char)
                        from[nf-1];
                    int k;
                    for (k = lo + 1; k <= hi &&
                         nf < 255; k++)
                        from[nf++] = k;
                } else from[nf++] = pat_raw[j];
            }
            for (j = 0; j < repl_len && nt < 255;
                 j++) {
                if (repl_raw[j] == '\\' &&
                    j + 1 < repl_len) {
                    to[nt++] = rx_escape_char(
                        repl_raw[++j]);
                } else if (repl_raw[j] == '-' &&
                           nt > 0 &&
                           j + 1 < repl_len) {
                    int hi = (unsigned char)
                        repl_raw[++j];
                    int lo = (unsigned char)
                        to[nt-1];
                    int k;
                    for (k = lo + 1; k <= hi &&
                         nt < 255; k++)
                        to[nt++] = k;
                } else to[nt++] = repl_raw[j];
            }
        }
        {
            SBuf b;
            int last_out = -1;
            sb_init(&b);
            for (i = 0; i < lhs->len; i++) {
                int c = (unsigned char)lhs->s[i];
                int j, found = -1, out = -1;
                for (j = 0; j < nf; j++)
                    if ((unsigned char)from[j] == c)
                        { found = j; break; }
                if (tr_comp)
                    found = found < 0 ? 0 : -2;
                if (found >= 0) {
                    count++;
                    if (nt == 0) {
                    } else if (found < nt) {
                        out = (unsigned char)
                            to[found];
                    } else if (tr_del) {
                    } else {
                        out = (unsigned char)
                            to[nt-1];
                    }
                } else out = c;
                if (out >= 0) {
                    if (!(tr_sq && found >= 0 &&
                          out == last_out))
                        sb_ch(&b, out);
                    last_out = out;
                }
            }
            {
                Val *nv = sb_val(&b);
                lv_kind = save_kind;
                lv_sym = save_lv.sym;
                lv_arr = save_lv.arr;
                lv_hash = save_lv.hash;
                lv_idx = save_lv.idx;
                lv_key = save_lv.key;
                if (save_kind != LV_NONE)
                    lv_set(nv);
                vdec(nv);
            }
        }
        hfree(pat_raw);
        if (repl_raw) hfree(repl_raw);
        vdec(lhs);
        return vnum(count);
    }
    interp_mode = 1;
    patv = interp(pat_raw, len);
    interp_mode = 0;
    patv->len = tp_rx_strip_x(patv->s,
                           patv->len, xflag);
    hfree(pat_raw);
    if (kind == 'm') {
        if (global && ctx) {
            Val *out[MAXARG];
            int n = 0, from = 0;
            while (from <= lhs->len &&
                   n < MAXARG) {
                int i;
                if (!regex_match(patv->s, lhs->s,
                                 lhs->len, from,
                                 icase))
                    break;
                if (cap_n > 0) {
                    for (i = 1; i <= cap_n &&
                         n < MAXARG; i++)
                        out[n++] = cap_val(i);
                } else {
                    out[n++] = cap_val(0);
                }
                from = cap_e[0];
                if (cap_e[0] == cap_s[0]) from++;
            }
            vdec(patv);
            vdec(lhs);
            set_list(out, n);
            return 0;
        }
        {
            int from = 0;
            int m;
            if (global && !ctx) {
                if (g_pos_lhs != lhs) {
                    vdec(g_pos_lhs);
                    g_pos_lhs = vinc(lhs);
                    g_pos = 0;
                }
                from = g_pos;
            }
            m = regex_match(patv->s, lhs->s,
                            lhs->len, from, icase);
            if (global && !ctx) {
                if (m) {
                    g_pos = cap_e[0];
                    if (cap_e[0] == cap_s[0])
                        g_pos++;
                } else {
                    vdec(g_pos_lhs);
                    g_pos_lhs = 0;
                    g_pos = 0;
                }
            }
            vdec(patv);
            if (ctx && m && !negate) {
                Val *out[MAXARG];
                int n = 0, i;
                if (cap_n > 0) {
                    for (i = 1; i <= cap_n; i++)
                        out[n++] = cap_val(i);
                } else out[n++] = vnum(1);
                vdec(lhs);
                set_list(out, n);
                return 0;
            }
            vdec(lhs);
            if (negate) m = !m;
            return m ? vnum(1) : vstr("");
        }
    }
    /* substitution */
    {
        SBuf b;
        int from = 0, count = 0;
        sb_init(&b);
        for (;;) {
            int ms, me;
            if (!regex_match(patv->s, lhs->s,
                             lhs->len, from,
                             icase))
                break;
            ms = cap_s[0];
            me = cap_e[0];
            sb_addn(&b, lhs->s + from, ms - from);
            if (eflag) {
                /* s///e: evaluate replacement
                 * as code */
                char *save_p = p;
                char *code = halloc(repl_len + 1);
                Val *rv;
                int j;
                for (j = 0; j < repl_len; j++)
                    code[j] = repl_raw[j];
                code[repl_len] = 0;
                p = code;
                rv = eval_assign(0);
                if (rv) sb_addn(&b, rv->s, rv->len);
                vdec(rv);
                p = save_p;
                hfree(code);
            } else {
                Val *rv;
                interp_mode = 2;
                rv = interp(repl_raw, repl_len);
                interp_mode = 0;
                sb_addn(&b, rv->s, rv->len);
                vdec(rv);
            }
            count++;
            from = me;
            if (!global) break;
            if (me == ms) {
                if (from < lhs->len) {
                    sb_ch(&b, (unsigned char)
                          lhs->s[from]);
                    from++;
                } else break;
            }
            if (from > lhs->len) break;
        }
        sb_addn(&b, lhs->s + from, lhs->len - from);
        {
            Val *nv = sb_val(&b);
            lv_kind = save_kind;
            lv_sym = save_lv.sym;
            lv_arr = save_lv.arr;
            lv_hash = save_lv.hash;
            lv_idx = save_lv.idx;
            lv_key = save_lv.key;
            if (save_kind != LV_NONE)
                lv_set(nv);
            vdec(nv);
        }
        vdec(patv);
        if (repl_raw) hfree(repl_raw);
        vdec(lhs);
        return vnum(count);
    }
}

