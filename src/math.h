/* math.h - CC library: math functions (MATHLIB.A).
 *
 * CC float and double are both IEEE 754 single
 * precision, so every function here takes and
 * returns that one type; double is written in the
 * prototypes as in standard C.
 *
 * Link MATHLIB.A after CLIB.A; the compiler's
 * float core (__fadd and friends, fcore.c) is in
 * MATHLIB.A too, so any program using float
 * arithmetic needs it even if it calls no math
 * function.
 *
 * Accuracy: about 1e-5 relative or better over
 * the usual argument ranges (most functions are
 * much closer; trig range reduction loses
 * accuracy for very large arguments, roughly
 * 1e-7 * |x| / (pi/2) radians of phase).  Domain
 * errors return nan, poles return a signed inf;
 * errno is not set.
 *
 * atof is declared here, not in stdlib.h, because
 * it lives in MATHLIB.A (math3.c): a program that
 * only includes stdlib.h and calls atof would
 * still need MATHLIB.A at link time, and this
 * header is the reminder.
 */
#ifndef MATH_H
#define MATH_H

#define HUGE_VAL 3.4028235e38

#define M_PI      3.14159265358979323846
#define M_PI_2    1.57079632679489661923
#define M_PI_4    0.78539816339744830962
#define M_E       2.71828182845904523536
#define M_LN2     0.69314718055994530942
#define M_LN10    2.30258509299404568402
#define M_LOG10E  0.43429448190325182765
#define M_SQRT2   1.41421356237309504880

/* math.c */
double fabs(double x);
double floor(double x);
double ceil(double x);
double trunc(double x);
double fmod(double x, double y);
double sqrt(double x);
double hypot(double x, double y);
double frexp(double x, int *e);
double ldexp(double x, int n);
double modf(double x, double *ip);

/* math2.c */
double sin(double x);
double cos(double x);
double tan(double x);
double asin(double x);
double acos(double x);
double atan(double x);
double atan2(double y, double x);

/* math3.c */
double exp(double x);
double log(double x);
double log10(double x);
double pow(double x, double y);
double sinh(double x);
double cosh(double x);
double tanh(double x);
double atof(char *s);

#endif
