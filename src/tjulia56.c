/* tjulia56.c - Tiny Julia builtin names2 6/6 */
#include "tjulia.h"

int builtin_exists_r1(int nameid);
int builtin_exists_r2(int nameid);
int builtin_exists_r3(int nameid);
int builtin_exists_r4(int nameid);
int builtin_exists_r5(int nameid);
static char *names_r[] = {
    "assert", "gcdx", "invmod", "powermod",
    "isprime", "primes"
};
int builtin_exists_r5(int nameid)
{
    int i;
    char *s;
    s = name_str(nameid);
    for (i = 0; i < 6; i++)
        if (s_eq(s, names_r[i])) return 1;
    return 0;
}
