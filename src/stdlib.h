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
 * or over 8 tokens).  A returning system() would need
 * a caller save/restore design; see ccplat.md.
 * exec(name, args): args is the argument text (may be
 * "" or NULL).  system(cmd): "NAME args..." in one
 * string.  The open file, if any, is closed first;
 * the 0x9000 pool seat is taken by the launch stub
 * (CFIO/SCMCORE there are evicted).
 *
 * signal: only SIGINT, only while the program reads
 * keys.  The handler is a HOOKSV KEYIN-chain stage
 * (id 'C', priority 150): ESC or Ctrl-C seen by KEYIN
 * calls handler(SIGINT); if it returns, the key is
 * delivered to the reader as usual.  SIG_IGN consumes
 * ESC/Ctrl-C keys.  There is no asynchronous delivery
 * (BREAK is a poll flag), and if HOOKSV is not
 * resident signal fails with SIG_ERR.  Unregister
 * with signal(SIGINT, SIG_DFL) or exit before
 * returning from main, or KEYIN would point into the
 * dead program image.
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

extern int errno;

void *malloc(int n);
void *calloc(int count, int size);
void *realloc(void *p, int n);
void free(void *p);
extern int __malloc_limit;

int atoi(char *s);
int abs(int n);
void exit(int code);
int system(char *cmd);
int exec(char *name, char *args);

#define SIGINT 2
#define SIGTERM 15
typedef void (*sighandler_t)(int);
#define SIG_DFL ((sighandler_t)0)
#define SIG_IGN ((sighandler_t)1)
#define SIG_ERR ((sighandler_t)-1)
sighandler_t signal(int sig, sighandler_t handler);

#endif
