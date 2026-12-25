/* tlua13.c - Tiny Lua statements */
#include "tlua.h"

static void exec_if(void)
{
    Val cond;
    int done;
    eat_kw("if");
    done = 0;
    for (;;) {
        if (done) {
            skip_expr();
            cond = *mknil();
        } else {
            cond = *parse_expr();
        }
        if (!eat_kw("then"))
            seterr("expected then");
        if (!done && truthy(&cond) && !eerr) {
            tl_exec_scoped_block();
            done = 1;
        } else {
            skip_block();
        }
        if (flow || eerr) {
            /* ep is wherever the branch stopped;
             * callers that resume (call_user)
             * restore ep themselves */
            return;
        }
        if (eat_kw("elseif"))
            continue;
        if (eat_kw("else")) {
            if (!done) {
                tl_exec_scoped_block();
                done = 1;
            } else {
                skip_block();
            }
            if (flow || eerr)
                return;
        }
        break;
    }
    if (!eat_kw("end"))
        seterr("expected end for if");
}
static void exec_while(void)
{
    char *condptr;
    char *bodyptr;
    Val cond;
    eat_kw("while");
    condptr = ep;
    for (;;) {
        ep = condptr;
        cond = *parse_expr();
        if (!eat_kw("do"))
            seterr("expected do");
        bodyptr = ep;
        if (eerr || !truthy(&cond)) {
            ep = bodyptr;
            skip_block();
            eat_kw("end");
            return;
        }
        tl_exec_scoped_block();
        if (flow == 1) {
            flow = 0;
            ep = bodyptr;
            skip_block();
            eat_kw("end");
            return;
        }
        if (flow || eerr)
            return;
    }
}
static void exec_repeat(void)
{
    char *bodyptr;
    Val cond;
    int snapshot;
    eat_kw("repeat");
    bodyptr = ep;
    for (;;) {
        ep = bodyptr;
        snapshot = nvar;
        exec_block();
        if (flow == 1) {
            flow = 0;
            tl_truncate_locals(snapshot);
            ep = bodyptr;
            skip_block();
            eat_kw("until");
            skip_expr();
            return;
        }
        if (flow || eerr) {
            tl_truncate_locals(snapshot);
            return;
        }
        if (!eat_kw("until"))
            seterr("expected until");
        /* until condition sees body locals */
        cond = *parse_expr();
        tl_truncate_locals(snapshot);
        if (eerr || truthy(&cond))
            return;
    }
}
static void exec_for(void)
{
    char name[NAMELEN];
    char names[3][NAMELEN];
    int nnames;
    eat_kw("for");
    read_name(name);
    skip_ws();
    if (*ep == '=' && ep[1] != '=') {
        Val a;
        Val b;
        Val s;
        char *bodyptr;
        int i;
        int stop;
        int step;
        int ok;
        ep++;
        a = *parse_expr();
        if (!eat_ch(','))
            seterr("expected , in numeric for");
        b = *parse_expr();
        s = *mkint(1);
        if (eat_ch(','))
            s = *parse_expr();
        if (!eat_kw("do"))
            seterr("expected do");
        bodyptr = ep;
        i = to_int(&a, &ok);
        stop = to_int(&b, &ok);
        step = to_int(&s, &ok);
        if (step == 0) {
            seterr("for step is zero");
            ep = bodyptr;
            skip_block();
            eat_kw("end");
            return;
        }
        while ((step > 0 && i <= stop) ||
               (step < 0 && i >= stop)) {
            int snapshot;
            Val iv;
            ep = bodyptr;
            snapshot = nvar;
            iv.t = T_INT;
            iv.n = i;
            iv.s = "";
            push_local(name, &iv);
            exec_block();
            tl_truncate_locals(snapshot);
            if (flow == 1) {
                flow = 0;
                ep = bodyptr;
                skip_block();
                eat_kw("end");
                return;
            }
            if (flow || eerr)
                return;
            i += step;
        }
        ep = bodyptr;
        skip_block();
        eat_kw("end");
        return;
    }
    /* generic for */
    nnames = 0;
    s_ncpy(names[0], name, NAMELEN);
    nnames = 1;
    while (eat_ch(',')) {
        if (nnames < 3) {
            read_name(names[nnames]);
            nnames++;
        } else {
            char tmp[NAMELEN];
            read_name(tmp);
        }
    }
    if (!eat_kw("in"))
        seterr("expected in in generic for");
    {
        Val vals[MAXARGS];
        Val f;
        Val state;
        Val ctl;
        char *bodyptr;
        int n;
        int i;
        n = parse_exprlist(vals, MAXARGS);
        f = n > 0 ? vals[0] : *mknil();
        state = n > 1 ? vals[1] : *mknil();
        ctl = n > 2 ? vals[2] : *mknil();
        if (!eat_kw("do"))
            seterr("expected do");
        bodyptr = ep;
        for (;;) {
            Val args[2];
            Val res[3];
            int snapshot;
            args[0] = state;
            args[1] = ctl;
            call_value(&f, args, 2);
            if (eerr || flow)
                return;
            if (mn == 0 || mvals[0].t == T_NIL) {
                ep = bodyptr;
                skip_block();
                eat_kw("end");
                return;
            }
            for (i = 0; i < 3; i++)
                res[i] = i < mn ? mvals[i] : *mknil();
            ctl = res[0];
            ep = bodyptr;
            snapshot = nvar;
            for (i = 0; i < nnames; i++)
                push_local(names[i], &res[i]);
            exec_block();
            tl_truncate_locals(snapshot);
            if (flow == 1) {
                flow = 0;
                ep = bodyptr;
                skip_block();
                eat_kw("end");
                return;
            }
            if (flow || eerr)
                return;
        }
    }
}
static void exec_local(void)
{
    char names[6][NAMELEN];
    int nnames;
    eat_kw("local");
    if (eat_kw("function")) {
        char name[NAMELEN];
        Val nilv;
        Val f;
        int i;
        read_name(name);
        nilv.t = T_NIL;
        nilv.n = 0;
        nilv.s = "";
        push_local(name, &nilv);
        f = *parse_function_tail();
        i = find_var(name, curframe);
        if (i >= 0)
            vval[i] = f;
        if (f.t == T_FUNC) {
            s_ncpy(fcapname[f.n], name, NAMELEN);
            fcapval[f.n] = f;
        }
        return;
    }
    nnames = 0;
    for (;;) {
        if (nnames < 6) {
            read_name(names[nnames]);
            nnames++;
        } else {
            char tmp[NAMELEN];
            read_name(tmp);
        }
        if (!eat_ch(','))
            break;
    }
    {
        Val vals[MAXARGS];
        int n;
        int i;
        n = 0;
        if (eat_ch('='))
            n = parse_exprlist(vals, MAXARGS);
        for (i = 0; i < nnames; i++) {
            Val v;
            v = i < n ? vals[i] : *mknil();
            push_local(names[i], &v);
            if (nnames == 1)
                tl_set_capture(&v, names[i]);
        }
    }
}
static void exec_function_stmt(void)
{
    Lv target;
    Val obj;
    int method;
    eat_kw("function");
    read_name(target.name);
    target.kind = 1;
    obj = *get_var(target.name);
    method = 0;
    for (;;) {
        skip_ws();
        if (*ep == '.' && ep[1] != '.') {
            char name[NAMELEN];
            ep++;
            read_name(name);
            target.kind = 2;
            target.tab = obj;
            target.key.t = T_STR;
            target.key.n = 0;
            target.key.s = pool_cstr(name);
            obj = *table_get(&target.tab, &target.key);
            continue;
        }
        if (*ep == ':') {
            char name[NAMELEN];
            ep++;
            read_name(name);
            target.kind = 2;
            target.tab = obj;
            target.key.t = T_STR;
            target.key.n = 0;
            target.key.s = pool_cstr(name);
            method = 1;
        }
        break;
    }
    {
        Val f;
        f = *parse_function_tail();
        if (method && f.t == T_FUNC) {
            /* prepend self to the parameter list */
            char buf[48];
            int i;
            s_ncpy(buf, "self", 48);
            if (fparams[f.n][0]) {
                int j;
                j = 4;
                buf[j] = ' ';
                j++;
                for (i = 0; fparams[f.n][i] && j < 46; i++) {
                    buf[j] = fparams[f.n][i];
                    j++;
                }
                buf[j] = 0;
            }
            s_ncpy(fparams[f.n], buf, 48);
        }
        tl_assign_lv(&target, &f);
        if (target.kind == 1)
            tl_set_capture(&f, target.name);
    }
}
static void exec_return(void)
{
    Val vals[MAXARGS];
    int n;
    int i;
    skip_ws();
    if (!*ep || *ep == ';' || peek_kw("end") ||
        peek_kw("else") || peek_kw("elseif") ||
        peek_kw("until")) {
        mn = 0;
    } else {
        n = parse_exprlist(vals, MAXARGS);
        mn = n;
        for (i = 0; i < n; i++)
            mvals[i] = vals[i];
    }
    eat_ch(';');
    flow = 3;
}
static void exec_assign_or_call(void)
{
    Lv targets[6];
    int nt;
    expr_call = 0;
    parse_suffixed();
    skip_ws();
    if (*ep == ',' ||
        (*ep == '=' && ep[1] != '=')) {
        Val vals[MAXARGS];
        int n;
        int i;
        nt = 0;
        targets[nt] = lv;
        nt++;
        while (eat_ch(',')) {
            expr_call = 0;
            parse_suffixed();
            if (nt < 6) {
                targets[nt] = lv;
                nt++;
            }
        }
        if (!eat_ch('='))
            seterr("expected = in assignment");
        n = parse_exprlist(vals, MAXARGS);
        for (i = 0; i < nt; i++) {
            Val v;
            v = i < n ? vals[i] : *mknil();
            tl_assign_lv(&targets[i], &v);
            if (nt == 1 && targets[i].kind == 1)
                tl_set_capture(&v, targets[i].name);
        }
        return;
    }
    if (!(lv.kind == 0 && expr_call))
        seterr("syntax error: expected assignment or call");
}
void exec_stmt(void)
{
    skip_ws();
    if (!*ep)
        return;
    if (*ep == ';') {
        ep++;
        return;
    }
    if (peek_kw("if")) {
        exec_if();
        return;
    }
    if (peek_kw("while")) {
        exec_while();
        return;
    }
    if (peek_kw("repeat")) {
        exec_repeat();
        return;
    }
    if (peek_kw("for")) {
        exec_for();
        return;
    }
    if (peek_kw("do")) {
        eat_kw("do");
        tl_exec_scoped_block();
        if (!flow && !eerr && !eat_kw("end"))
            seterr("expected end for do");
        return;
    }
    if (peek_kw("local")) {
        exec_local();
        return;
    }
    if (peek_kw("function")) {
        exec_function_stmt();
        return;
    }
    if (eat_kw("return")) {
        exec_return();
        return;
    }
    if (eat_kw("break")) {
        flow = 1;
        return;
    }
    exec_assign_or_call();
}
