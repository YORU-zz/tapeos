#include "tperl.h"
Val *eval_ternary(int ctx)
{
    Val *cond = eval_bin(6, ctx);
    if (list_flag) {
        /* list result, no ternary possible
         * unless ? follows: convert */
        char *save = p;
        skip();
        if (*p != '?') { p = save; return cond; }
        cond = list_to_scalar();
    }
    skip();
    if (*p == '?' && p[1] != '?') {
        int t;
        p++;
        t = vtrue(cond);
        vdec(cond);
        if (t) {
            Val *v = eval_assign(ctx);
            expect_ch(':');
            skip_bin(5);
            return v;
        } else {
            skip_bin(5);
            expect_ch(':');
            return eval_assign(ctx);
        }
    }
    return cond;
}

int eval_decl(int scoped)
{
    skip();
    if (*p == '(') {
        int n = 0;
        p++;
        for (;;) {
            int sigil;
            char name[24];
            Sym *sym;
            skip();
            if (*p == ')') { p++; break; }
            sigil = *p++;
            read_ident(name, 24);
            sym = var_sym(name);
            if (scoped)
                scope_push(sym,
                    sigil == '$' ? 0 :
                    sigil == '@' ? 1 : 2);
            if (n < 16) {
                lv_list[n].kind = sigil == '$' ?
                    LV_SCALAR :
                    sigil == '@' ? LV_ARRAY :
                    LV_HASH;
                lv_list[n].sym = sym;
                lv_list[n].arr = sym->av;
                lv_list[n].hash = sym->hv;
                lv_list[n].idx = 0;
                lv_list[n].key = 0;
                n++;
            }
            skip();
            if (*p == ',') { p++; continue; }
            if (*p == ')') { p++; break; }
            break;
        }
        lv_kind = LV_LIST;
        lv_nlist = n;
        return 1;
    }
    {
        int sigil = *p;
        char name[24];
        Sym *sym;
        if (sigil != '$' && sigil != '@' &&
            sigil != '%') {
            die_msg("Syntax error in declaration");
            return 0;
        }
        p++;
        read_ident(name, 24);
        sym = var_sym(name);
        if (scoped)
            scope_push(sym, sigil == '$' ? 0 :
                       sigil == '@' ? 1 : 2);
        lv_clear();
        lv_sym = sym;
        if (sigil == '$') lv_kind = LV_SCALAR;
        else if (sigil == '@') {
            lv_kind = LV_ARRAY;
            lv_arr = sym_arr(sym);
        } else {
            lv_kind = LV_HASH;
            lv_hash = sym_hash(sym);
        }
        return 0;
    }
}

