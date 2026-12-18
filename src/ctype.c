/* ctype.c - CC library ctype (see ctype.h).
 * CLIB2.A member CTYPE.OBJ.  ASCII only. */
#include "ctype.h"

int isupper(int c) { return c >= 'A' && c <= 'Z'; }
int islower(int c) { return c >= 'a' && c <= 'z'; }
int isalpha(int c) { return isupper(c) || islower(c); }
int isdigit(int c) { return c >= '0' && c <= '9'; }

int isalnum(int c)
{
    return isalpha(c) || isdigit(c);
}

int isxdigit(int c)
{
    return isdigit(c) ||
        (c >= 'a' && c <= 'f') ||
        (c >= 'A' && c <= 'F');
}

int isspace(int c)
{
    /* numeric codes: CC does not know the \v and
       \f escapes and would read them as 'v'/'f' */
    return c == ' ' || c == 9 || c == 10 ||
        c == 11 || c == 12 || c == 13;
}

int iscntrl(int c)
{
    return (c >= 0 && c < 32) || c == 127;
}

int isprint(int c) { return c >= 32 && c < 127; }
int isgraph(int c) { return c > 32 && c < 127; }

int ispunct(int c)
{
    return isgraph(c) && !isalnum(c);
}

int toupper(int c)
{
    return islower(c) ? c - 32 : c;
}

int tolower(int c)
{
    return isupper(c) ? c + 32 : c;
}
