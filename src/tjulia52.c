/* tjulia52.c - Tiny Julia builtin names2 2/6 */
#include "tjulia.h"

int builtin_exists_r1(int nameid);
int builtin_exists_r2(int nameid);
int builtin_exists_r3(int nameid);
int builtin_exists_r4(int nameid);
int builtin_exists_r5(int nameid);
static char *names_r[] = {
    "sqrt", "isqrt", "floor", "ceil",
    "round", "trunc", "rand", "isodd",
    "iseven", "iszero", "isone", "factorial",
    "binomial"
};
int builtin_exists_r1(int nameid)
{
    int i;
    char *s;
    s = name_str(nameid);
    for (i = 0; i < 13; i++)
        if (s_eq(s, names_r[i])) return 1;
    return builtin_exists_r2(nameid);
}
