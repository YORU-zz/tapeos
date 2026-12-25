/* tlua9.c - Tiny Lua table ctor/function tail */
#include "tlua.h"

Val *tl_table_ctor(void)
{
    Val tab;
    int pos;
    tab.t = T_TABLE;
    tab.n = new_table();
    tab.s = "";
    pos = 1;
    eat_ch('{');
    for (;;) {
        skip_ws();
        if (eat_ch('}'))
            return mk(tab.t, tab.n, tab.s);
        if (*ep == '[' && ep[1] != '[') {
            Val k;
            Val v;
            ep++;
            k = *parse_expr();
            if (!eat_ch(']'))
                seterr("expected ] in table constructor");
            if (!eat_ch('='))
                seterr("expected = in table constructor");
            v = *parse_expr();
            table_set(&tab, &k, &v);
        } else if (is_name_start(*ep & 255)) {
            char *save;
            char name[NAMELEN];
            save = ep;
            read_name(name);
            skip_ws();
            if (*ep == '=' && ep[1] != '=') {
                Val k;
                Val v;
                ep++;
                k.t = T_STR;
                k.n = 0;
                k.s = pool_cstr(name);
                v = *parse_expr();
                table_set(&tab, &k, &v);
            } else {
                Val v;
                int i;
                ep = save;
                expr_call = 0;
                v = *parse_expr();
                skip_ws();
                if (*ep == '}' && expr_call && mn > 0) {
                    for (i = 0; i < mn; i++) {
                        Val k;
                        k.t = T_INT;
                        k.n = pos;
                        k.s = "";
                        pos++;
                        table_set(&tab, &k, &mvals[i]);
                    }
                } else {
                    Val k;
                    k.t = T_INT;
                    k.n = pos;
                    k.s = "";
                    pos++;
                    table_set(&tab, &k, &v);
                }
            }
        } else {
            Val v;
            int i;
            expr_call = 0;
            v = *parse_expr();
            skip_ws();
            if (*ep == '}' && expr_call && mn > 0) {
                for (i = 0; i < mn; i++) {
                    Val k;
                    k.t = T_INT;
                    k.n = pos;
                    k.s = "";
                    pos++;
                    table_set(&tab, &k, &mvals[i]);
                }
            } else {
                Val k;
                k.t = T_INT;
                k.n = pos;
                k.s = "";
                pos++;
                table_set(&tab, &k, &v);
            }
        }
        skip_ws();
        if (*ep == ',' || *ep == ';') {
            ep++;
            continue;
        }
        if (eat_ch('}'))
            return mk(tab.t, tab.n, tab.s);
        seterr("expected , or } in table constructor");
        return mk(tab.t, tab.n, tab.s);
    }
}
/* after 'function': ( params ) body end */
Val *parse_function_tail(void)
{
    char params[48];
    int pi;
    int vararg;
    int fi;
    Val r;
    pi = 0;
    vararg = 0;
    params[0] = 0;
    if (!eat_ch('('))
        seterr("expected ( in function definition");
    for (;;) {
        skip_ws();
        if (eat_ch(')'))
            break;
        if (ep[0] == '.' && ep[1] == '.' && ep[2] == '.') {
            ep += 3;
            vararg = 1;
        } else {
            char name[NAMELEN];
            int i;
            read_name(name);
            if (pi > 0 && pi < 46) {
                params[pi] = ' ';
                pi++;
            }
            for (i = 0; name[i] && pi < 46; i++) {
                params[pi] = name[i];
                pi++;
            }
            params[pi] = 0;
        }
        skip_ws();
        if (*ep == ',') {
            ep++;
            continue;
        }
        if (eat_ch(')'))
            break;
        seterr("bad parameter list");
        break;
    }
    fi = make_func(params, ep, vararg);
    skip_to_end();
    r.t = T_FUNC;
    r.n = fi;
    r.s = "";
    return mk(r.t, r.n, r.s);
}
