/* tjulia20.c - Tiny Julia precedence parser */
#include "tjulia.h"

extern int lastident;
extern int inindex;
extern int curlen;
extern int norange;
extern int gen_forbidden;
extern int lastwasnum;
void parse_primary(int eval);
void parse_postfix(int eval);
void parse_pow(int eval)
{
    if (tok == '-') {
        next_tok();
        parse_pow(eval);
        if (eval) {
            if (vst[vsp - 1] == V_INT ||
                vst[vsp - 1] == V_BOOL) {
                vst[vsp - 1] = V_INT;
                vsa[vsp - 1] = -vsa[vsp - 1];
            } else if (vst[vsp - 1] == V_ARR ||
                       vst[vsp - 1] == V_RANGE) {
                /* -xs broadcasts in Julia? no:
                   error, but be lenient */
                seterr("MethodError: - for array");
            } else {
                seterr("MethodError: unary -");
            }
        }
        lvkind = 0;
        return;
    }
    if (tok == '+') {
        next_tok();
        parse_pow(eval);
        return;
    }
    if (tok == '!') {
        next_tok();
        parse_pow(eval);
        if (eval) {
            int v;
            v = truthy(vst[vsp - 1], vsa[vsp - 1],
                       vsb[vsp - 1]);
            vst[vsp - 1] = V_BOOL;
            vsa[vsp - 1] = v ? 0 : 1;
        }
        lvkind = 0;
        return;
    }
    if (tok == '~') {
        next_tok();
        parse_pow(eval);
        if (eval) {
            vst[vsp - 1] = V_INT;
            vsa[vsp - 1] = ~vsa[vsp - 1];
        }
        lvkind = 0;
        return;
    }
    parse_postfix(eval);
    if (tok == '^' || tok == T_BPOW) {
        int op;
        op = tok;
        next_tok();
        skip_sep();
        parse_pow(eval);
        apply_binop(op, eval);
    }
}
