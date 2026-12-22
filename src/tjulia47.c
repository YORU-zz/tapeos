/* tjulia47.c - Tiny Julia builtin names 4/8 */
#include "tjulia.h"

int builtin_exists2(int nameid);
int builtin_exists_q1(int nameid);
int builtin_exists_q2(int nameid);
int builtin_exists_q3(int nameid);
int builtin_exists_q4(int nameid);
int builtin_exists_q5(int nameid);
int builtin_exists_q6(int nameid);
int builtin_exists_q7(int nameid);
static char *names_q[] = {
    "findfirst", "findall", "any", "all",
    "map", "filter", "filter!", "map!",
    "reduce", "foldl", "foreach", "collect",
    "zeros"
};
int builtin_exists_q3(int nameid)
{
    int i;
    char *s;
    s = name_str(nameid);
    for (i = 0; i < 13; i++)
        if (s_eq(s, names_q[i])) return 1;
    return builtin_exists_q4(nameid);
}
