/* tlua3.c - Tiny Lua statements and calls */
#include "tlua.h"

int make_func(char *params, char *body, int vararg)
{
    int i;
    for (i = 0; i < nfunc; i++) {
        if (fbody[i] == body) {
            s_ncpy(fparams[i], params, 48);
            fvararg[i] = vararg;
            return i;
        }
    }
    if (nfunc >= MAXFUNC) {
        seterr("too many functions");
        return 0;
    }
    i = nfunc;
    nfunc++;
    s_ncpy(fparams[i], params, 48);
    fbody[i] = body;
    fvararg[i] = vararg;
    fcapname[i][0] = 0;
    fcapval[i].t = T_NIL;
    fcapval[i].n = 0;
    fcapval[i].s = "";
    return i;
}
/* scan a block body.  init_end=1: ep is inside
 * a block whose matching end is consumed.
 * init_end=0: stop before the matching
 * else/elseif/end/until at this level. */
static void scan_block(int init_end)
{
    char kind[32];
    char expdo[32];
    int sp;
    char name[NAMELEN];
    char *tok;
    sp = 0;
    if (init_end) {
        kind[0] = 'E';
        expdo[0] = 0;
        sp = 1;
    }
    for (;;) {
        skip_ws();
        if (!*ep)
            return;
        tok = ep;
        if (*ep == '"' || *ep == '\'' ||
            (ep[0] == '[' && ep[1] == '[')) {
            skip_string_raw();
            continue;
        }
        if (ep[0] == '-' && ep[1] == '-') {
            skip_ws();
            continue;
        }
        if (is_name_start(*ep & 255)) {
            read_name(name);
            if (s_eq(name, "function") ||
                s_eq(name, "if")) {
                if (sp < 32) {
                    kind[sp] = 'E';
                    expdo[sp] = 0;
                    sp++;
                }
            } else if (s_eq(name, "for") ||
                       s_eq(name, "while")) {
                if (sp < 32) {
                    kind[sp] = 'E';
                    expdo[sp] = 1;
                    sp++;
                }
            } else if (s_eq(name, "do")) {
                if (sp > 0 && expdo[sp-1]) {
                    expdo[sp-1] = 0;
                } else if (sp < 32) {
                    kind[sp] = 'E';
                    expdo[sp] = 0;
                    sp++;
                }
            } else if (s_eq(name, "repeat")) {
                if (sp < 32) {
                    kind[sp] = 'U';
                    expdo[sp] = 0;
                    sp++;
                }
            } else if (s_eq(name, "end") ||
                       s_eq(name, "until")) {
                if (sp == 0) {
                    ep = tok;
                    return;
                }
                sp--;
                if (sp == 0 && init_end)
                    return;
            } else if ((s_eq(name, "else") ||
                        s_eq(name, "elseif")) &&
                       sp == 0 && !init_end) {
                ep = tok;
                return;
            }
            continue;
        }
        ep++;
    }
}
void skip_block(void)
{
    scan_block(0);
}
void skip_to_end(void)
{
    scan_block(1);
}
void tl_truncate_locals(int snapshot)
{
    int i;
    int w;
    w = snapshot;
    for (i = snapshot; i < nvar; i++) {
        if (!vlocal[i]) {
            if (w != i) {
                s_ncpy(vname[w], vname[i], NAMELEN);
                vval[w] = vval[i];
                vframe[w] = vframe[i];
                vlocal[w] = vlocal[i];
            }
            w++;
        }
    }
    nvar = w;
}
void tl_exec_scoped_block(void)
{
    int snapshot;
    snapshot = nvar;
    exec_block();
    tl_truncate_locals(snapshot);
}
void exec_block(void)
{
    for (;;) {
        skip_ws();
        if (!*ep || flow || eerr)
            return;
        if (peek_kw("end") || peek_kw("else") ||
            peek_kw("elseif") || peek_kw("until"))
            return;
        exec_stmt();
    }
}
static Val *call_user(int fi, Val *args, int nargs)
{
    char *save_ep;
    int save_frame;
    int snapshot;
    int save_vabase;
    int save_van;
    int nparam;
    int i;
    char *p;
    if (depth >= MAXDEPTH) {
        seterr("stack overflow");
        mn = 0;
        return mknil();
    }
    save_ep = ep;
    save_frame = curframe;
    snapshot = nvar;
    save_vabase = vabase;
    save_van = van;
    depth++;
    nextframe++;
    curframe = nextframe;
    if (fcapname[fi][0])
        push_local(fcapname[fi], &fcapval[fi]);
    /* bind parameters from the space list */
    nparam = 0;
    p = fparams[fi];
    while (*p) {
        char name[NAMELEN];
        int j;
        while (*p == ' ')
            p++;
        if (!*p)
            break;
        j = 0;
        while (*p && *p != ' ') {
            if (j < NAMELEN - 1) {
                name[j] = *p;
                j++;
            }
            p++;
        }
        name[j] = 0;
        if (nparam < nargs)
            push_local(name, &args[nparam]);
        else {
            Val nilv;
            nilv.t = T_NIL;
            nilv.n = 0;
            nilv.s = "";
            push_local(name, &nilv);
        }
        nparam++;
    }
    vabase = save_vabase + save_van;
    van = 0;
    if (fvararg[fi]) {
        for (i = nparam; i < nargs; i++) {
            if (vabase + van < 32) {
                vastack[vabase + van] = args[i];
                van++;
            }
        }
    }
    mn = 0;
    ep = fbody[fi];
    exec_block();
    if (flow == 3) {
        flow = 0;
    } else if (flow == 1) {
        flow = 0;
        mn = 0;
        seterr("break outside loop");
    } else if (flow != 4) {
        mn = 0;
    }
    if (eerr)
        mn = 0;
    tl_truncate_locals(snapshot);
    curframe = save_frame;
    ep = save_ep;
    vabase = save_vabase;
    van = save_van;
    depth--;
    if (mn > 0)
        return mk(mvals[0].t, mvals[0].n, mvals[0].s);
    return mknil();
}
Val *call_value(Val *f, Val *args, int nargs)
{
    if (f->t == T_FUNC)
        return call_user(f->n, args, nargs);
    if (f->t == T_BUILTIN) {
        mn = 0;
        return builtin_call(f->n, args, nargs);
    }
    seterr("attempt to call a non-function value");
    mn = 0;
    return mknil();
}
void tl_set_capture(Val *v, char *name)
{
    if (v->t == T_FUNC && !fcapname[v->n][0]) {
        s_ncpy(fcapname[v->n], name, NAMELEN);
        fcapval[v->n] = *v;
    }
}
void tl_assign_lv(Lv *t, Val *v)
{
    if (t->kind == 1)
        set_var(t->name, v);
    else if (t->kind == 2)
        table_set(&t->tab, &t->key, v);
    else
        seterr("cannot assign to this expression");
}
