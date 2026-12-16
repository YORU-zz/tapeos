/* string.h - CC library: string/memory functions. */
#ifndef STRING_H
#define STRING_H

#ifndef NULL
#define NULL 0
#endif

typedef int size_t;

size_t strlen(char *s);
char *strcpy(char *dst, char *src);
char *strncpy(char *dst, char *src, size_t n);
char *strcat(char *dst, char *src);
int strcmp(char *a, char *b);
int strncmp(char *a, char *b, size_t n);
void *memcpy(void *dst, void *src, size_t n);
void *memset(void *dst, int c, size_t n);
int memcmp(void *a, void *b, size_t n);

#endif
