/* mathsample2.c - CC math.h trig/exp self-check.
 * Companion to mathsample.c: the two together
 * would link past the program seat (0x4000..
 * 0xDFFF), so trig/exp/log/pow checks live here.
 * Prints FAIL lines, then MATH2 OK if all pass. */
#include "stdio.h"
#include "math.h"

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
    fails = 0;
    printf("MATH2 SAMPLE argc=%d\r\n", argc);

    /* math2.c */

    check("sin0", sin(0.0), 0.0, 0.000001);
    check("sin-pi2", sin(1.5707963), 1.0, 0.0001);
    check("cos-pi", cos(3.14159265), -1.0, 0.0001);
    check("sin30", sin(0.5235988), 0.5, 0.0001);
    check("cos60", cos(1.0471976), 0.5, 0.0001);
    check("tan45", tan(0.7853982), 1.0, 0.0001);
    check("asin1", asin(1.0), 1.5707963, 0.0001);
    check("asin-half", asin(0.5), 0.5235988, 0.0001);
    check("acos0", acos(0.0), 1.5707963, 0.0001);
    check("atan1", atan(1.0), 0.7853982, 0.0001);
    check("atan2", atan2(1.0, 1.0), 0.7853982, 0.0001);
    check("atan2q3", atan2(-1.0, -1.0), -2.3561945, 0.0001);

    /* math3.c */
    check("exp0", exp(0.0), 1.0, 0.000001);
    check("exp1", exp(1.0), 2.7182818, 0.0001);
    check("log-e", log(2.7182818), 1.0, 0.0001);
    check("log10", log10(1000.0), 3.0, 0.0001);
    check("pow2-10", pow(2.0, 10.0), 1024.0, 0.0);
    check("pow9-half", pow(9.0, 0.5), 3.0, 0.001);
    check("pow-neg", pow(-2.0, 3.0), -8.0, 0.0);
    check("pow-inv", pow(2.0, -2.0), 0.25, 0.0);
    check("sinh0", sinh(0.0), 0.0, 0.0);
    check("cosh0", cosh(0.0), 1.0, 0.0);
    check("tanh1", tanh(1.0), 0.7615942, 0.0001);
    check("atof", atof("3.25"), 3.25, 0.0);
    check("atof-exp", atof("-1.5e2"), -150.0, 0.001);
    check("atof-small", atof("0.001"), 0.001, 0.0000001);

    printf("fails=%d\r\n", fails);
    if (fails == 0)
        printf("MATH2 OK\r\n");
    else
        printf("MATH2 FAIL\r\n");
#ifdef __CC__
    {
        char *ev;
        ev = (char *)0xE680;
        ev[0] = 'M'; ev[1] = 'A'; ev[2] = 'T'; ev[3] = '2';
        ev[4] = fails;
    }
#endif
    return fails;
}
