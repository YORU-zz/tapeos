/* signal.h - CC library: signals (see stdlib.h).
 *
 * Only SIGINT is deliverable (HOOKSV KEYIN chain,
 * while reading keys) and raise(SIGABRT) aborts;
 * the other numbers exist so portable code compiles,
 * and signal()/raise() on them fail honestly
 * (SIG_ERR / -1).  There is no asynchronous delivery.
 */
#ifndef SIGNAL_H
#define SIGNAL_H

#ifndef SIGINT
#define SIGINT 2
#endif
#define SIGILL 4
#define SIGABRT 6
#define SIGFPE 8
#define SIGSEGV 11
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
