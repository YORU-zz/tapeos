/* mathsample.c - CC float/math self-check.
 * Linked CCRT + MATHSAMP + CLIB.A + MATHLIB.A.
 * Prints FAIL lines for anything out of
 * tolerance, then MATH OK if all pass. */
#include "stdio.h"
#include "math.h"

float g = 2.5;
double gd = -0.75;

static int fails;

static void check(char *name, double got,
                  double want, double tol)
{
    if (fabs(got - want) > tol) {
        printf("FAIL %s got %f want %f\r\n",
               name, got, want);
        fails++;
    }
}

int main(int argc, char **argv)
{
    float a, b, c;
    double dc;
    int i;
    long l;
    unsigned int u;
    char buf[48];

    fails = 0;
    printf("MATH SAMPLE argc=%d\r\n", argc);

    /* literals, globals, arithmetic */
    check("global", g * 2.0, 5.0, 0.0);
    check("globald", gd + 0.75, 0.0, 0.0);
    check("add", 1.5 + 2.25, 3.75, 0.0);
    check("sub", 5.5 - 8.0, -2.5, 0.0);
    check("mul", 1.5 * 4.0, 6.0, 0.0);
    check("div", 7.0 / 2.0, 3.5, 0.0);
    check("third", 1.0 / 3.0, 0.3333333, 0.000001);
    check("mixed", 1.5 + 2, 3.5, 0.0);
    a = 0.0;
    for (i = 1; i <= 10; i++)
        a += 0.5;
    check("loop", a, 5.0, 0.0);

    /* compound assignment and inc/dec */
    a = 1.5;
    a += 2.25;
    a *= 2.0;
    a -= 0.5;
    a /= 2.0;
    check("compound", a, 3.5, 0.0);
    a++;
    check("postinc", a, 4.5, 0.0);
    a--;
    ++a;
    --a;
    check("incdec", a, 3.5, 0.0);

    /* comparisons */
    if (!(1.5 < 2.5)) { printf("FAIL lt\r\n"); fails++; }
    if (!(2.5 > 1.5)) { printf("FAIL gt\r\n"); fails++; }
    if (!(1.5 <= 1.5)) { printf("FAIL le\r\n"); fails++; }
    if (!(1.5 >= 1.5)) { printf("FAIL ge\r\n"); fails++; }
    if (!(0.5 + 0.5 == 1.0)) {
        printf("FAIL eq\r\n");
        fails++;
    }
    if (!(1.5 != 2.5)) { printf("FAIL ne\r\n"); fails++; }
    if (-1.5 > 0.0) { printf("FAIL neg\r\n"); fails++; }

    /* conversions */
    i = (int)3.99;
    if (i != 3) { printf("FAIL ftoi %d\r\n", i); fails++; }
    i = (int)-3.99;
    if (i != -3) { printf("FAIL ftoi- %d\r\n", i); fails++; }
    l = (long)123456.0;
    if (l != 123456L) {
        printf("FAIL ftol %ld\r\n", l);
        fails++;
    }
    u = (unsigned int)40000.0;
    if (u != 40000) {
        printf("FAIL ftou %u\r\n", u);
        fails++;
    }
    a = (float)42;
    check("itof", a, 42.0, 0.0);
    a = (float)100000L;
    check("ltof", a, 100000.0, 0.0);
    b = 7;
    check("assign-int", b, 7.0, 0.0);
    c = 2.5;
    i = c;
    if (i != 2) { printf("FAIL assign-ftoi\r\n"); fails++; }

    /* printf %f/%e/%g */
    printf("pi=%f e=%e g=%g\r\n",
           3.14159265, 271828.0, 0.000012345);
    printf("third=%.10f half=%.2f neg=%f\r\n",
           1.0 / 3.0, 0.5, -2.25);
    printf("big=%g small=%g zero=%f\r\n",
           1234567.0, 0.0001, 0.0);
    sprintf(buf, "%.2f", 3.14159265);
    if (buf[0] != '3' || buf[1] != '.' ||
        buf[2] != '1' || buf[3] != '4' || buf[4] != 0) {
        printf("FAIL sprintf-f [%s]\r\n", buf);
        fails++;
    }
    sprintf(buf, "%g", 100000.0);
    if (buf[0] != '1' || buf[1] != '0' || buf[5] != '0' ||
        buf[6] != 0) {
        printf("FAIL sprintf-g [%s]\r\n", buf);
        fails++;
    }

    /* math.c */
    check("fabs", fabs(-2.5), 2.5, 0.0);
    check("floor", floor(-1.5), -2.0, 0.0);
    check("ceil", ceil(-1.5), -1.0, 0.0);
    check("floor2", floor(2.75), 2.0, 0.0);
    check("fmod", fmod(10.5, 3.0), 1.5, 0.0);
    check("fmod-", fmod(-10.5, 3.0), -1.5, 0.0);
    check("sqrt2", sqrt(2.0), 1.4142136, 0.000001);
    check("sqrt9", sqrt(9.0), 3.0, 0.000001);
    check("hypot", hypot(3.0, 4.0), 5.0, 0.000001);
    a = frexp(12.0, &i);
    check("frexp", a, 0.75, 0.0);
    if (i != 4) { printf("FAIL frexp-e %d\r\n", i); fails++; }
    check("ldexp", ldexp(0.75, 4), 12.0, 0.0);
    a = modf(3.25, &dc);
    check("modf-frac", a, 0.25, 0.0);
    check("modf-int", dc, 3.0, 0.0);

    /* regressions found by this sample: long
       decrement borrowing into the high word,
       long negation, const + char array element */
    {
        long e10;
        char dig[4];
        e10 = 0L;
        e10--;
        e10--;
        if (e10 != -2L) {
            printf("FAIL longdec %ld\r\n", e10);
            fails++;
        }
        if (-e10 != 2L) {
            printf("FAIL longneg %ld\r\n", -e10);
            fails++;
        }
        dig[0] = 2;
        if ('0' + dig[0] != '2') {
            printf("FAIL charadd %c\r\n",
                   '0' + dig[0]);
            fails++;
        }
    }

    printf("fails=%d\r\n", fails);
    if (fails == 0)
        printf("MATH OK\r\n");
    else
        printf("MATH FAIL\r\n");
#ifdef __CC__
    {
        char *ev;
        ev = (char *)0xE680;
        ev[0] = 'M'; ev[1] = 'A'; ev[2] = 'T'; ev[3] = 'H';
        ev[4] = fails;
    }
#endif
    return fails;
}
