/* tlucid4.c - Tiny Lucid evaluator.
 * Demand-driven (eduction) semantics are
 * documented at the top of tlucid.c. */
#include "tlucid.h"

/* bindings: a definition instance.  bnode is
 * the body expression (var/param) or function
 * body; benv its defining environment;
 * bparams the parameter list node (fun). */
static char bkind[MAXBIND];
static int bname[MAXBIND], bnode[MAXBIND];
static int benv[MAXBIND], bparams[MAXBIND];
static int nbind;
/* environment cells: name -> binding chain */
static int ename[MAXENV], ebind[MAXENV];
static int enext[MAXENV], nenv;
static int genv;
/* memo: (binding, time) -> value, state
 * 1 = computing (circular-demand check),
 * 2 = done */
static int mbind[MAXMEMO], mtime[MAXMEMO];
static int mval[MAXMEMO];
static char mstate[MAXMEMO];
static int nmemo;
static int depth;

static int newbind(int kind, int name, int node,
                   int env, int params)
{
    int i;
    if (nbind >= MAXBIND) {
        seterr("binding pool full");
        return 0;
    }
    i = nbind++;
    bkind[i] = (char)kind;
    bname[i] = name; bnode[i] = node;
    benv[i] = env; bparams[i] = params;
    return i;
}
static int env_push(int name, int bind, int env)
{
    int i;
    if (nenv >= MAXENV) {
        seterr("environment pool full");
        return env;
    }
    i = nenv++;
    ename[i] = name; ebind[i] = bind;
    enext[i] = env;
    return i;
}
static int env_lookup(int env, int name)
{
    while (env >= 0) {
        if (ename[env] == name) return ebind[env];
        env = enext[env];
    }
    return -1;
}
void memo_clear(void) { nmemo = 0; }
void tlucid_init(void)
{
    int b;
    err = 0; errline = 0; errmsg = 0;
    nname = 0; nstr = 0; strpool_used = 0;
    nnode = 0; nbind = 0; nenv = 0;
    nmemo = 0; depth = 0; quit_flag = 0;
    nargvals = 0;
    genv = -1;
    /* predefined input stream: args[t] is the
     * t-th extra command-line integer, 0 past
     * the end */
    b = newbind(B_ARGS, intern_name("args", 4),
                -1, -1, -1);
    genv = env_push(bname[b], b, genv);
}
static int wrap16(int v)
{
    v = v & 65535;
    if (v >= 32768) v -= 65536;
    return v;
}
static int demand_bind(int bind, int t)
{
    int i, v;
    if (bkind[bind] == B_ARGS)
        return t < nargvals ? argvals[t] : 0;
    for (i = 0; i < nmemo; i++) {
        if (mbind[i] == bind && mtime[i] == t) {
            if (mstate[i] == 1) {
                seterr("circular demand");
                return 0;
            }
            return mval[i];
        }
    }
    if (nmemo >= MAXMEMO) {
        /* memo full: compute unmemoised, but
         * circular demands then hit the depth
         * guard instead */
        return eval(bnode[bind], benv[bind], t);
    }
    i = nmemo++;
    mbind[i] = bind; mtime[i] = t;
    mstate[i] = 1; mval[i] = 0;
    v = eval(bnode[bind], benv[bind], t);
    mstate[i] = 2; mval[i] = v;
    return v;
}
/* instantiate a definition list (where clause
 * or globals) over env; returns the extended
 * environment.  All bindings are created
 * before any body is demanded, so equations
 * are mutually recursive and order-free. */
