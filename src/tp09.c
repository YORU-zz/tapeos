#include "tperl.h"
Val *eval_primary(int ctx)
{
    int c;
    skip();
    c = (unsigned char)*p;
    lv_clear();
    list_flag = 0;
    if (isdig(c) || (c == '.' && isdig(p[1]))) {
        char buf[32];
        int n = 0;
        if (c == '0' && (p[1] == 'x' || p[1] == 'X')) {
            long v = 0;
            p += 2;
            while (isdig(*p) ||
                   (*p >= 'a' && *p <= 'f') ||
                   (*p >= 'A' && *p <= 'F')) {
                int d = isdig(*p) ? *p - '0' :
                    tolower_(*p) - 'a' + 10;
                v = v * 16 + d;
                p++;
            }
            return vnum(v);
        }
        while (isdig(*p) || *p == '.' ||
               *p == 'e' || *p == 'E' ||
               ((*p == '-' || *p == '+') &&
                (p[-1] == 'e' || p[-1] == 'E')) ||
               *p == '_') {
            if (*p != '_' && n < 31) buf[n++] = *p;
            p++;
            if (buf[n-1] == '.' && *p == '.') {
                /* range: back up */
                p--;
                n--;
                break;
            }
        }
        buf[n] = 0;
        return vstr(buf);
    }
    if (c == '\'') {
        int len;
        char *s;
        p++;
        s = read_delimited('\'', &len);
        {
            Val *v = single_quote_val(s, len);
            hfree(s);
            return v;
        }
    }
    if (c == '"') {
        int len;
        char *s;
        p++;
        s = read_delimited('"', &len);
        {
            Val *v = interp(s, len);
            hfree(s);
            return v;
        }
    }
    if (c == '`') {
        int len;
        char *s;
        p++;
        s = read_delimited('`', &len);
        hfree(s);
        die_msg("Backticks not supported");
        return 0;
    }
    if (c == '$' || c == '@' || c == '%') {
        p++;
        return eval_var(c, ctx);
    }
    if (c == '(') {
        Val *vals[MAXARG];
        int n, i;
        LvEnt save_lv[16];
        int save_nlv = 0, all_lv = 1;
        p++;
        skip();
        if (*p == ')') {
            p++;
            if (ctx) { set_list(vals, 0); return 0; }
            lv_kind = LV_LIST;
            lv_nlist = 0;
            return 0;
        }
        n = 0;
        for (;;) {
            Val *v;
            list_flag = 0;
            v = eval_assign(1);
            if (lv_kind == LV_NONE ||
                lv_kind == LV_LIST ||
                lv_kind == LV_ARRAY ||
                lv_kind == LV_HASH)
                all_lv = 0;
            else if (save_nlv < 16) {
                save_lv[save_nlv].kind = lv_kind;
                save_lv[save_nlv].sym = lv_sym;
                save_lv[save_nlv].arr = lv_arr;
                save_lv[save_nlv].hash = lv_hash;
                save_lv[save_nlv].idx = lv_idx;
                save_lv[save_nlv].key = lv_key;
                save_nlv++;
            }
            if (list_flag) {
                for (i = 0; i < list_n &&
                     n < MAXARG; i++)
                    vals[n++] = list_res[i];
                list_flag = 0;
            } else if (n < MAXARG) {
                vals[n++] = v;
            } else vdec(v);
            skip();
            if (*p == ',') {
                p++;
                skip();
                if (*p == ')') break;
                continue;
            }
            if (p[0] == '=' && p[1] == '>') {
                p += 2;
                continue;
            }
            break;
        }
        expect_ch(')');
        if (all_lv && save_nlv == n) {
            lv_kind = LV_LIST;
            lv_nlist = save_nlv;
            for (i = 0; i < save_nlv; i++)
                lv_copy(&lv_list[i], &save_lv[i]);
        }
        if (ctx) { set_list(vals, n); return 0; }
        {
            Val *last = n ? vals[n-1] : 0;
            for (i = 0; i < n - 1; i++) vdec(vals[i]);
            return last;
        }
    }
    if (c == '[') {
        /* anonymous array ref */
        Val *vals[MAXARG];
        int n, i;
        Arr *a = arr_new();
        p++;
        skip();
        if (*p != ']') {
            n = eval_list(vals, MAXARG);
            for (i = 0; i < n; i++) {
                arr_push(a, vals[i]);
                vdec(vals[i]);
            }
        }
        expect_ch(']');
        {
            Val *v = vref_arr(a);
            arr_dec(a);
            return v;
        }
    }
    if (c == '{') {
        /* anonymous hash ref (in expr position) */
        Val *vals[MAXARG];
        int n, i;
        Hash *h = hash_new();
        p++;
        skip();
        if (*p != '}') {
            n = eval_list(vals, MAXARG);
            for (i = 0; i + 1 < n; i += 2)
                hash_set(h, vals[i], vals[i+1]);
            for (i = 0; i < n; i++) vdec(vals[i]);
        }
        expect_ch('}');
        {
            Val *v = vref_hash(h);
            hash_dec(h);
            return v;
        }
    }
    if (c == '<') {
        /* readline <FH> / <> / <STDIN> */
        char name[24];
        int i = 0;
        p++;
        skip();
        if (*p == '>') {
            p++;
            if (ctx) {
                Val *out[MAXARG];
                int n = 0;
                Val *v;
                while ((v = diamond_readline()) &&
                       n < MAXARG)
                    out[n++] = v;
                set_list(out, n);
                return 0;
            }
            return diamond_readline();
        }
        if (*p == '$') {
            Val *r;
            p++;
            r = eval_var('$', 0);
            i = r ? (int)r->num : 0;
            if (r && r->s[0] == 1) i = r->s[1];
            vdec(r);
        } else {
            read_ident(name, 24);
            i = fh_by_name(name);
        }
        expect_ch('>');
        if (ctx) {
            Val *out[MAXARG];
            int n = 0;
            Val *v;
            while ((v = fh_readline(i)) &&
                   n < MAXARG)
                out[n++] = v;
            set_list(out, n);
            return 0;
        }
        return fh_readline(i);
    }
    if (c == '/') {
        /* /re/ match against $_ */
        Sym *us = sym_get("_");
        return regex_op(vinc(us->sv), 0, ctx);
    }
    if (isalpha_(c)) {
        char name[32];
        read_ident(name, 32);
        /* q/qq/qw/qr/m/s/tr operators */
        if ((scmp(name, "q") == 0 ||
             scmp(name, "qq") == 0 ||
             scmp(name, "qw") == 0 ||
             scmp(name, "qr") == 0) &&
            *p && !isalnum_(*p) && *p != ' ') {
            int close = close_delim(
                (unsigned char)*p);
            int len;
            char *s;
            p++;
            s = read_delimited(close, &len);
            if (name[1] == 'w') {
                Val *out[MAXARG];
                int n = 0, i = 0;
                while (i < len && n < MAXARG) {
                    int st;
                    while (i < len &&
                           (s[i] == ' ' ||
                            s[i] == '\t' ||
                            s[i] == '\n'))
                        i++;
                    if (i >= len) break;
                    st = i;
                    while (i < len &&
                           s[i] != ' ' &&
                           s[i] != '\t' &&
                           s[i] != '\n')
                        i++;
                    out[n++] = vnew(s + st, i - st);
                }
                hfree(s);
                if (ctx) { set_list(out, n); return 0; }
                {
                    int j;
                    for (j = 0; j < n; j++)
                        vdec(out[j]);
                    return vnum(n);
                }
            }
            if (name[1] == 'r') {
                Val *v;
                int ic = 0;
                while (*p && isalpha_(*p)) {
                    if (*p == 'i') ic = 1;
                    p++;
                }
                interp_mode = 1;
                v = interp(s, len);
                interp_mode = 0;
                hfree(s);
                v->flg |= 16;
                v->num = ic;
                return v;
            }
            if (name[1] == 'q') {
                Val *v = interp(s, len);
                hfree(s);
                return v;
            }
            {
                Val *v = single_quote_val(s, len);
                hfree(s);
                return v;
            }
        }
        if ((scmp(name, "m") == 0 ||
             scmp(name, "s") == 0 ||
             scmp(name, "tr") == 0 ||
             scmp(name, "y") == 0) &&
            *p && !isalnum_(*p) && *p != ' ' &&
            *p != '(' && *p != '=') {
            Sym *us = sym_get("_");
            p--; /* regex_op expects at m/s/tr */
            return regex_op(vinc(us->sv), 0, ctx);
        }
        if (is_keyword(name)) {
            die_msg("Syntax error: unexpected keyword");
            return 0;
        }
        return builtin(name, ctx);
    }
    die_msg("Syntax error: unexpected character");
    if (*p) p++;
    return 0;
}

