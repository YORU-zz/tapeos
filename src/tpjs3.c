/* tpjs3.c - Tiny PocketJS statements/builtins */
#include "tpjs.h"

void skip_block(void)
{
    int d;
    skip_ws();
    if (*ep != '{') {
        skip_stmt();
        return;
    }
    d = 0;
    while (*ep) {
        if (*ep == '"' || *ep == '\'') {
            int q;
            q = *ep;
            ep++;
            while (*ep && *ep != q) {
                if (*ep == '\\' && ep[1])
                    ep++;
                ep++;
            }
            if (*ep)
                ep++;
            continue;
        }
        if (ep[0] == '/' && ep[1] == '/') {
            while (*ep && *ep != '\n')
                ep++;
            continue;
        }
        if (*ep == '{')
            d++;
        else if (*ep == '}') {
            d--;
            ep++;
            if (d == 0)
                return;
            continue;
        }
        ep++;
    }
}
void skip_stmt(void)
{
    int d;
    skip_ws();
    if (*ep == '{') {
        skip_block();
        return;
    }
    if (peek_tok("if")) {
        eat("if");
        eat("(");
        d = 1;
        while (*ep && d > 0) {
            if (*ep == '(')
                d++;
            else if (*ep == ')')
                d--;
            ep++;
        }
        skip_stmt();
        if (peek_tok("else")) {
            eat("else");
            skip_stmt();
        }
        return;
    }
    d = 0;
    while (*ep) {
        if (*ep == '"' || *ep == '\'') {
            int q;
            q = *ep;
            ep++;
            while (*ep && *ep != q) {
                if (*ep == '\\' && ep[1])
                    ep++;
                ep++;
            }
            if (*ep)
                ep++;
            continue;
        }
        if (*ep == '(' || *ep == '[')
            d++;
        else if (*ep == ')' || *ep == ']')
            d--;
        else if (*ep == '{' && d == 0) {
            skip_block();
            return;
        } else if (*ep == ';' && d == 0) {
            ep++;
            return;
        } else if (*ep == '}' && d == 0)
            return;
        ep++;
    }
}
static void exec_body_or_stmt(void)
{
    skip_ws();
    if (*ep == '{')
        exec_block();
    else
        exec_stmt();
}
void exec_block(void)
{
    eat("{");
    skip_ws();
    while (*ep && *ep != '}' && !flow && !eerr) {
        exec_stmt();
        skip_ws();
    }
    if (flow || eerr) {
        /* skip to matching close */
        int d;
        d = 1;
        while (*ep && d > 0) {
            if (*ep == '{')
                d++;
            else if (*ep == '}')
                d--;
            ep++;
        }
        return;
    }
    eat("}");
}
static void declare_vars(void)
{
    char name[NAMELEN];
    Val *v;
    for (;;) {
        read_name(name);
        skip_ws();
        if (*ep == '=' && ep[1] != '=') {
            ep++;
            v = parse_assign();
            set_var(name, v);
        } else {
            v = mkundef();
            set_var(name, v);
        }
        if (!eat(","))
            return;
    }
}
static void define_func(void)
{
    char name[NAMELEN];
    int i;
    int j;
    eat("function");
    read_name(name);
    skip_ws();
    i = find_func(name);
    if (i < 0) {
        if (nfunc >= MAXFUNC) {
            seterr("too many functions");
            skip_stmt();
            return;
        }
        i = nfunc;
        nfunc++;
        s_ncpy(fname[i], name, NAMELEN);
    }
    /* params: pointer into the source text
       (call_body stops at ')') */
    fparams[i] = "";
    if (eat("(")) {
        fparams[i] = ep;
        while (*ep && *ep != ')')
            ep++;
        eat(")");
    }
    skip_ws();
    fbody[i] = ep;
    skip_block();
}
Val *call_body(char *params, char *body,
               Val *args, int nargs,
               Val *thisval)
{
    char *save_ep;
    int save_frame;
    int save_flow;
    char *p;
    char name[NAMELEN];
    int i;
    int j;
    Val *r;
    if (depth >= 12) {
        seterr("recursion too deep");
        return mkundef();
    }
    save_ep = ep;
    save_frame = curframe;
    save_flow = flow;
    nextframe++;
    curframe = nextframe;
    depth++;
    if (thisval)
        set_var("this", thisval);
    /* bind params */
    p = params;
    i = 0;
    while (*p && *p != ')') {
        while (*p == ' ' || *p == ',')
            p++;
        if (!*p)
            break;
        j = 0;
        while (is_name_char(*p & 255) &&
               j < NAMELEN - 1) {
            name[j] = *p;
            j++;
            p++;
        }
        name[j] = 0;
        if (i < nargs)
            set_var(name, &args[i]);
        else {
            Val u;
            u = *mkundef();
            set_var(name, &u);
        }
        i++;
    }
    ep = body;
    flow = 0;
    retval = *mkundef();
    exec_block();
    if (flow == 3)
        r = mk(retval.t, retval.n, retval.s);
    else if (flow == 4)
        r = mkundef();
    else
        r = mkundef();
    if (flow != 4)
        flow = save_flow;
    /* reclaim this frame's variables */
    {
        int w;
        w = 0;
        for (i = 0; i < nvar; i++) {
            if (vframe[i] != curframe) {
                if (w != i) {
                    s_cpy(vname[w], vname[i]);
                    vval[w] = vval[i];
                    vframe[w] = vframe[i];
                }
                w++;
            }
        }
        nvar = w;
    }
    depth--;
    curframe = save_frame;
    ep = save_ep;
    return r;
}
Val *call_user(int fi, Val *args, int nargs)
{
    return call_body(fparams[fi], fbody[fi],
                     args, nargs, 0);
}
static void define_class(void)
{
    char name[NAMELEN];
    int ci;
    eat("class");
    read_name(name);
    ci = find_class(name);
    if (ci < 0) {
        if (nclass >= MAXCLASS) {
            seterr("too many classes");
            skip_block();
            return;
        }
        ci = nclass;
        nclass++;
        s_ncpy(cname[ci], name, NAMELEN);
        cparams[ci] = "";
        cbody[ci] = 0;
        cparent[ci] = -1;
    }
    if (peek_tok("extends")) {
        char pname[NAMELEN];
        eat("extends");
        read_name(pname);
        cparent[ci] = find_class(pname);
    }
    skip_ws();
    if (*ep != '{') {
        seterr("class body expected");
        return;
    }
    ep++;
    for (;;) {
        char mname2[NAMELEN];
        skip_ws();
        if (*ep == '}' || *ep == 0) {
            if (*ep == '}')
                ep++;
            break;
        }
        if (*ep == ';') {
            ep++;
            continue;
        }
        read_name(mname2);
        skip_ws();
        if (s_eq(mname2, "constructor")) {
            cparams[ci] = "";
            if (eat("(")) {
                cparams[ci] = ep;
                while (*ep && *ep != ')')
                    ep++;
                eat(")");
            }
            skip_ws();
            cbody[ci] = ep;
            skip_block();
        } else if (mname2[0]) {
            int mi;
            int j;
            mi = -1;
            {
                int i;
                for (i = 0; i < nmethod; i++)
                    if (mclass[i] == ci &&
                        s_eq(mname[i], mname2))
                        mi = i;
            }
            if (mi < 0 && nmethod < MAXMETHOD) {
                mi = nmethod;
                nmethod++;
                mclass[mi] = ci;
                s_ncpy(mname[mi], mname2,
                       NAMELEN);
            }
            if (mi >= 0)
                mparams[mi] = "";
            if (eat("(")) {
                if (mi >= 0)
                    mparams[mi] = ep;
                while (*ep && *ep != ')')
                    ep++;
                eat(")");
            }
            if (mi >= 0) {
                skip_ws();
                mbody[mi] = ep;
            }
            skip_block();
        } else
            ep++;
    }
}
static void exec_if(void)
{
    Val *c;
    eat("if");
    eat("(");
    c = parse_assign();
    eat(")");
    if (truthy(c)) {
        exec_body_or_stmt();
        if (peek_tok("else")) {
            eat("else");
            skip_stmt();
        }
    } else {
        skip_stmt();
        if (peek_tok("else")) {
            eat("else");
            exec_body_or_stmt();
        }
    }
}
static void exec_while(void)
{
    char *cond;
    char *body;
    Val *c;
    eat("while");
    skip_ws();
    cond = ep;
    for (;;) {
        ep = cond;
        eat("(");
        c = parse_assign();
        eat(")");
        body = ep;
        if (!truthy(c) || eerr) {
            ep = body;
            skip_stmt();
            return;
        }
        exec_body_or_stmt();
        if (flow == 1) {
            flow = 0;
            return;
        }
        if (flow == 2) {
            flow = 0;
            continue;
        }
        if (flow)
            return;
    }
}
static void exec_for(void)
{
    char *init;
    char *cond;
    char *step;
    char *body;
    Val *c;
    char name[NAMELEN];
    char *save;
    eat("for");
    eat("(");
    skip_ws();
    /* for-of: let x of expr / x of expr */
    save = ep;
    if (peek_tok("let") || peek_tok("const") ||
        peek_tok("var")) {
        if (!eat("let") && !eat("const"))
            eat("var");
    }
    skip_ws();
    if (is_name_start(*ep & 255)) {
        read_name(name);
        if (peek_tok("in")) {
            Val *obj;
            char *body;
            int oi;
            int i;
            eat("in");
            obj = parse_assign();
            eat(")");
            body = ep;
            if (obj->t == T_OBJ) {
                oi = obj->n;
                for (i = 0; i < onprop[oi];
                     i++) {
                    Val v;
                    v = *mk(T_STR, 0,
                            pool_str(
                              okey[oi][i],
                              s_len(
                                okey[oi][i])));
                    set_var(name, &v);
                    ep = body;
                    exec_body_or_stmt();
                    if (flow == 1) {
                        flow = 0;
                        break;
                    }
                    if (flow == 2) {
                        flow = 0;
                        continue;
                    }
                    if (flow)
                        return;
                }
            }
            ep = body;
            skip_stmt();
            return;
        }
        if (peek_tok("of")) {
            Val *arr;
            int i;
            int ai;
            eat("of");
            arr = parse_assign();
            eat(")");
            body = ep;
            if (arr->t == T_ARR) {
                ai = arr->n;
                for (i = 0; i < alen[ai]; i++) {
                    set_var(name,
                            &aitems[ai][i]);
                    ep = body;
                    exec_body_or_stmt();
                    if (flow == 1) {
                        flow = 0;
                        break;
                    }
                    if (flow == 2) {
                        flow = 0;
                        continue;
                    }
                    if (flow)
                        return;
                }
            } else if (arr->t == T_STR) {
                char b[2];
                Val v;
                for (i = 0; arr->s[i]; i++) {
                    b[0] = arr->s[i];
                    b[1] = 0;
                    v = *mk(T_STR, 0,
                            pool_str(b, 1));
                    set_var(name, &v);
                    ep = body;
                    exec_body_or_stmt();
                    if (flow == 1) {
                        flow = 0;
                        break;
                    }
                    if (flow == 2) {
                        flow = 0;
                        continue;
                    }
                    if (flow)
                        return;
                }
            } else {
                ep = body;
                skip_stmt();
            }
            /* move past body */
            ep = body;
            skip_stmt();
            return;
        }
    }
    ep = save;
    init = ep;
    /* init */
    if (!eat(";")) {
        if (peek_tok("let") || peek_tok("const") ||
            peek_tok("var")) {
            if (!eat("let") && !eat("const"))
                eat("var");
            declare_vars();
        } else
            parse_assign();
        eat(";");
    }
    cond = ep;
    /* find step/body by scanning */
    {
        int d;
        d = 0;
        while (*ep) {
            if (*ep == '(' || *ep == '[')
                d++;
            else if (*ep == ')' && d == 0)
                break;
            else if (*ep == ')' || *ep == ']')
                d--;
            else if (*ep == ';' && d == 0)
                break;
            ep++;
        }
    }
    if (*ep == ';')
        ep++;
    step = ep;
    {
        int d;
        d = 0;
        while (*ep) {
            if (*ep == '(' || *ep == '[')
                d++;
            else if (*ep == ')' && d == 0)
                break;
            else if (*ep == ')' || *ep == ']')
                d--;
            ep++;
        }
    }
    eat(")");
    body = ep;
    for (;;) {
        ep = cond;
        skip_ws();
        if (*ep == ';') {
            c = mk(T_BOOL, 1, "");
        } else
            c = parse_assign();
        if (!truthy(c) || eerr)
            break;
        ep = body;
        exec_body_or_stmt();
        if (flow == 1) {
            flow = 0;
            break;
        }
        if (flow == 2)
            flow = 0;
        else if (flow)
            return;
        ep = step;
        skip_ws();
        if (*ep != ')')
            parse_assign();
    }
    ep = body;
    skip_stmt();
}
void exec_stmt(void)
{
    Val *v;
    skip_ws();
    if (!*ep || *ep == '}')
        return;
    if (eat(";"))
        return;
    if (*ep == '{') {
        exec_block();
        return;
    }
    if (peek_tok("let") || peek_tok("const") ||
        peek_tok("var")) {
        if (!eat("let") && !eat("const"))
            eat("var");
        declare_vars();
        eat(";");
        return;
    }
    if (peek_tok("function")) {
        define_func();
        return;
    }
    if (peek_tok("class")) {
        define_class();
        return;
    }
    if (peek_tok("if")) {
        exec_if();
        return;
    }
    if (peek_tok("while")) {
        exec_while();
        return;
    }
    if (peek_tok("for")) {
        exec_for();
        return;
    }
    if (peek_tok("return")) {
        eat("return");
        skip_ws();
        if (*ep == ';' || *ep == '}' || !*ep)
            retval = *mkundef();
        else {
            v = parse_assign();
            retval = *v;
        }
        eat(";");
        flow = 3;
        return;
    }
    if (peek_tok("break")) {
        eat("break");
        eat(";");
        flow = 1;
        return;
    }
    if (peek_tok("continue")) {
        eat("continue");
        eat(";");
        flow = 2;
        return;
    }
    parse_assign();
    eat(";");
}
