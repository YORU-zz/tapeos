/* tjulia33.c - Tiny Julia call value */
#include "tjulia.h"

extern int lastident;
int call_value(int ft, int fa, int fb, int base,
               int nargs, int eval)
{
    if (eval) raise_pending();
    if (!eval || err) {
        vsp = base;
        push_nothing();
        return 1;
    }
    if (ft == V_FUNC && fb == 1) {
        exec_method(fa, base, nargs);
        return 1;
    }
    if (ft == V_FUNC) {
        call_dispatch(fa, base, nargs, eval);
        return 1;
    }
    seterr("not callable");
    vsp = base;
    push_nothing();
    return 1;
}

