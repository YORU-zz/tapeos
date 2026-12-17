#include "tperl.h"
Val *eval_var(int sigil, int ctx)
{
    char name[24];
    Sym *sym;
    lv_clear();
    if (*p == '{') {
        /* ${name} or ${expr} deref */
        char *save;
        p++;
        save = p;
        if (read_ident(name, 24) > 0 && *p == '}') {
            p++;
            goto named;
        }
        p = save;
        {
            Val *r = eval_assign(0);
            expect_ch('}');
            if (sigil == '$' && r &&
                (r->flg & 8)) {
                lv_kind = LV_DEREF;
                lv_ref = r;
                return lv_get();
            }
            if (sigil == '@' && r && (r->flg & 2)) {
                Arr *a = (Arr *)(long)r->num;
                lv_kind = LV_ARRAY;
                lv_arr = a;
                vdec(r);
                goto array_val;
            }
            if (sigil == '%' && r && (r->flg & 4)) {
                Hash *h = (Hash *)(long)r->num;
                lv_kind = LV_HASH;
                lv_hash = h;
                vdec(r);
                goto hash_val;
            }
            vdec(r);
            die_msg("Not a reference");
            return 0;
        }
    }
    if (sigil == '$' && *p == '#') {
        /* $#arr */
        p++;
        read_ident(name, 24);
        sym = var_sym(name);
        return vnum(sym->av ? sym->av->n - 1 : -1);
    }
    if (sigil == '$' && isdig(*p)) {
        int n = *p - '0';
        p++;
        return cap_val(n);
    }
    if (sigil == '$' &&
        (*p == '&' || *p == '`' || *p == '\'')) {
        int c = *p++;
        if (cap_s[0] < 0) return 0;
        if (c == '&') return cap_val(0);
        if (c == '`')
            return vnew(cap_base, cap_s[0]);
        return vnew(cap_base + cap_e[0],
                    cap_len - cap_e[0]);
    }
    if (sigil == '$' && *p == '.') {
        p++;
        return vnum(lineno_dollar);
    }
    if (sigil == '$' && *p == '0' && !isdig(p[1])) {
        p++;
        return vinc(sym_get("0")->sv);
    }
    if (sigil == '$' && *p == '$') {
        p++;
        return vnum(1);
    }
    if (!isalpha_(*p) && *p != '_') {
        /* $$r, @$r, %$r deref */
        if (*p == '$') {
            Val *r;
            p++;
            r = eval_var('$', 0);
            if (sigil == '$' && r && (r->flg & 8)) {
                lv_kind = LV_DEREF;
                lv_ref = r;
                return lv_get();
            }
            if (sigil == '@' && r && (r->flg & 2)) {
                lv_kind = LV_ARRAY;
                lv_arr = (Arr *)(long)r->num;
                vdec(r);
                goto array_val;
            }
            if (sigil == '%' && r && (r->flg & 4)) {
                lv_kind = LV_HASH;
                lv_hash = (Hash *)(long)r->num;
                vdec(r);
                goto hash_val;
            }
            vdec(r);
            die_msg("Not a reference");
            return 0;
        }
        die_msg("Syntax error: bad variable");
        return 0;
    }
    read_ident(name, 24);
named:
    sym = var_sym(name);
    if (sigil == '$') {
        skip();
        if (*p == '[') {
            Val *idx;
            p++;
            idx = eval_assign(0);
            expect_ch(']');
            lv_kind = LV_ELEM;
            lv_sym = sym;
            lv_arr = sym_arr(sym);
            lv_idx = idx ? (int)idx->num : 0;
            if (idx && (idx->flg & 1))
                lv_idx = (int)(idx->num / 1000);
            vdec(idx);
            return lv_get();
        }
        if (*p == '{') {
            Val *key;
            p++;
            skip();
            if (isalpha_(*p)) {
                /* bareword key $h{foo} */
                char *save = p;
                char kn[24];
                read_ident(kn, 24);
                skip();
                if (*p == '}') {
                    key = vstr(kn);
                    p++;
                    goto have_key;
                }
                p = save;
            }
            key = eval_assign(0);
            expect_ch('}');
        have_key:
            lv_kind = LV_HELEM;
            lv_sym = sym;
            lv_hash = sym_hash(sym);
            lv_key = key;
            return lv_get();
        }
        if (p[0] == '-' && p[1] == '>') {
            /* $r->[i] / $r->{k} */
            Val *r = sym->sv;
            p += 2;
            if (*p == '[') {
                Val *idx;
                p++;
                idx = eval_assign(0);
                expect_ch(']');
                if (!r || !(r->flg & 2)) {
                    vdec(idx);
                    die_msg("Not an ARRAY reference");
                    return 0;
                }
                lv_kind = LV_ELEM;
                lv_arr = (Arr *)(long)r->num;
                lv_idx = idx ? (int)idx->num : 0;
                vdec(idx);
                return lv_get();
            }
            if (*p == '{') {
                Val *key;
                p++;
                skip();
                if (isalpha_(*p)) {
                    char *save = p;
                    char kn[24];
                    read_ident(kn, 24);
                    skip();
                    if (*p == '}') {
                        key = vstr(kn);
                        p++;
                        goto have_key2;
                    }
                    p = save;
                }
                key = eval_assign(0);
                expect_ch('}');
            have_key2:
                if (!r || !(r->flg & 4)) {
                    vdec(key);
                    die_msg("Not a HASH reference");
                    return 0;
                }
                lv_kind = LV_HELEM;
                lv_hash = (Hash *)(long)r->num;
                lv_key = key;
                return lv_get();
            }
            die_msg("Syntax error after ->");
            return 0;
        }
        lv_kind = LV_SCALAR;
        lv_sym = sym;
        return vinc(sym->sv);
    }
    if (sigil == '@') {
        skip();
        if (*p == '[') {
            /* slice @a[i,j] */
            Val *idxs[MAXARG];
            Val *out[MAXARG];
            int n, i;
            Arr *a = sym_arr(sym);
            p++;
            n = eval_list(idxs, MAXARG);
            expect_ch(']');
            for (i = 0; i < n; i++) {
                out[i] = vinc(arr_get(a,
                    idxs[i] ? (int)idxs[i]->num : 0));
                vdec(idxs[i]);
            }
            if (ctx) { set_list(out, n); return 0; }
            for (i = 0; i < n; i++) vdec(out[i]);
            return vnum(n);
        }
        if (*p == '{') {
            /* hash slice @h{k1,k2} */
            Val *keys[MAXARG];
            Val *out[MAXARG];
            int n, i;
            Hash *h = sym_hash(sym);
            p++;
            n = eval_list(keys, MAXARG);
            expect_ch('}');
            for (i = 0; i < n; i++) {
                out[i] = vinc(hash_get(h, keys[i]));
                vdec(keys[i]);
            }
            if (ctx) { set_list(out, n); return 0; }
            for (i = 0; i < n; i++) vdec(out[i]);
            return vnum(n);
        }
        lv_kind = LV_ARRAY;
        lv_sym = sym;
        lv_arr = sym_arr(sym);
        goto array_val;
    }
    /* %hash */
    lv_kind = LV_HASH;
    lv_sym = sym;
    lv_hash = sym_hash(sym);
hash_val:
    if (ctx) {
        Val *out[MAXARG];
        int i, n = 0;
        Hash *h = lv_hash;
        if (h) {
            for (i = 0; i < h->n && n < MAXARG - 1;
                 i++) {
                out[n++] = vinc(h->e[i].k);
                out[n++] = vinc(h->e[i].v);
            }
        }
        set_list(out, n);
        return 0;
    }
    return vnum(lv_hash ? lv_hash->n : 0);
array_val:
    if (ctx) {
        Val *out[MAXARG];
        int i, n = 0;
        Arr *a = lv_arr;
        if (a) {
            for (i = 0; i < a->n && n < MAXARG; i++)
                out[n++] = vinc(a->v[i]);
        }
        set_list(out, n);
        return 0;
    }
    return vnum(lv_arr ? lv_arr->n : 0);
}

