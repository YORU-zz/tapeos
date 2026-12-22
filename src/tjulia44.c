/* tjulia44.c - Tiny Julia builtin names 1/8 */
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
    "tjulia.h", "tjulia.h", "print", "println",
    "show", "display", "repr", "string",
    "readline", "exit", "typeof", "isa",
    "convert"
};
int builtin_exists(int nameid)
{
    int i;
    char *s;
    s = name_str(nameid);
    for (i = 0; i < 13; i++)
        if (s_eq(s, names_q[i])) return 1;
    return builtin_exists_q1(nameid);
}
