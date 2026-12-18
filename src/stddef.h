/* stddef.h - CC library: common definitions. */
#ifndef STDDEF_H
#define STDDEF_H

#ifndef NULL
#define NULL 0
#endif

#ifndef __SIZE_T_DEFINED
#define __SIZE_T_DEFINED
typedef int size_t;
#endif

typedef int ptrdiff_t;

#define offsetof(type, member) \
    ((int)&(((type *)0)->member))

#endif
