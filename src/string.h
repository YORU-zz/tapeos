/* string.h - CC library: string/memory functions.
 * The core set is STRING.OBJ in CLIB.A; the rest
 * (strchr/strstr/strtok/memmove/strdup/strerror/
 * strcasecmp, ...) is STR2.OBJ in CLIB2.A, linked
 * before CLIB.A.  strdup uses malloc (CLIB2.A).
 * strcoll is strcmp and strxfrm is a plain copy:
 * the only locale is "C" (see locale.h). */
#ifndef STRING_H
#define STRING_H

#ifndef NULL
#define NULL 0
#endif

#ifndef __SIZE_T_DEFINED
#define __SIZE_T_DEFINED
typedef int size_t;
#endif

size_t strlen(char *s);
char *strcpy(char *dst, char *src);
char *strncpy(char *dst, char *src, size_t n);
char *strcat(char *dst, char *src);
int strcmp(char *a, char *b);
int strncmp(char *a, char *b, size_t n);
void *memcpy(void *dst, void *src, size_t n);
void *memset(void *dst, int c, size_t n);
int memcmp(void *a, void *b, size_t n);

/* CLIB2.A STR2.OBJ */
char *strchr(char *s, int c);
char *strrchr(char *s, int c);
char *index(char *s, int c);
char *rindex(char *s, int c);
char *strstr(char *hay, char *needle);
char *strncat(char *dst, char *src, size_t n);
size_t strspn(char *s, char *accept);
size_t strcspn(char *s, char *reject);
char *strpbrk(char *s, char *accept);
char *strtok(char *s, char *delim);
void *memmove(void *dst, void *src, size_t n);
void *memchr(void *s, int c, size_t n);
char *strdup(char *s);
char *strerror(int errnum);
int strcoll(char *a, char *b);
size_t strxfrm(char *dst, char *src, size_t n);
int strcasecmp(char *a, char *b);
int strncasecmp(char *a, char *b, size_t n);

#endif
