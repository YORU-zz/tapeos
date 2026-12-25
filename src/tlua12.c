/* tlua12.c - Tiny Lua core builtins 2 */
#include "tlua.h"
#define B_ERROR 10
#define B_ASSERT 11
#define B_PCALL 12
#define B_RAWGET 13
#define B_RAWSET 14
#define B_RAWEQUAL 15
#define B_LOADSTRING 16
#define B_OS_EXIT 161
#define B_IO_WRITE 171
#define B_IO_READ 172

Val *tl_core2_builtin(int code, Val *args, int nargs)
{
    char buf[128];
    int i;
    int j;
    int n;
    if (code == B_ERROR) {
        if (nargs >= 1 && args[0].t == T_STR)
            tl_set_error(args[0].s);
        else if (nargs >= 1) {
            val_str(&args[0], buf, 128);
            tl_set_error(buf);
        } else
            tl_set_error("error");
        mn = 0;
        return mknil();
    }
    if (code == B_ASSERT) {
        if (nargs >= 1 && truthy(&args[0])) {
            mn = nargs < MAXARGS ? nargs : MAXARGS;
            for (i = 0; i < mn; i++)
                mvals[i] = args[i];
            return mk(mvals[0].t, mvals[0].n, mvals[0].s);
        }
        if (nargs >= 2 && args[1].t == T_STR)
            tl_set_error(args[1].s);
        else
            tl_set_error("assertion failed");
        mn = 0;
        return mknil();
    }
    if (code == B_PCALL) {
        Val f;
        Val sub[MAXARGS];
        int sn;
        if (nargs < 1) {
            mn = 2;
            mvals[0] = *mkbool(0);
            mvals[1] = *tl_mkstr("pcall expects a function");
            return mkbool(0);
        }
        f = args[0];
        sn = 0;
        for (i = 1; i < nargs && sn < MAXARGS; i++) {
            sub[sn] = args[i];
            sn++;
        }
        call_value(&f, sub, sn);
        if (eerr) {
            char *msg;
            msg = emsg;
            eerr = 0;
            emsg = "";
            mn = 2;
            mvals[0] = *mkbool(0);
            mvals[1].t = T_STR;
            mvals[1].n = 0;
            mvals[1].s = msg;
            return mkbool(0);
        }
        if (mn >= MAXARGS)
            mn = MAXARGS - 1;
        for (i = mn; i > 0; i--)
            mvals[i] = mvals[i-1];
        mvals[0] = *mkbool(1);
        mn++;
        return mkbool(1);
    }
    if (code == B_RAWGET) {
        if (nargs >= 2 && args[0].t == T_TABLE) {
            Val v;
            v = *table_get(&args[0], &args[1]);
            return tl_ret1(&v);
        }
        return tl_ret1(mknil());
    }
    if (code == B_RAWSET) {
        if (nargs >= 3)
            table_set(&args[0], &args[1], &args[2]);
        if (nargs >= 1)
            return tl_ret1(&args[0]);
        return tl_ret1(mknil());
    }
    if (code == B_RAWEQUAL) {
        if (nargs >= 2)
            return tl_ret1(mkbool(val_eq(&args[0], &args[1])));
        return tl_ret1(mkbool(0));
    }
    if (code == B_LOADSTRING) {
        char *body;
        int fi;
        Val f;
        tl_arg_str(args, nargs, 0, buf, 128);
        body = pool_cstr(buf);
        fi = make_func("", body, 1);
        f.t = T_FUNC;
        f.n = fi;
        f.s = "";
        return tl_ret1(&f);
    }
    if (code == B_OS_EXIT) {
        exitcode = tl_arg_int(args, nargs, 0, 0);
        flow = 4;
        mn = 0;
        return mknil();
    }
    if (code == B_IO_READ) {
        n = __cc_getlin(buf, 126);
        if (n < 0)
            return tl_ret1(mknil());
        return tl_ret1(tl_mkstr(buf));
    }
    seterr("unknown builtin");
    mn = 0;
    return mknil();
}
