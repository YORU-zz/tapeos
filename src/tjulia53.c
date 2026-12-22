/* tjulia53.c - Tiny Julia builtin names2 3/6 */
#include "tjulia.h"

int builtin_exists_r1(int nameid);
int builtin_exists_r2(int nameid);
int builtin_exists_r3(int nameid);
int builtin_exists_r4(int nameid);
int builtin_exists_r5(int nameid);
static char *names_r[] = {
    "hypot", "uppercase", "lowercase", "titlecase",
    "strip", "lstrip", "rstrip", "split",
    "join", "replace", "startswith", "endswith",
    "contains"
};
int builtin_exists_r2(int nameid)
{
    int i;
    char *s;
    s = name_str(nameid);
    for (i = 0; i < 13; i++)
        if (s_eq(s, names_r[i])) return 1;
    return builtin_exists_r3(nameid);
}
