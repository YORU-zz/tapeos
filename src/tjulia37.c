/* tjulia37.c - Tiny Julia precedence (Pratt) */
#include "tjulia.h"

extern int lastident;
extern int inindex;
extern int curlen;
extern int norange;
extern int gen_forbidden;
extern int lastwasnum;
void parse_primary(int eval);
void parse_postfix(int eval);
void parse_pow(int eval);
void parse_cmp_chain(int eval, int op,
                     int first_isin, int first_isisa);
static int cmp_op_tok(void)
{
    return tok == T_EQEQ || tok == T_NEQ ||
           tok == '<' || tok == '>' ||
           tok == T_LE || tok == T_GE ||
           tok == T_EGAL || tok == T_NEGAL ||
           tok == T_BLT || tok == T_BGT ||
           tok == T_BLE || tok == T_BGE ||
           tok == T_BEQ || tok == T_BNE ||
           tok == T_SUBTYPE || tok == T_SUPERTYPE ||
           is_kw("in") || is_kw("isa");
}
/* Pratt precedence parser: one frame per nesting
   level instead of one per precedence level, so
   recursive programs fit the stack.  Levels:
   pair 1, ternary 2, pipe 3, or 4, and 5,
   cmp 6, range 7, add 8, mul 9, pow 10. */
void parse_prec(int minp, int eval)
{
    int op, prec, first_isin, first_isisa;
    parse_pow(eval);
    for (;;) {
        if (tok == T_PAIR) prec = 1;
        else if (tok == '?') prec = 2;
        else if (tok == T_PIPE) prec = 3;
        else if (tok == T_OROR) prec = 4;
        else if (tok == T_ANDAND) prec = 5;
        else if (cmp_op_tok()) prec = 6;
        else if (tok == ':' && !norange) prec = 7;
        else if (tok == '+' || tok == '-' ||
                 tok == T_BPLUS || tok == T_BMINUS)
            prec = 8;
        else if (tok == '*' || tok == '/' ||
                 tok == '%' || tok == T_IDIV ||
                 tok == '\\' || tok == T_BMUL ||
                 tok == T_BDIV || tok == T_BMOD)
            prec = 9;
        else if (lastwasnum &&
                 ((tok == T_ID && !is_reserved() &&
                   !is_kw("in") && !is_kw("isa")) ||
                  tok == '('))
            prec = 9;
        else break;
        if (prec < minp) break;
        op = tok;
        if (prec == 9 && op != '*' && op != '/' &&
            op != '%' && op != T_IDIV && op != '\\' &&
            op != T_BMUL && op != T_BDIV &&
            op != T_BMOD) {
            /* implicit multiplication 2x, 2(x+1) */
            parse_pow(eval);
            apply_binop('*', eval);
            continue;
        }
        first_isin = is_kw("in");
        first_isisa = is_kw("isa");
        next_tok();
        skip_sep();
        if (prec == 1) {
            int arr;
            parse_prec(2, eval);
            if (eval) {
                arr = new_array(1);
                arr_push(arr, vst[vsp - 2],
                         vsa[vsp - 2], vsb[vsp - 2]);
                arr_push(arr, vst[vsp - 1],
                         vsa[vsp - 1], vsb[vsp - 1]);
                vsp -= 2;
                push_val(V_TUPLE, arr, 0);
            } else {
                vsp -= 2;
                push_nothing();
            }
        } else if (prec == 2) {
            int cond, save_norange;
            cond = eval && truthy(vst[vsp - 1],
                                  vsa[vsp - 1],
                                  vsb[vsp - 1]);
            vsp--;
            save_norange = norange;
            norange = 1;
            parse_prec(2, eval && cond);
            norange = save_norange;
            expect_tok(':', ": in ternary");
            skip_sep();
            parse_prec(2, eval && !cond);
            if (eval && cond) {
                vsp--;
            } else {
                vst[vsp - 2] = vst[vsp - 1];
                vsa[vsp - 2] = vsa[vsp - 1];
                vsb[vsp - 2] = vsb[vsp - 1];
                vsp--;
            }
        } else if (prec == 3) {
            int base, ft, fa, fb;
            base = vsp - 1;
            parse_pow(eval);
            ft = vst[vsp - 1]; fa = vsa[vsp - 1];
            fb = vsb[vsp - 1];
            vsp--;
            call_value(ft, fa, fb, base, 1, eval);
        } else if (prec == 4) {
            int lv, lt, la, lb;
            lt = vst[vsp - 1]; la = vsa[vsp - 1];
            lb = vsb[vsp - 1];
            lv = eval && truthy(lt, la, lb);
            vsp--;
            parse_prec(5, eval && !lv);
            if (eval && lv) {
                vsp--;
                push_val(lt, la, lb);
            }
        } else if (prec == 5) {
            int lv;
            lv = eval && truthy(vst[vsp - 1],
                                vsa[vsp - 1],
                                vsb[vsp - 1]);
            vsp--;
            parse_prec(6, eval && lv);
            if (eval && !lv) {
                vsp--;
                push_bool(0);
            }
        } else if (prec == 6) {
            parse_cmp_chain(eval, op, first_isin,
                            first_isisa);
        } else if (prec == 7) {
            int start, step, stop;
            parse_prec(8, eval);
            if (tok == ':') {
                next_tok();
                skip_sep();
                parse_prec(8, eval);
                stop = eval ? to_int(vst[vsp - 1],
                                     vsa[vsp - 1],
                                     vsb[vsp - 1]) : 0;
                vsp--;
                step = eval ? to_int(vst[vsp - 1],
                                     vsa[vsp - 1],
                                     vsb[vsp - 1]) : 1;
                vsp--;
                start = eval ? to_int(vst[vsp - 1],
                                      vsa[vsp - 1],
                                      vsb[vsp - 1]) : 0;
                vsp--;
            } else {
                stop = eval ? to_int(vst[vsp - 1],
                                     vsa[vsp - 1],
                                     vsb[vsp - 1]) : 0;
                vsp--;
                start = eval ? to_int(vst[vsp - 1],
                                      vsa[vsp - 1],
                                      vsb[vsp - 1]) : 0;
                vsp--;
                step = 1;
            }
            if (eval) make_range(start, step, stop);
            else push_nothing();
        } else {
            parse_prec(prec + 1, eval);
            apply_binop(op, eval);
        }
        lvkind = 0;
    }
}
void parse_pair(int eval) { parse_prec(1, eval); }
void parse_ternary(int eval) { parse_prec(2, eval); }
void parse_pipe(int eval) { parse_prec(3, eval); }
void parse_or(int eval) { parse_prec(4, eval); }
void parse_and(int eval) { parse_prec(5, eval); }
void parse_cmp(int eval) { parse_prec(6, eval); }
void parse_range_expr(int eval)
{
    parse_prec(7, eval);
}
void parse_add(int eval) { parse_prec(8, eval); }
void parse_mul(int eval) { parse_prec(9, eval); }
void parse_expr(int eval)
{
    parse_assign(eval, 0);
}
