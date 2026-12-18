/* stdarg.h - CC library: variable arguments.
 *
 * CC pushes arguments in source order as 16-bit
 * slots (long/float/double take two slots, char is
 * promoted to int), so a va_list is a pointer to the
 * slot after the last named argument.  va_arg works
 * for int, pointers, long, unsigned long, float and
 * double; do not use it with char/short (they arrive
 * as int).  last must be a one-slot named argument
 * (the usual char *fmt).
 */
#ifndef STDARG_H
#define STDARG_H

#ifndef __VA_LIST_DEFINED
#define __VA_LIST_DEFINED
typedef int *va_list;
#endif

#define va_start(ap, last) \
    ((ap) = (int *)(&(last) + 1))
#define va_arg(ap, type) \
    (*(type *)((ap) += sizeof(type) / 2, \
               (ap) - sizeof(type) / 2))
#define va_end(ap) ((ap) = 0)

#endif
