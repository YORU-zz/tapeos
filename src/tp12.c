#include "tperl.h"
Val *eval_unary(int ctx)
{
    int c;
    skip();
    c = (unsigned char)*p;
    if (c == '!' && p[1] != '=' && p[1] != '~') {
        Val *v;
        p++;
        v = eval_unary(0);
        if (list_flag) v = list_to_scalar();
        {
            int t = vtrue(v);
            vdec(v);
            return t ? vstr("") : vnum(1);
        }
    }
    if (c == '-' && p[1] != '-' && p[1] != '>' &&
        !isalpha_(p[1])) {
        Val *v;
        p++;
        v = eval_unary(0);
        if (list_flag) v = list_to_scalar();
        if (v && (v->flg & 1)) {
            long m = -v->num;
            vdec(v);
            return vmilli(m);
        }
        {
            long n = v ? -v->num : 0;
            /* -"abc" is "-abc" in Perl; ignore */
            vdec(v);
            return vnum(n);
        }
    }
    if (c == '+' && p[1] != '+') {
        p++;
        return eval_unary(ctx);
    }
    if (c == '~') {
        Val *v;
        long n;
        p++;
        v = eval_unary(0);
        if (list_flag) v = list_to_scalar();
        n = v ? v->num : 0;
        if (v && (v->flg & 1)) n /= 1000;
        vdec(v);
        return vnum(~n);
    }
    if ((c == '+' && p[1] == '+') ||
        (c == '-' && p[1] == '-')) {
        int delta = c == '+' ? 1 : -1;
        Val *old, *nv;
        p += 2;
        old = eval_unary(0);
        if (old && (old->flg & 1))
            nv = vmilli(old->num + delta * 1000);
        else if (old && old->len > 0 &&
                 delta > 0 &&
                 isalpha_((unsigned char)
                     old->s[0])) {
            /* magical string increment */
            SBuf b;
            int i, carry = 1;
            sb_init(&b);
            sb_addn(&b, old->s, old->len);
            for (i = b.n - 1; i >= 0 && carry; i--) {
                int ch = (unsigned char)b.s[i];
                if (ch >= 'a' && ch < 'z' ||
                    ch >= 'A' && ch < 'Z' ||
                    ch >= '0' && ch < '9') {
                    b.s[i] = ch + 1;
                    carry = 0;
                } else if (ch == 'z') b.s[i] = 'a';
                else if (ch == 'Z') b.s[i] = 'A';
                else if (ch == '9') b.s[i] = '0';
                else carry = 0;
            }
            if (carry) {
                /* prepend */
                SBuf b2;
                sb_init(&b2);
                sb_ch(&b2,
                    (old->s[0] >= 'A' &&
                     old->s[0] <= 'Z') ? 'A' :
                    isdig((unsigned char)
                        old->s[0]) ? '1' : 'a');
                sb_addn(&b2, b.s, b.n);
                hfree(b.s);
                nv = sb_val(&b2);
            } else nv = sb_val(&b);
        } else {
            nv = vnum((old ? old->num : 0) + delta);
        }
        lv_set(nv);
        vdec(old);
        return nv;
    }
    if (c == '\\') {
        /* reference */
        Val *v;
        p++;
        skip();
        if (*p == '@' || *p == '%' || *p == '$') {
            int sigil = *p++;
            v = eval_var(sigil, 0);
            vdec(v);
            if (sigil == '@' && lv_arr) {
                Val *r = vref_arr(lv_arr);
                return r;
            }
            if (sigil == '%' && lv_hash) {
                Val *r = vref_hash(lv_hash);
                return r;
            }
            if (sigil == '$') {
                Val *cur = lv_get();
                Val *r = val_alloc(40);
                scpy(r->s, "SCALAR(0x");
                fmt_long((long)cur, r->s + 9);
                scpy(r->s + slen(r->s), ")");
                r->len = slen(r->s);
                r->flg |= 8;
                r->num = (long)cur;
                return r;
            }
            return 0;
        }
        v = eval_unary(0);
        {
            Val *r = val_alloc(40);
            scpy(r->s, "SCALAR(0x");
            fmt_long((long)v, r->s + 9);
            scpy(r->s + slen(r->s), ")");
            r->len = slen(r->s);
            r->flg |= 8;
            r->num = (long)v;
            return r;
        }
    }
    if (c == '-' && isalpha_(p[1])) {
        /* file test -e -f -d -s -r -w -x -z */
        int test = p[1];
        Val *v;
        int fh, ok = 0;
        p += 2;
        v = eval_unary(0);
        if (list_flag) v = list_to_scalar();
        if (v && (test == 'e' || test == 'f' ||
                  test == 'r' || test == 's' ||
                  test == 'z')) {
            fh = fh_open(v->s, 'r');
            if (fh >= 0) {
                ok = 1;
                if (test == 's' || test == 'z') {
                    long n = 0;
                    while (fh_getc(fh) >= 0) n++;
                    fh_close(fh);
                    vdec(v);
                    if (test == 'z')
                        return n == 0 ? vnum(1)
                                      : vstr("");
                    return vnum(n);
                }
                fh_close(fh);
            }
        } else if (test == 'd') {
            ok = 0; /* no directory test via CFIO */
        }
        vdec(v);
        return ok ? vnum(1) : vstr("");
    }
    if (peek_word("not")) {
        Val *v;
        eat_word("not");
        v = eval_bin(3, 0);
        if (list_flag) v = list_to_scalar();
        {
            int t = vtrue(v);
            vdec(v);
            return t ? vstr("") : vnum(1);
        }
    }
    {
        Val *v = eval_primary(ctx);
        /* postfix ++/-- and ->[...] chaining
         * already in primary for vars */
        skip();
        if ((p[0] == '+' && p[1] == '+') ||
            (p[0] == '-' && p[1] == '-')) {
            int delta = p[0] == '+' ? 1 : -1;
            Val *nv;
            p += 2;
            if (v && (v->flg & 1))
                nv = vmilli(v->num + delta * 1000);
            else if (v && v->len > 0 &&
                     delta > 0 &&
                     isalpha_((unsigned char)
                         v->s[0])) {
                SBuf b;
                int i, carry = 1;
                sb_init(&b);
                sb_addn(&b, v->s, v->len);
                for (i = b.n - 1; i >= 0 && carry;
                     i--) {
                    int ch = (unsigned char)b.s[i];
                    if ((ch >= 'a' && ch < 'z') ||
                        (ch >= 'A' && ch < 'Z') ||
                        (ch >= '0' && ch < '9')) {
                        b.s[i] = ch + 1;
                        carry = 0;
                    } else if (ch == 'z')
                        b.s[i] = 'a';
                    else if (ch == 'Z')
                        b.s[i] = 'A';
                    else if (ch == '9')
                        b.s[i] = '0';
                    else carry = 0;
                }
                if (carry) {
                    SBuf b2;
                    sb_init(&b2);
                    sb_ch(&b2,
                        (v->s[0] >= 'A' &&
                         v->s[0] <= 'Z') ? 'A' : 'a');
                    sb_addn(&b2, b.s, b.n);
                    hfree(b.s);
                    nv = sb_val(&b2);
                } else nv = sb_val(&b);
            } else
                nv = vnum((v ? v->num : 0) + delta);
            lv_set(nv);
            vdec(nv);
            return v;
        }
        return v;
    }
}

