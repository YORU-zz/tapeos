/* tjulia29.c - Tiny Julia assignment */
#include "tjulia.h"

extern int lastident;
extern int inindex;
extern int curlen;
extern int norange;
extern int gen_forbidden;
extern int lastwasnum;
void parse_postfix(int eval);
void parse_pow(int eval);
void parse_macro(int eval);
static void do_assign(int tk, int tn,
                      int tt, int ta, int tb,
                      int tit, int tia, int tib,
                      int vt, int va, int vb, int eval)
{
    int i, st;
    if (!eval) return;
    if (tk == 1) {
        set_var(tn, vt, va, vb);
    } else if (tk == 2) {
        set_index(tt, ta, tb, tit, tia, tib,
                  vt, va, vb);
    } else if (tk == 3) {
        if (tt == V_STRUCT) {
            st = atype[ta];
            if (!stmutable[st]) {
                seterr("immutable struct");
                return;
            }
            for (i = 0; i < stnfield[st]; i++) {
                if (stfield[st][i] == tn) {
                    aet[ta][i] = vt;
                    aea[ta][i] = va;
                    aeb[ta][i] = vb;
                    return;
                }
            }
            seterr2("no field ", name_str(tn));
        } else {
            seterr("field assignment on non-struct");
        }
    } else {
        seterr("invalid assignment target");
    }
}
void parse_assign(int eval, int allow_tuple)
{
    int tk[6], tn[6], tt[6], ta[6], tb[6];
    int tit[6], tia[6], tib[6];
    int nt, base, i, op;
    /* anon x -> expr */
    if (tok == T_ID && !is_reserved()) {
        int st[6];
        char ss[32];
        char *oldsrc;
        int id;
        oldsrc = src;
        state_save(st, ss);
        id = tokname;
        next_tok();
        if (tok == T_ARROW) {
            int params[MAXPAR];
            next_tok();
            skip_sep();
            params[0] = id;
            parse_anon(eval, params, 1);
            return;
        }
        state_restore(oldsrc, st, ss);
    }
    /* operator as function value: reduce(+, xs) */
    if (tok == '+' || tok == '-' || tok == '*' ||
        tok == '/' || tok == '%' || tok == '^' ||
        tok == T_EQEQ || tok == T_NEQ ||
        tok == '<' || tok == '>' || tok == T_LE ||
        tok == T_GE || tok == '&' || tok == '|' ||
        tok == '!' || tok == '~') {
        int st[6];
        char ss[32];
        char *oldsrc;
        int op;
        oldsrc = src;
        state_save(st, ss);
        op = tok;
        next_tok();
        if (tok == ',' || tok == ')' || tok == ']' ||
            tok == T_SEP || tok == T_EOF) {
            char *opname;
            opname = op == '+' ? "+" :
                     op == '-' ? "-" :
                     op == '*' ? "*" :
                     op == '/' ? "/" :
                     op == '%' ? "%" :
                     op == '^' ? "^" :
                     op == T_EQEQ ? "==" :
                     op == T_NEQ ? "!=" :
                     op == '<' ? "<" :
                     op == '>' ? ">" :
                     op == T_LE ? "<=" :
                     op == T_GE ? ">=" :
                     op == '&' ? "&" :
                     op == '|' ? "|" :
                     op == '!' ? "!" : "~";
            if (eval)
                push_val(V_FUNC, intern(opname), 0);
            else
                push_nothing();
            lvkind = 0;
            return;
        }
        state_restore(oldsrc, st, ss);
    }
    base = vsp;
    nt = 0;
    parse_pair(eval);
    tk[nt] = lvkind; tn[nt] = lvname;
    tt[nt] = lvt; ta[nt] = lva; tb[nt] = lvb;
    tit[nt] = lvit; tia[nt] = livia; tib[nt] = livib;
    nt++;
    if (allow_tuple) {
        while (tok == ',' && nt < 6) {
            /* lookahead: comma then assign or
               another element; both handled by
               collecting, tuple built if no = */
            next_tok();
            skip_sep();
            if (tok == T_SEP || tok == T_EOF ||
                is_kw("end"))
                break;
            parse_pair(eval);
            tk[nt] = lvkind; tn[nt] = lvname;
            tt[nt] = lvt; ta[nt] = lva; tb[nt] = lvb;
            tit[nt] = lvit; tia[nt] = livia;
            tib[nt] = livib;
            nt++;
        }
    }
    op = tok;
    if (op == '=' || op == T_PLUSEQ ||
        op == T_MINUSEQ || op == T_MULEQ ||
        op == T_DIVEQ || op == T_MODEQ ||
        op == T_POWEQ) {
        int vt, va, vb;
        next_tok();
        skip_sep();
        if (op == '=') pending_err = 0;
        if (op != '=') {
            /* current value is on stack top */
            parse_assign(eval, 0);
            apply_binop(op == T_PLUSEQ ? '+' :
                        op == T_MINUSEQ ? '-' :
                        op == T_MULEQ ? '*' :
                        op == T_DIVEQ ? '/' :
                        op == T_MODEQ ? '%' : '^',
                        eval);
        } else {
            /* discard LHS values, parse RHS */
            vsp = base;
            parse_assign(eval, allow_tuple);
        }
        vt = vst[vsp - 1]; va = vsa[vsp - 1];
        vb = vsb[vsp - 1];
        if (nt == 1) {
            do_assign(tk[0], tn[0], tt[0], ta[0],
                      tb[0], tit[0], tia[0], tib[0],
                      vt, va, vb, eval);
        } else {
            /* destructure */
            if (eval && (vt == V_TUPLE || vt == V_ARR ||
                         vt == V_RANGE ||
                         vt == V_STR)) {
                for (i = 0; i < nt; i++) {
                    index_value(vt, va, vb, V_INT,
                                i + 1, 0, 1);
                    do_assign(tk[i], tn[i], tt[i],
                              ta[i], tb[i], tit[i],
                              tia[i], tib[i],
                              vst[vsp - 1],
                              vsa[vsp - 1],
                              vsb[vsp - 1], eval);
                    vsp--;
                }
            } else if (eval) {
                seterr("cannot destructure");
            }
        }
        assignmode = 0;
        lvkind = 0;
        return;
    }
    if (nt > 1) {
        if (eval) {
            int arr;
            arr = new_array(1);
            for (i = 0; i < nt; i++)
                arr_push(arr, vst[base + i],
                         vsa[base + i], vsb[base + i]);
            vsp = base;
            push_val(V_TUPLE, arr, 0);
        } else {
            vsp = base;
            push_nothing();
        }
        lvkind = 0;
    }
}
