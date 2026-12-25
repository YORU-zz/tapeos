/* tgo10.c - Tiny Go bytecode emit. */
#include "tgo.h"
int emit(int op, int arg)
{
    if (in_init) {
        if (ninit >= 256) { seterr("init code too big"); return 0; }
        initprog[ninit * 2] = op;
        initprog[ninit * 2 + 1] = arg;
        return ninit++;
    }
    if (ncode >= MAXCODE) { seterr("code too big"); return 0; }
    prog[ncode * 2] = op;
    prog[ncode * 2 + 1] = arg;
    return ncode++;
}
void patch(int idx, int arg)
{
    if (in_init) initprog[idx * 2 + 1] = arg;
    else prog[idx * 2 + 1] = arg;
}
int cur_pc(void) { return in_init ? ninit : ncode; }

