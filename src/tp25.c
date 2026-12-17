#include "tperl.h"
Val *builtin3_a(char *name, int ctx)
{
    Val *args[MAXARG];
    int n, i;
    if (scmp(name, "scalar") == 0) {
        Val *v;
        skip();
        if (*p == '(') {
            p++;
            v = eval_assign(0);
            expect_ch(')');
        } else v = eval_assign(0);
        if (list_flag) v = list_to_scalar();
        return v;
    }
    if (scmp(name, "defined") == 0) {
        Val *v;
        skip();
        if (*p == '(') {
            p++;
            skip();
            if (*p == ')') { p++; v = 0; }
            else {
                v = eval_assign(0);
                expect_ch(')');
            }
        } else if (*p == ';' || *p == '}' ||
                   *p == ')') {
            v = vinc(sym_get("_")->sv);
        } else v = eval_bin(6, 0);
        if (list_flag) v = list_to_scalar();
        i = v != 0;
        vdec(v);
        return i ? vnum(1) : vstr("");
    }
    if (scmp(name, "undef") == 0) {
        skip();
        if (*p == '(') {
            Val *v;
            p++;
            skip();
            if (*p != ')') {
                v = eval_assign(0);
                vdec(v);
                if (lv_kind != LV_NONE)
                    lv_set(0);
            }
            expect_ch(')');
        }
        return 0;
    }
    if (scmp(name, "ref") == 0) {
        Val *v;
        n = parse_args(args, MAXARG);
        v = n > 0 ? args[0] : sym_get("_")->sv;
        if (!v || !(v->flg & 30)) {
            free_args(args, n);
            return vstr("");
        }
        {
            Val *r = vstr(v->flg & 16 ? "Regexp" :
                          v->flg & 2 ? "ARRAY" :
                          v->flg & 4 ? "HASH" :
                          "SCALAR");
            free_args(args, n);
            return r;
        }
    }
    if (scmp(name, "wantarray") == 0) {
        skip();
        if (*p == '(') {
            p++;
            expect_ch(')');
        }
        return want_list ? vnum(1) : vstr("");
    }
    if (scmp(name, "substr") == 0) {
        Val *s;
        long off, len;
        n = parse_args(args, MAXARG);
        s = n > 0 ? args[0] : 0;
        off = n > 1 && args[1] ? args[1]->num : 0;
        if (!s) { free_args(args, n); return vstr(""); }
        if (off < 0) off += s->len;
        if (off < 0) off = 0;
        if (off > s->len) off = s->len;
        if (n > 2 && args[2]) {
            len = args[2]->num;
            if (len < 0) len = s->len - off + len;
        } else len = s->len - off;
        if (len < 0) len = 0;
        if (off + len > s->len)
            len = s->len - off;
        {
            Val *r = vnew(s->s + off, (int)len);
            free_args(args, n);
            return r;
        }
    }
    if (scmp(name, "index") == 0 ||
        scmp(name, "rindex") == 0) {
        int rev = name[0] == 'r';
        Val *s, *sub;
        long pos;
        int found = -1, j, k;
        n = parse_args(args, MAXARG);
        s = n > 0 ? args[0] : 0;
        sub = n > 1 ? args[1] : 0;
        pos = n > 2 && args[2] ? args[2]->num :
              rev ? 0x7fffffffL : 0;
        if (s && sub) {
            for (j = 0; j + sub->len <= s->len;
                 j++) {
                if (!rev && j < pos) continue;
                if (rev && j > pos) break;
                for (k = 0; k < sub->len; k++)
                    if (s->s[j+k] != sub->s[k])
                        break;
                if (k == sub->len) {
                    found = j;
                    if (!rev) break;
                }
            }
            if (sub->len == 0)
                found = rev ?
                    (pos < s->len ? (int)pos :
                     s->len) :
                    (pos > s->len ? s->len :
                     (int)pos);
        }
        free_args(args, n);
        return vnum(found);
    }
    if (scmp(name, "length") == 0 ||
        scmp(name, "uc") == 0 ||
        scmp(name, "lc") == 0 ||
        scmp(name, "ucfirst") == 0 ||
        scmp(name, "lcfirst") == 0 ||
        scmp(name, "quotemeta") == 0) {
        Val *v;
        n = parse_args(args, MAXARG);
        v = n > 0 ? args[0] : sym_get("_")->sv;
        if (name[0] == 'l' && name[1] == 'e') {
            long r = v ? v->len : 0;
            free_args(args, n);
            return vnum(r);
        }
        {
            SBuf b;
            Val *r;
            sb_init(&b);
            if (v) {
                for (i = 0; i < v->len; i++) {
                    int c = (unsigned char)v->s[i];
                    if (scmp(name, "uc") == 0)
                        c = toupper_(c);
                    else if (scmp(name, "lc") == 0)
                        c = tolower_(c);
                    else if (i == 0 &&
                             scmp(name,
                                  "ucfirst") == 0)
                        c = toupper_(c);
                    else if (i == 0 &&
                             scmp(name,
                                  "lcfirst") == 0)
                        c = tolower_(c);
                    else if (name[0] == 'q' &&
                             !isalnum_(c))
                        sb_ch(&b, '\\');
                    sb_ch(&b, c);
                }
            }
            r = sb_val(&b);
            free_args(args, n);
            return r;
        }
    }
    if (scmp(name, "int") == 0 ||
        scmp(name, "abs") == 0 ||
        scmp(name, "sqrt") == 0) {
        Val *v;
        n = parse_args(args, MAXARG);
        v = n > 0 ? args[0] : sym_get("_")->sv;
        if (name[0] == 'i') {
            long r = v ? (v->flg & 1 ?
                          v->num / 1000 : v->num) : 0;
            free_args(args, n);
            return vnum(r);
        }
        if (name[0] == 'a') {
            Val *r;
            if (v && (v->flg & 1))
                r = vmilli(v->num < 0 ? -v->num : v->num);
            else
                r = vnum(v && v->num < 0 ? -v->num : v ? v->num : 0);
            free_args(args, n);
            return r;
        }
        /* sqrt via integer sqrt on milli*1000 */
        {
            long m = v ? v_milli(v) : 0;
            long x, y;
            if (m <= 0) {
                free_args(args, n);
                return vnum(0);
            }
            x = m * 1000;
            y = x;
            /* Newton */
            {
                long g = y / 2 + 1;
                int it;
                for (it = 0; it < 40; it++) {
                    long ng = (g + y / g) / 2;
                    if (ng >= g) break;
                    g = ng;
                }
                free_args(args, n);
                return vmilli(g);
            }
        }
    }
    if (scmp(name, "rand") == 0 ||
        scmp(name, "srand") == 0) {
        n = parse_args(args, MAXARG);
        if (name[0] == 's') {
            rng_state = n > 0 && args[0] ?
                (unsigned long)args[0]->num :
                12345UL;
            free_args(args, n);
            return vnum(1);
        }
        {
            long max = n > 0 && args[0] ?
                args[0]->num : 1;
            long r;
            rng_state = rng_state * 1103515245UL +
                        12345UL;
            r = (long)((rng_state >> 16) &
                       0x7fff);
            free_args(args, n);
            if (max <= 0) max = 1;
            return vmilli((r * max * 1000) / 32768L);
        }
    }
    if (scmp(name, "chr") == 0 ||
        scmp(name, "ord") == 0 ||
        scmp(name, "hex") == 0 ||
        scmp(name, "oct") == 0) {
        Val *v;
        n = parse_args(args, MAXARG);
        v = n > 0 ? args[0] : sym_get("_")->sv;
        if (name[0] == 'c') {
            char t[2];
            t[0] = v ? (char)v->num : 0;
            t[1] = 0;
            free_args(args, n);
            return vnew(t, 1);
        }
        if (name[0] == 'o' && name[1] == 'r') {
            long r = v && v->len ?
                (unsigned char)v->s[0] : 0;
            free_args(args, n);
            return vnum(r);
        }
        {
            long r = 0;
            int base = name[0] == 'h' ? 16 : 8;
            char *s = v ? v->s : "0";
            if (s[0] == '0' &&
                (s[1] == 'x' || s[1] == 'X'))
                s += 2;
            while (*s) {
                int d;
                if (isdig(*s)) d = *s - '0';
                else if (*s >= 'a' && *s <= 'f')
                    d = *s - 'a' + 10;
                else if (*s >= 'A' && *s <= 'F')
                    d = *s - 'A' + 10;
                else break;
                if (d >= base) break;
                r = r * base + d;
                s++;
            }
            free_args(args, n);
            return vnum(r);
        }
    }
    return 0;
}

