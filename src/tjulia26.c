/* tjulia26.c - Tiny Julia load + main */
#include "tjulia.h"

int load_file(char *file, char *buf, int cap);
int include_depth;
static char evalbuf[1024];
int tj_include_eval(char *s, int is_eval, int base)
{
    int st[6];
    char ss[32];
    char *oldsrc;
    int n;
    if (include_depth > 0) {
        seterr("nested include/eval not supported");
        vsp = base;
        push_nothing();
        return 1;
    }
    if (is_eval) {
        s_copy(evalbuf, s, 1024);
        include_depth++;
        oldsrc = src;
        state_save(st, ss);
        lex_init(evalbuf);
        parse_block(1);
        {
            int t, a, b;
            t = vst[vsp - 1]; a = vsa[vsp - 1];
            b = vsb[vsp - 1];
            state_restore(oldsrc, st, ss);
            include_depth--;
            vsp = base;
            push_val(t, a, b);
        }
        return 1;
    }
    n = load_file(s, incbuf, 1024);
    if (n < 0) {
        seterr2("include: cannot open ", s);
        vsp = base;
        push_nothing();
        return 1;
    }
    include_depth++;
    oldsrc = src;
    state_save(st, ss);
    lex_init(incbuf);
    parse_block(1);
    {
        int t, a, b;
        t = vst[vsp - 1]; a = vsa[vsp - 1];
        b = vsb[vsp - 1];
        state_restore(oldsrc, st, ss);
        include_depth--;
        vsp = base;
        push_val(t, a, b);
    }
    return 1;
}
