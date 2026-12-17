#include "tperl.h"
Val *builtin2_c(char *name, int ctx)
{
    Val *args[MAXARG];
    int n, i;
    if (scmp(name, "split") == 0) {
        Val *pat = 0, *str = 0;
        long limit = 0;
        Val *out[MAXARG];
        int no = 0;
        skip();
        if (*p == '(') p++;
        skip();
        if (*p == '/') {
            /* pattern literal: capture raw */
            int len;
            char *raw;
            p++;
            raw = read_delimited('/', &len);
            /* flags */
            {
                int icase = 0;
                while (*p && isalpha_(*p)) {
                    if (*p == 'i') icase = 1;
                    p++;
                }
                interp_mode = 1;
                pat = interp(raw, len);
                interp_mode = 0;
                hfree(raw);
                /* stash icase in pat flg? use
                 * global via cap: encode by
                 * prefixing (?i) handled in
                 * regex compile?  Not supported;
                 * ignore icase for split. */
                (void)icase;
            }
        } else if (*p != ')' && *p != ';') {
            pat = eval_assign(0);
        }
        skip();
        if (*p == ',') {
            p++;
            str = eval_assign(0);
            skip();
            if (*p == ',') {
                Val *lv;
                p++;
                lv = eval_assign(0);
                limit = lv ? lv->num : 0;
                vdec(lv);
            }
        }
        skip();
        if (*p == ')') p++;
        if (!str) str = vinc(sym_get("_")->sv);
        if (!pat) pat = vstr(" ");
        if (!str) str = vstr("");
        if (scmp(pat->s, " ") == 0) {
            /* awk-like whitespace split */
            int j = 0;
            while (j < str->len && no < MAXARG) {
                int st;
                while (j < str->len &&
                       (str->s[j] == ' ' ||
                        str->s[j] == '\t' ||
                        str->s[j] == '\n'))
                    j++;
                if (j >= str->len) break;
                st = j;
                while (j < str->len &&
                       str->s[j] != ' ' &&
                       str->s[j] != '\t' &&
                       str->s[j] != '\n')
                    j++;
                out[no++] = vnew(str->s + st,
                                 j - st);
                if (limit > 0 && no == limit - 1) {
                    while (j < str->len &&
                           (str->s[j] == ' ' ||
                            str->s[j] == '\t'))
                        j++;
                    if (j < str->len)
                        out[no++] = vnew(
                            str->s + j,
                            str->len - j);
                    break;
                }
            }
        } else if (pat->len == 0) {
            int j;
            for (j = 0; j < str->len &&
                 no < MAXARG; j++)
                out[no++] = vnew(str->s + j, 1);
        } else {
            int from = 0;
            for (;;) {
                if (limit > 0 &&
                    no == limit - 1) {
                    out[no++] = vnew(str->s + from,
                        str->len - from);
                    break;
                }
                if (!regex_match(pat->s, str->s,
                                 str->len, from,
                                 0)) {
                    out[no++] = vnew(str->s + from,
                        str->len - from);
                    break;
                }
                out[no++] = vnew(str->s + from,
                                 cap_s[0] - from);
                /* capture groups included */
                for (i = 1; i <= cap_n &&
                     no < MAXARG; i++)
                    out[no++] = cap_val(i);
                from = cap_e[0];
                if (cap_e[0] == cap_s[0]) {
                    if (from < str->len &&
                        no < MAXARG)
                        out[no++] = vnew(
                            str->s + from, 1);
                    from++;
                }
                if (from > str->len) break;
                if (no >= MAXARG) break;
            }
            /* strip trailing empty fields */
            if (limit == 0) {
                while (no > 0 &&
                       out[no-1] &&
                       out[no-1]->len == 0) {
                    vdec(out[--no]);
                }
            }
        }
        vdec(pat);
        vdec(str);
        if (ctx) { set_list(out, no); return 0; }
        for (i = 0; i < no; i++) vdec(out[i]);
        return vnum(no);
    }
    if (scmp(name, "join") == 0) {
        SBuf b;
        n = parse_args(args, MAXARG);
        sb_init(&b);
        for (i = 1; i < n; i++) {
            if (i > 1 && args[0])
                sb_addn(&b, args[0]->s,
                        args[0]->len);
            if (args[i])
                sb_addn(&b, args[i]->s,
                        args[i]->len);
        }
        free_args(args, n);
        return sb_val(&b);
    }
    if (scmp(name, "reverse") == 0) {
        n = parse_args(args, MAXARG);
        if (ctx) {
            Val *out[MAXARG];
            for (i = 0; i < n; i++)
                out[i] = args[n - 1 - i];
            set_list(out, n);
            return 0;
        }
        {
            SBuf b;
            Val *r;
            sb_init(&b);
            for (i = n - 1; i >= 0; i--)
                if (args[i])
                    sb_addn(&b, args[i]->s,
                            args[i]->len);
            /* reverse chars of concatenation */
            {
                int j, m = b.n;
                for (j = 0; j < m / 2; j++) {
                    char t = b.s[j];
                    b.s[j] = b.s[m-1-j];
                    b.s[m-1-j] = t;
                }
            }
            r = sb_val(&b);
            free_args(args, n);
            return r;
        }
    }
    return 0;
}

