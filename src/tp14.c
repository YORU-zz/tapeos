#include "tperl.h"
Val *eval_bin(int minprec, int ctx)
{
    Val *left = eval_unary(ctx);
    /* capture lvalue of left for =~ s/// */
    LvEnt llv;
    int lkind = lv_kind;
    llv.kind = lv_kind; llv.sym = lv_sym;
    llv.arr = lv_arr; llv.hash = lv_hash;
    llv.idx = lv_idx; llv.key = lv_key;
    for (;;) {
        char op;
        int oplen, prec;
        Val *right;
        if (flow) return left;
        prec = op_prec(&op, &oplen);
        if (!prec || prec < minprec) break;
        p += oplen;
        if (op == 'A' || op == 'a') {
            if (!vtrue(left) && !list_flag) {
                skip_bin(prec + 1);
                continue;
            }
            vdec(left);
            left = eval_bin(prec + 1, ctx);
            lkind = LV_NONE;
            continue;
        }
        if (op == 'O' || op == 'o') {
            if (vtrue(left) && !list_flag) {
                skip_bin(prec + 1);
                continue;
            }
            vdec(left);
            left = eval_bin(prec + 1, ctx);
            lkind = LV_NONE;
            continue;
        }
        if (op == 'F') { /* // */
            if (left && !list_flag) {
                skip_bin(prec + 1);
                continue;
            }
            vdec(left);
            left = eval_bin(prec + 1, ctx);
            lkind = LV_NONE;
            continue;
        }
        if (op == 'M' || op == 'm') {
            skip();
            lv_kind = lkind;
            lv_sym = llv.sym; lv_arr = llv.arr;
            lv_hash = llv.hash; lv_idx = llv.idx;
            lv_key = llv.key;
            if (*p == '/' ||
                (((*p == 'm' || *p == 's' ||
                   *p == 'y') &&
                  !isalnum_(p[1])) ||
                 (p[0] == 't' && p[1] == 'r' &&
                  !isalnum_(p[2])))) {
                left = regex_op(left, op == 'm',
                                ctx);
            } else {
                /* pattern from expression */
                Val *pat = eval_bin(prec + 1, 0);
                int m = 0;
                if (left && pat)
                    m = regex_match(pat->s,
                                    left->s,
                                    left->len, 0,
                                    pat->flg & 16 ?
                                    (int)pat->num : 0);
                vdec(pat);
                if (ctx && m && op != 'm') {
                    Val *out[MAXARG];
                    int n2 = 0, i2;
                    if (cap_n > 0) {
                        for (i2 = 1; i2 <= cap_n;
                             i2++)
                            out[n2++] = cap_val(i2);
                    } else out[n2++] = vnum(1);
                    vdec(left);
                    set_list(out, n2);
                    return 0;
                }
                vdec(left);
                if (op == 'm') m = !m;
                left = m ? vnum(1) : vstr("");
            }
            lkind = LV_NONE;
            continue;
        }
        if (op == 'D') { /* .. range */
            Val *vals[MAXARG];
            int n = 0;
            long a, b, i;
            right = eval_bin(prec + 1, 0);
            a = left ? left->num : 0;
            b = right ? right->num : 0;
            if (left && (left->flg & 1))
                a /= 1000;
            if (right && (right->flg & 1))
                b /= 1000;
            vdec(left);
            vdec(right);
            for (i = a; i <= b && n < MAXARG; i++)
                vals[n++] = vnum(i);
            if (ctx) {
                set_list(vals, n);
                return 0;
            }
            for (i = 0; i < n; i++) vdec(vals[i]);
            left = vnum(n);
            lkind = LV_NONE;
            continue;
        }
        if (op == 'x') {
            long cnt;
            right = eval_bin(prec + 1, 0);
            cnt = right ? right->num : 0;
            if (right && (right->flg & 1))
                cnt /= 1000;
            vdec(right);
            if (list_flag) {
                Val *out[MAXARG];
                int n = 0, i, j;
                for (i = 0; i < cnt; i++)
                    for (j = 0; j < list_n &&
                         n < MAXARG; j++)
                        out[n++] = vinc(list_res[j]);
                for (j = 0; j < list_n; j++)
                    vdec(list_res[j]);
                list_flag = 0;
                if (ctx) {
                    set_list(out, n);
                    return 0;
                }
                for (j = 0; j < n; j++) vdec(out[j]);
                left = vnum(n);
            } else {
                SBuf b;
                long i;
                sb_init(&b);
                if (left)
                    for (i = 0; i < cnt; i++)
                        sb_addn(&b, left->s,
                                left->len);
                vdec(left);
                left = sb_val(&b);
            }
            lkind = LV_NONE;
            continue;
        }
        /* ordinary binary: left scalar context */
        if (list_flag) left = list_to_scalar();
        right = eval_bin(
            op == 'P' ? prec : prec + 1, 0);
        if (list_flag) right = list_to_scalar();
        lkind = LV_NONE;
        switch (op) {
        case '+': case '-': case '*': case '/':
        case '%': case 'P': case 'L': case 'R':
        case '&': case '|': case '^': {
            int nop = op;
            Val *r = num_binop(nop, left, right);
            vdec(left); vdec(right);
            left = r;
            break;
        }
        case '.': {
            SBuf b;
            sb_init(&b);
            if (left) sb_addn(&b, left->s, left->len);
            if (right) sb_addn(&b, right->s,
                               right->len);
            vdec(left); vdec(right);
            left = sb_val(&b);
            break;
        }
        case 'E': case 'N': case '<': case '>':
        case 'l': case 'g': case 'C': {
            int cmp = v_numcmp(left, right);
            int r = 0;
            if (op == 'E') r = cmp == 0;
            else if (op == 'N') r = cmp != 0;
            else if (op == '<') r = cmp < 0;
            else if (op == '>') r = cmp > 0;
            else if (op == 'l') r = cmp <= 0;
            else if (op == 'g') r = cmp >= 0;
            vdec(left); vdec(right);
            left = op == 'C' ? vnum(cmp) :
                   r ? vnum(1) : vstr("");
            break;
        }
        case 'e': case 'n': case 'c':
        case '1': case '2': case '3': case '4': {
            int cmp = str_cmp_val(left, right);
            int r = op == 'e' ? cmp == 0 :
                    op == 'n' ? cmp != 0 :
                    op == '1' ? cmp < 0 :
                    op == '2' ? cmp > 0 :
                    op == '3' ? cmp <= 0 :
                    op == '4' ? cmp >= 0 : 0;
            vdec(left); vdec(right);
            left = op == 'c' ? vnum(cmp) :
                   r ? vnum(1) : vstr("");
            break;
        }
        default:
            vdec(right);
            break;
        }
    }
    /* restore lvalue if no operator consumed */
    if (lkind != LV_NONE) {
        lv_kind = lkind;
        lv_sym = llv.sym; lv_arr = llv.arr;
        lv_hash = llv.hash; lv_idx = llv.idx;
        lv_key = llv.key;
    }
    return left;
}

