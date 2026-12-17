#include "tperl.h"
Val *builtin_b(char *name, int ctx)
{
    Val *args[MAXARG];
    int n, i;
    /* push/pop/shift/unshift/splice array */
    if (scmp(name, "push") == 0 ||
        scmp(name, "pop") == 0 ||
        scmp(name, "shift") == 0 ||
        scmp(name, "unshift") == 0) {
        Arr *a = 0;
        int paren = 0;
        skip();
        if (*p == '(') { paren = 1; p++; }
        skip();
        if (*p == '@') {
            Val *v;
            p++;
            v = eval_var('@', 0);
            vdec(v);
            a = lv_arr;
        } else if (*p == ';' || *p == '}' ||
                   *p == ')' || *p == 0 ||
                   peek_word("if") ||
                   peek_word("unless")) {
            a = sym_arr(sym_get("_"));
        } else if (*p == '$') {
            Val *v = eval_assign(0);
            if (v && (v->flg & 2))
                a = (Arr *)(long)v->num;
            vdec(v);
        }
        if (!a) {
            die_msg("Not an ARRAY reference");
            return 0;
        }
        if (scmp(name, "pop") == 0) {
            Val *r = 0;
            if (a->n > 0) {
                r = a->v[a->n - 1];
                a->v[--a->n] = 0;
            }
            if (paren) expect_ch(')');
            return r;
        }
        if (scmp(name, "shift") == 0) {
            Val *r = 0;
            /* shift with no array arg shifts @_ */
            if (a->n > 0) {
                r = a->v[0];
                for (i = 1; i < a->n; i++)
                    a->v[i-1] = a->v[i];
                a->n--;
            }
            if (paren) expect_ch(')');
            return r;
        }
        skip();
        if (*p == ',') p++;
        n = eval_list(args, MAXARG);
        if (paren) expect_ch(')');
        if (name[0] == 'p') { /* push */
            for (i = 0; i < n; i++)
                arr_push(a, args[i]);
        } else { /* unshift */
            arr_grow(a, a->n + n);
            for (i = a->n - 1; i >= 0; i--)
                a->v[i + n] = a->v[i];
            for (i = 0; i < n; i++)
                a->v[i] = vinc(args[i]);
            a->n += n;
        }
        free_args(args, n);
        return vnum(a->n);
    }
    if (scmp(name, "shift") == 0) {
        /* unreachable (handled above with array);
         * bare shift = shift @_ handled in
         * statement/expr via primary? */
    }
    /* keys/values/each %h */
    if (scmp(name, "keys") == 0 ||
        scmp(name, "values") == 0 ||
        scmp(name, "each") == 0) {
        Hash *h = 0;
        int paren = 0;
        skip();
        if (*p == '(') { paren = 1; p++; }
        skip();
        if (*p == '%') {
            Val *v;
            p++;
            v = eval_var('%', 0);
            vdec(v);
            h = lv_hash;
        } else {
            Val *v = eval_assign(0);
            if (v && (v->flg & 4))
                h = (Hash *)(long)v->num;
            vdec(v);
        }
        if (paren) expect_ch(')');
        if (!h) return ctx ? (set_list(args, 0),
                               (Val *)0) : vnum(0);
        if (name[0] == 'e') { /* each */
            Val *out[2];
            if (h->iter >= h->n) {
                h->iter = 0;
                if (ctx) {
                    set_list(out, 0);
                    return 0;
                }
                return 0;
            }
            out[0] = vinc(h->e[h->iter].k);
            out[1] = vinc(h->e[h->iter].v);
            h->iter++;
            if (ctx) { set_list(out, 2); return 0; }
            vdec(out[1]);
            return out[0];
        }
        {
            Val *out[MAXARG];
            int no = 0;
            for (i = 0; i < h->n && no < MAXARG;
                 i++)
                out[no++] = vinc(name[0] == 'k' ?
                    h->e[i].k : h->e[i].v);
            if (ctx) { set_list(out, no); return 0; }
            for (i = 0; i < no; i++) vdec(out[i]);
            return vnum(no);
        }
    }
    /* exists/delete */
    if (scmp(name, "exists") == 0 ||
        scmp(name, "delete") == 0) {
        int paren = 0;
        Val *v;
        skip();
        if (*p == '(') { paren = 1; p++; }
        v = paren ? eval_assign(0) :
                    eval_unary(0);
        if (paren) expect_ch(')');
        if (name[0] == 'e') {
            int ex = v != 0;
            /* exists on hash elem: lv still set
             * if eval was elem access */
            if (lv_kind == LV_HELEM)
                ex = hash_find(lv_hash, lv_key->s,
                               lv_key->len) >= 0;
            vdec(v);
            return ex ? vnum(1) : vstr("");
        }
        /* delete */
        if (lv_kind == LV_HELEM) {
            int idx = hash_find(lv_hash, lv_key->s,
                                lv_key->len);
            if (idx >= 0) {
                vdec(lv_hash->e[idx].k);
                vdec(lv_hash->e[idx].v);
                for (i = idx + 1; i < lv_hash->n;
                     i++)
                    lv_hash->e[i-1] =
                        lv_hash->e[i];
                lv_hash->n--;
            }
        } else if (lv_kind == LV_ELEM) {
            if (lv_idx >= 0 &&
                lv_idx < lv_arr->n) {
                vdec(lv_arr->v[lv_idx]);
                lv_arr->v[lv_idx] = 0;
            }
        }
        return v;
    }
    /* chomp/chop with lvalue */
    if (scmp(name, "chomp") == 0 ||
        scmp(name, "chop") == 0) {
        int is_chomp = name[2] == 'o' &&
                       name[3] == 'm';
        int paren = 0;
        Val *v;
        skip();
        if (*p == '(') { paren = 1; p++; }
        skip();
        if (*p == ')' || *p == ';' || *p == '}' ||
            peek_word("if") ||
            peek_word("unless")) {
            Sym *us = sym_get("_");
            v = vinc(us->sv);
            lv_kind = LV_SCALAR;
            lv_sym = us;
        } else if (*p == '@') {
            /* chomp @arr */
            Arr *a;
            long total = 0;
            p++;
            v = eval_var('@', 0);
            vdec(v);
            a = lv_arr;
            if (paren) expect_ch(')');
            if (a) {
                for (i = 0; i < a->n; i++) {
                    Val *e = a->v[i];
                    if (e && e->len > 0 &&
                        e->s[e->len-1] == '\n') {
                        int nl = e->len - 1;
                        if (nl > 0 &&
                            e->s[nl-1] == '\r')
                            nl--;
                        total += e->len - nl;
                        a->v[i] = vnew(e->s, nl);
                        vdec(e);
                    }
                }
            }
            return vnum(total);
        } else {
            v = eval_assign(0);
        }
        if (paren) expect_ch(')');
        {
            long removed = 0;
            Val *nv = v;
            if (v && v->len > 0) {
                if (is_chomp) {
                    if (v->s[v->len-1] == '\n') {
                        int nl = v->len - 1;
                        if (nl > 0 &&
                            v->s[nl-1] == '\r')
                            nl--;
                        removed = v->len - nl;
                        nv = vnew(v->s, nl);
                    }
                } else {
                    removed = 1;
                    nv = vnew(v->s, v->len - 1);
                }
            }
            if (nv != v) {
                if (lv_kind != LV_NONE)
                    lv_set(nv);
                vdec(nv);
            }
            vdec(v);
            return vnum(removed);
        }
    }
    return 0;
}

