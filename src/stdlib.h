/* stdlib.h - CC library: minimal stdlib for TapeOS.
 *
 * exit: closes the open file (if any), unregisters a
 * signal handler, writes the exit-code cell
 * (ARGBUF+63, interface-spec 1.6) and returns to the
 * shell.  Returning from main does the same minus the
 * cleanup, so call exit (or fclose/signal(SIG_DFL))
 * when a file or handler is live.
 *
 * system/exec: load a TOSD root program and launch it
 * through SVC_EXEC_ADDR.  TapeOS programs load at
 * 0x4000 over the caller and SVC_EXEC_ADDR plants the
 * kernel return entry, so on success these NEVER
 * return: the child replaces the caller, and its exit
 * code reaches the shell through ARGBUF+63, not the
 * caller.  They return -1 only when the launch was
 * refused before anything was overwritten (bad name,
 * not found, load range overlapping the 0x9000 stub
 * seat or the work page, argument text over 40 chars
 * or over 8 tokens).  The returning counterparts
 * are exec2()/system2() below (rexec.h): the caller
 * is snapshotted to an EMM pool extent, PATHRUN -x
 * runs the child, and the caller is restored.
 * exec(name, args): args is the argument text (may be
 * "" or NULL).  system(cmd): "NAME args..." in one
 * string.  The open file, if any, is closed first;
 * the 0x9000 pool seat is taken by the launch stub
 * (CFIO/SCMCORE there are evicted).
 *
 * signal: SIGINT is delivered only while the program
 * reads keys, through a HOOKSV KEYIN-chain stage
 * (id 'C', priority 150): ESC or Ctrl-C seen by KEYIN
 * calls handler(SIGINT); if it returns, the key is
 * delivered to the reader as usual.  SIG_IGN consumes
 * ESC/Ctrl-C keys.  The other standard signals
 * (SIGILL/SIGABRT/SIGFPE/SIGSEGV/SIGTERM) have no
 * asynchronous source, but signal()/raise() work:
 * a handler runs on raise(), SIG_IGN makes raise()
 * a no-op, and the default action terminates with
 * 128+sig (SIGABRT via abort(), 134).  If HOOKSV is
 * not resident, signal(SIGINT, ...) fails with
 * SIG_ERR.  Unregister
 * with signal(SIGINT, SIG_DFL) or exit before
 * returning from main, or KEYIN would point into the
 * dead program image.
 *
 * The rest of the standard set (itoa, atol/strtol,
 * rand/srand, qsort/bsearch, getenv/putenv, div,
 * strtod, ...) lives in CLIB3.A (UTIL.OBJ);
 * link order CLIB4.A, CLIB3.A, CLIB2.A, CLIB.A.
 * getenv reads a small table that putenv/setenv
 * fill: TapeOS has no inherited environment, so an
 * unset name returns NULL.  atexit registers up to
 * 8 handlers, run in reverse order by exit (not by
 * abort or by returning from main).  abort closes
 * the open files (implementation-defined flushing,
 * chosen so staged writes are not lost) and exits
 * with code 134.
 *
 * malloc/calloc/realloc/free: the heap is the free
 * main memory after the program image (from the
 * linker-defined __end up to 0x9000, or 0xC600 when
 * the image already occupies the 0x9000 pool seat;
 * see malloc.c).  They live in CLIB2.A (MALLOC.OBJ),
 * split from CLIB.A at the 64 KB archive limit, so
 * the link list needs CLIB2.A as well (LINK.LST
 * has it).  Failures return NULL; errno is not set.
 * realloc may move the block, realloc(p, 0) frees
 * and returns NULL, and a failed realloc leaves
 * the old block untouched.  Setting __malloc_limit
 * before the first allocation raises (or lowers)
 * the heap top; later changes are ignored.
 */
#ifndef STDLIB_H
#define STDLIB_H

#ifndef NULL
#define NULL 0
#endif

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX 32767

#ifndef __SIZE_T_DEFINED
#define __SIZE_T_DEFINED
typedef int size_t;
#endif

extern int errno;

void *malloc(int n);
void *calloc(int count, int size);
void *realloc(void *p, int n);
void free(void *p);
extern int __malloc_limit;

int atoi(char *s);
long atol(char *s);
long strtol(char *s, char **end, int base);
unsigned long strtoul(char *s, char **end, int base);
double strtod(char *s, char **end);
char *itoa(int value, char *buf, int radix);
char *ltoa(long value, char *buf, int radix);
char *utoa(unsigned int value, char *buf, int radix);
int abs(int n);
long labs(long n);
typedef struct { int quot; int rem; } div_t;
typedef struct { long quot; long rem; } ldiv_t;
div_t div(int num, int den);
ldiv_t ldiv(long num, long den);
int rand(void);
void srand(unsigned int seed);
void qsort(void *base, size_t n, size_t size,
           int (*cmp)(void *a, void *b));
void *bsearch(void *key, void *base, size_t n,
              size_t size,
              int (*cmp)(void *a, void *b));
char *getenv(char *name);
int putenv(char *string);
int setenv(char *name, char *value, int overwrite);
int unsetenv(char *name);
int atexit(void (*fn)(void));
void abort(void);
void exit(int code);
int system(char *cmd);
int exec(char *name, char *args);
/* returning forms (rexec.h): run the child and
 * come back with its exit code, -1 when refused
 * (no EMM pool / no PATHRUN / command line over
 * the ARGBUF cap).  Default EMM owner key "REXE";
 * rexec_run() in rexec.h takes a per-program key. */
int system2(char *cmd);
int exec2(char *name, char *args);

#ifndef SIGINT
#define SIGINT 2
#endif
#ifndef SIGTERM
#define SIGTERM 15
#endif
#ifndef __SIGHANDLER_T_DEFINED
#define __SIGHANDLER_T_DEFINED
typedef void (*sighandler_t)(int);
#endif
#ifndef SIG_DFL
#define SIG_DFL ((sighandler_t)0)
#define SIG_IGN ((sighandler_t)1)
#define SIG_ERR ((sighandler_t)-1)
#endif
sighandler_t signal(int sig, sighandler_t handler);
int raise(int sig);

#endif
