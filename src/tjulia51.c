/* tjulia51.c - Tiny Julia builtin names 8/8 */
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
    "adjoint", "argmax", "argmin", "maximum",
    "minimum", "sum", "prod", "in",
    "issorted", "findmax", "findmin"
};
int builtin_exists_q7(int nameid)
{
    int i;
    char *s;
    s = name_str(nameid);
    for (i = 0; i < 11; i++)
        if (s_eq(s, names_q[i])) return 1;
    return builtin_exists2(nameid);
}
