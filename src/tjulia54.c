/* tjulia54.c - Tiny Julia builtin names2 4/6 */
#include "tjulia.h"

int builtin_exists_r1(int nameid);
int builtin_exists_r2(int nameid);
int builtin_exists_r3(int nameid);
int builtin_exists_r4(int nameid);
int builtin_exists_r5(int nameid);
static char *names_r[] = {
    "repeat", "lpad", "rpad", "chop",
    "chomp", "digits", "ncodeunits", "codeunit",
    "xor", "bitstring", "nextpow", "prevpow",
    "ispow2"
};
int builtin_exists_r3(int nameid)
{
    int i;
    char *s;
    s = name_str(nameid);
    for (i = 0; i < 13; i++)
        if (s_eq(s, names_r[i])) return 1;
    return builtin_exists_r4(nameid);
}