static int instantiate(int defs, int env)
{
    int d, e, b;
    e = env;
    for (d = defs; d >= 0; d = nnext[d]) {
        b = newbind(nc[d] != -1 ? B_FUN : B_VAR,
                    na[d], nb[d], env, nc[d]);
        e = env_push(na[d], b, e);
    }
    /* point every new binding at the full
     * extended environment */
    {
        int cell;
        cell = e;
        while (cell >= 0 && cell != env) {
            benv[ebind[cell]] = e;
            cell = enext[cell];
        }
    }
    return e;
}
static int call_fun(int node, int env, int t)
{
    int name, bind, args, params, e, b, v, x, y;
    name = na[node];
    bind = env_lookup(env, name);
    args = nb[node];
    if (bind < 0 || bkind[bind] != B_FUN) {
        /* pointwise builtins */
        if (s_eq(namebuf[name], "abs") &&
            args >= 0 && nnext[args] < 0) {
            v = eval(na[args], env, t);
            if (err) return 0;
            return v < 0 ? wrap16(-v) : v;
        }
        if ((s_eq(namebuf[name], "min") ||
             s_eq(namebuf[name], "max")) &&
            args >= 0 && nnext[args] >= 0 &&
            nnext[nnext[args]] < 0) {
            x = eval(na[args], env, t);
            y = eval(na[nnext[args]], env, t);
            if (err) return 0;
            if (namebuf[name][1] == 'i')
                return x < y ? x : y;
            return x > y ? x : y;
        }
        seterr("undefined function");
        return 0;
    }
    /* parameters are stream closures: each is
     * demanded at whatever time the body asks */
    e = benv[bind];
    params = bparams[bind];
    while (params >= 0 && args >= 0) {
        b = newbind(B_PARAM, na[params],
                    na[args], env, -1);
        e = env_push(na[params], b, e);
        params = nnext[params];
        args = nnext[args];
    }
    if (params >= 0 || args >= 0) {
        seterr("wrong number of arguments");
        return 0;
    }
    return eval(bnode[bind], e, t);
}
static int eval_bin(int node, int env, int t)
{
    int op, x, y, s, k;
    op = na[node];
    if (op == OP_FBY) {
        if (t == 0) return eval(nb[node], env, 0);
        return eval(nc[node], env, t - 1);
    }
    if (op == OP_ASA) {
        for (s = 0; s < SCANMAX; s++) {
            if (eval(nc[node], env, s)) {
                if (err) return 0;
                return eval(nb[node], env, s);
            }
            if (err) return 0;
        }
        seterr("asa: condition never true");
        return 0;
    }
    if (op == OP_UPON) {
        k = 0;
        for (s = 0; s < t; s++) {
            if (eval(nc[node], env, s)) k++;
            if (err) return 0;
        }
        return eval(nb[node], env, k);
    }
    if (op == OP_WVR) {
        k = -1;
        for (s = 0; s < SCANMAX; s++) {
            if (eval(nc[node], env, s)) {
                k++;
                if (k == t)
                    return eval(nb[node], env, s);
            }
            if (err) return 0;
        }
        seterr("wvr: not enough true values");
        return 0;
    }
    x = eval(nb[node], env, t);
    if (err) return 0;
    if (op == OP_AND && !x) return 0;
    if (op == OP_OR && x) return 1;
    y = eval(nc[node], env, t);
    if (err) return 0;
    if (op == OP_ADD) return wrap16(x + y);
    if (op == OP_SUB) return wrap16(x - y);
    if (op == OP_MUL) return wrap16(x * y);
    if (op == OP_DIV || op == OP_MOD) {
        if (y == 0) {
            seterr("division by zero");
            return 0;
        }
        if (op == OP_DIV) return wrap16(x / y);
        return wrap16(x % y);
    }
    if (op == OP_EQ) return x == y;
    if (op == OP_NE) return x != y;
    if (op == OP_LT) return x < y;
    if (op == OP_LE) return x <= y;
    if (op == OP_GT) return x > y;
    if (op == OP_GE) return x >= y;
    if (op == OP_AND) return y != 0;
    if (op == OP_OR) return y != 0;
    seterr("bad operator");
    return 0;
}
int eval(int node, int env, int t)
{
    int v, bind;
    if (err) return 0;
    if (t < 0 || t > 4096) {
        seterr("time index out of range");
        return 0;
    }
    if (++depth > 160) {
        depth--;
        seterr("demand too deep");
        return 0;
    }
    v = 0;
    if (ntype[node] == N_NUM) {
        v = na[node];
    } else if (ntype[node] == N_STR) {
        seterr("string is not a stream");
    } else if (ntype[node] == N_VAR) {
        bind = env_lookup(env, na[node]);
        if (bind < 0) seterr("undefined variable");
        else if (bkind[bind] == B_FUN)
            seterr("function used as variable");
        else v = demand_bind(bind, t);
    } else if (ntype[node] == N_UN) {
        if (na[node] == U_FIRST)
            v = eval(nb[node], env, 0);
        else if (na[node] == U_NEXT)
            v = eval(nb[node], env, t + 1);
        else if (na[node] == U_CURRENT)
            v = eval(nb[node], env, t);
        else if (na[node] == U_NEG)
            v = wrap16(-eval(nb[node], env, t));
        else if (na[node] == U_NOT)
            v = !eval(nb[node], env, t);
    } else if (ntype[node] == N_BIN) {
        v = eval_bin(node, env, t);
    } else if (ntype[node] == N_IF) {
        if (eval(na[node], env, t))
            v = eval(nb[node], env, t);
        else if (!err)
            v = eval(nc[node], env, t);
    } else if (ntype[node] == N_CALL) {
        v = call_fun(node, env, t);
    } else if (ntype[node] == N_WHERE) {
        v = eval(na[node],
                 instantiate(nb[node], env), t);
    } else {
        seterr("bad expression");
    }
    depth--;
    return err ? 0 : v;
}
/* Register global definitions first (equation
 * order does not matter), then run show/print
 * statements in order.  Redefinition replaces
 * the old binding and clears the memo. */
