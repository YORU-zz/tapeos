#include "tperl.h"
Val *eval_assign_core(int ctx)
{
    Val *left;
    Sym *lsym; Arr *larr; Hash *lhash;
    int lidx; Val *lkey;
    LvEnt *llist = assign_llist;
    int lkind, lnlist = 0, i;
    char *save;
    skip();
    if (peek_word("my") || peek_word("our") ||
        peek_word("local")) {
        char kw[24];
        int scoped;
        read_ident(kw, 24);
        scoped = scmp(kw, "our") != 0;
        eval_decl(scoped);
        /* fall through to assignment check with
         * lv_* set and left = current value */
        lkind = lv_kind;
        lsym = lv_sym;
        larr = lv_arr; lhash = lv_hash;
        lidx = lv_idx; lkey = lv_key;
        lnlist = lv_nlist;
        for (i = 0; i < lnlist; i++)
            lv_copy(&llist[i], &lv_list[i]);
        left = lkind == LV_SCALAR ? vinc(lsym->sv)
               : 0;
    } else {
        left = eval_ternary(ctx);
        lkind = lv_kind;
        lsym = lv_sym;
        larr = lv_arr; lhash = lv_hash;
        lidx = lv_idx; lkey = lv_key;
        lnlist = lv_nlist;
        for (i = 0; i < lnlist; i++)
            lv_copy(&llist[i], &lv_list[i]);
    }
    save = p;
    skip();
    /* assignment operators */
    {
        int aop = 0;    /* 0 none, '=' plain,
                           else compound code */
        if (*p == '=' && p[1] != '=' &&
            p[1] != '~' && p[1] != '>') {
            aop = '=';
            p++;
        } else if ((p[0] == '+' || p[0] == '-' ||
                    p[0] == '*' || p[0] == '/' ||
                    p[0] == '%' || p[0] == '.' ||
                    p[0] == 'x') && p[1] == '=') {
            aop = p[0];
            p += 2;
        } else if (p[0] == '*' && p[1] == '*' &&
                   p[2] == '=') {
            aop = 'P';
            p += 3;
        } else if (p[0] == '|' && p[1] == '|' &&
                   p[2] == '=') {
            aop = 'O';
            p += 3;
        } else if (p[0] == '&' && p[1] == '&' &&
                   p[2] == '=') {
            aop = 'A';
            p += 3;
        } else if (p[0] == '/' && p[1] == '/' &&
                   p[2] == '=') {
            aop = 'F';
            p += 3;
        }
        if (!aop) {
            p = save;
            /* restore lvalue for caller */
            lv_kind = lkind;
            lv_sym = lsym; lv_arr = larr;
            lv_hash = lhash; lv_idx = lidx;
            lv_key = lkey;
            lv_nlist = lnlist;
            for (i = 0; i < lnlist; i++)
                lv_copy(&lv_list[i], &llist[i]);
            return left;
        }
        if (lkind == LV_NONE) {
            die_msg("Can't modify constant item");
            return left;
        }
        /* compound short-circuit */
        if (aop == 'O' && vtrue(left)) {
            skip_bin(5);
            return left;
        }
        if (aop == 'A' && !vtrue(left)) {
            skip_bin(5);
            return left;
        }
        if (aop == 'F' && left) {
            skip_bin(5);
            return left;
        }
        if (lkind == LV_ARRAY ||
            lkind == LV_HASH ||
            lkind == LV_LIST) {
            Val **vals = assign_vals;
            int n;
            if (list_flag) {
                /* left was list result; not an
                 * lvalue array in this path */
                list_to_scalar();
            }
            vdec(left);
            n = eval_list(vals, MAXARG);
            if (lkind == LV_ARRAY) {
                Arr *a = larr;
                if (!a && lsym)
                    a = sym_arr(lsym);
                arr_clear(a);
                for (i = 0; i < n; i++)
                    arr_push(a, vals[i]);
            } else if (lkind == LV_HASH) {
                Hash *h = lhash;
                if (!h && lsym)
                    h = sym_hash(lsym);
                hash_clear(h);
                for (i = 0; i + 1 < n; i += 2)
                    hash_set(h, vals[i], vals[i+1]);
            } else {
                int vi = 0;
                for (i = 0; i < lnlist; i++) {
                    LvEnt *e = &llist[i];
                    if (e->kind == LV_ARRAY) {
                        Arr *a = e->arr;
                        arr_clear(a);
                        while (vi < n)
                            arr_push(a, vals[vi++]);
                    } else if (e->kind == LV_HASH) {
                        Hash *h = e->hash;
                        hash_clear(h);
                        while (vi + 1 < n) {
                            hash_set(h, vals[vi],
                                     vals[vi+1]);
                            vi += 2;
                        }
                        vi = n;
                    } else {
                        lv_kind = e->kind;
                        lv_sym = e->sym;
                        lv_arr = e->arr;
                        lv_hash = e->hash;
                        lv_idx = e->idx;
                        lv_key = e->key;
                        lv_set(vi < n ? vals[vi] : 0);
                        vi++;
                    }
                }
            }
            if (ctx) {
                set_list(vals, n);
                return 0;
            }
            {
                Val *r = vnum(n);
                for (i = 0; i < n; i++)
                    vdec(vals[i]);
                return r;
            }
        }
        /* scalar assignment */
        {
            Val *rhs = eval_assign_core(0);
            Val *nv;
            if (list_flag) rhs = list_to_scalar();
            if (aop == '=') {
                nv = rhs;
            } else if (aop == '.') {
                SBuf b;
                sb_init(&b);
                if (left) sb_addn(&b, left->s,
                                  left->len);
                if (rhs) sb_addn(&b, rhs->s,
                                 rhs->len);
                nv = sb_val(&b);
                vdec(rhs);
            } else if (aop == 'x') {
                SBuf b;
                long cnt = rhs ? rhs->num : 0, j;
                sb_init(&b);
                if (left)
                    for (j = 0; j < cnt; j++)
                        sb_addn(&b, left->s,
                                left->len);
                nv = sb_val(&b);
                vdec(rhs);
            } else if (aop == 'O' || aop == 'A' ||
                       aop == 'F') {
                nv = rhs;
            } else {
                nv = num_binop(aop, left, rhs);
                vdec(rhs);
            }
            lv_kind = lkind;
            lv_sym = lsym; lv_arr = larr;
            lv_hash = lhash; lv_idx = lidx;
            lv_key = lkey;
            lv_set(nv);
            vdec(left);
            return nv;
        }
    }
}

