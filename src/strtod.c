/* strtod.c - CC library strtod (see stdlib.h).
 * CLIB3.A member STRTOD.OBJ, split out so UTIL2
 * stays float-free and scanf.c stays under the
 * compiler relocation cap. */
#include "stdlib.h"
#include "ctype.h"

extern int errno;

double strtod(char *s, char **end)
{
    char *p;
    int neg;
    int any;
    double v;
    double frac;
    int exp10;
    int eneg;
    p = s;
    while (isspace(*p & 255))
        p++;
    neg = 0;
    if (*p == '-' || *p == '+') {
        neg = *p == '-';
        p++;
    }
    v = 0.0;
    any = 0;
    while (isdigit(*p & 255)) {
        v = v * 10.0 + (*p - '0');
        any = 1;
        p++;
    }
    if (*p == '.') {
        p++;
        frac = 0.1;
        while (isdigit(*p & 255)) {
            v += (*p - '0') * frac;
            frac /= 10.0;
            any = 1;
            p++;
        }
    }
    if (!any) {
        if (end)
            *end = s;
        return 0.0;
    }
    if (*p == 'e' || *p == 'E') {
        char *q;
        q = p + 1;
        eneg = 0;
        if (*q == '-' || *q == '+') {
            eneg = *q == '-';
            q++;
        }
        if (isdigit(*q & 255)) {
            exp10 = 0;
            while (isdigit(*q & 255)) {
                if (exp10 < 1000)
                    exp10 = exp10 * 10 + (*q - '0');
                q++;
            }
            while (exp10 > 0) {
                v = eneg ? v / 10.0 : v * 10.0;
                exp10--;
            }
            p = q;
        }
    }
    if (end)
        *end = p;
    return neg ? -v : v;
}