static void register_defs(int stmts)
{
    int s, bind;
    for (s = stmts; s >= 0; s = nnext[s]) {
        if (ntype[s] != N_DEF) continue;
        bind = env_lookup(genv, na[s]);
        if (bind >= 0 && bkind[bind] != B_ARGS) {
            bkind[bind] = (char)(nc[s] != -1 ?
                                 B_FUN : B_VAR);
            bnode[bind] = nb[s];
            bparams[bind] = nc[s];
            benv[bind] = genv;
        } else {
            bind = newbind(nc[s] != -1 ? B_FUN :
                           B_VAR,
                           na[s], nb[s], genv, nc[s]);
            genv = env_push(na[s], bind, genv);
            /* existing globals see the new
             * definition too (order-free) */
            {
                int cell;
                for (cell = genv; cell >= 0;
                     cell = enext[cell])
                    if (bkind[ebind[cell]] != B_ARGS)
                        benv[ebind[cell]] = genv;
            }
        }
        memo_clear();
    }
}
static int do_show(int s, int isshow)
{
    int count, i, v;
    if (nc[s] >= 0) {
        out_s(strpool + strtab[nc[s]]);
        out_s(isshow ? ": " : " ");
    }
    if (ntype[na[s]] == N_STR) {
        out_s(strpool + strtab[na[na[s]]]);
        out_s("\r\n");
        return 0;
    }
    count = isshow ? 10 : 1;
    if (nb[s] >= 0) {
        count = eval(nb[s], genv, 0);
        if (err) return 1;
    }
    if (count < 1 || count > SHOWMAX) {
        seterr("show count out of range");
        return 1;
    }
    for (i = 0; i < count; i++) {
        v = eval(na[s], genv, i);
        if (err) return 1;
        if (i > 0) out_s(" ");
        out_n(v);
    }
    out_s("\r\n");
    return 0;
}
int run_program(int stmts)
{
    int s;
    register_defs(stmts);
    for (s = stmts; s >= 0; s = nnext[s]) {
        if (ntype[s] == N_SHOW) {
            if (do_show(s, 1)) return 1;
        } else if (ntype[s] == N_PRINT) {
            if (do_show(s, 0)) return 1;
        } else if (ntype[s] == N_QUIT) {
            quit_flag = 1;
        }
    }
    return err ? 1 : 0;
}
