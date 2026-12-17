#include "tperl.h"
Val *builtin_a(char *name, int ctx)
{
    Val *args[MAXARG];
    int n, i;
    /* grep / map */
    if (scmp(name, "grep") == 0 ||
        scmp(name, "map") == 0) {
        int is_map = name[0] == 'm';
        char *body = 0;
        char *expr_start = 0;
        Val *vals[MAXARG];
        Val *out[MAXARG];
        int nv, no = 0;
        Sym *us = sym_get("_");
        skip();
        if (*p == '(') {
            /* grep({...}, list) not supported;
             * treat paren as list start below */
        }
        body = parse_block_body();
        if (!body) {
            /* grep /re/, list  or  grep expr, list */
            expr_start = p;
            /* skip the expr */
            {
                Val *tmp;
                /* evaluate once with $_ undef to
                 * find its end?  Instead scan:
                 * use skip_bin to comma */
                (void)tmp;
                skip_bin(5);
            }
        }
        skip();
        if (*p == ',') p++;
        nv = eval_list(vals, MAXARG);
        for (i = 0; i < nv; i++) {
            Val *save_us = us->sv;
            Val *r;
            us->sv = vinc(vals[i]);
            if (body) {
                r = exec_block_value(body);
            } else {
                char *save_p = p;
                p = expr_start;
                r = eval_assign(0);
                if (list_flag) r = list_to_scalar();
                p = save_p;
            }
            vdec(us->sv);
            us->sv = save_us;
            if (is_map) {
                if (no < MAXARG) out[no++] = r;
                else vdec(r);
            } else {
                if (vtrue(r) && no < MAXARG)
                    out[no++] = vinc(vals[i]);
                vdec(r);
            }
            if (flow) break;
        }
        free_args(vals, nv);
        if (ctx) { set_list(out, no); return 0; }
        for (i = 0; i < no; i++) vdec(out[i]);
        return vnum(no);
    }
    /* sort */
    if (scmp(name, "sort") == 0) {
        char *body = parse_block_body();
        Val *vals[MAXARG];
        int nv;
        skip();
        if (*p == ',') p++;
        nv = eval_list(vals, MAXARG);
        /* insertion sort (stable, small n) */
        for (i = 1; i < nv; i++) {
            Val *key = vals[i];
            int j = i - 1;
            while (j >= 0) {
                int cmp;
                if (body) {
                    Sym *sa = sym_get("a");
                    Sym *sb = sym_get("b");
                    Val *old_a = sa->sv;
                    Val *old_b = sb->sv;
                    Val *r;
                    sa->sv = vinc(vals[j]);
                    sb->sv = vinc(key);
                    r = exec_block_value(body);
                    cmp = r ? (int)r->num : 0;
                    if (r && (r->flg & 1))
                        cmp = r->num > 0 ? 1 :
                              r->num < 0 ? -1 : 0;
                    vdec(r);
                    vdec(sa->sv);
                    vdec(sb->sv);
                    sa->sv = old_a;
                    sb->sv = old_b;
                } else {
                    cmp = str_cmp_val(vals[j], key);
                }
                if (cmp <= 0) break;
                vals[j+1] = vals[j];
                j--;
            }
            vals[j+1] = key;
        }
        if (ctx) { set_list(vals, nv); return 0; }
        free_args(vals, nv);
        return vnum(nv);
    }
    return 0;
}

