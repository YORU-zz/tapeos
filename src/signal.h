/* signal.h - CC library: signals (see stdlib.h).
 *
 * SIGINT is deliverable at key input (HOOKSV KEYIN
 * chain).  SIGILL/SIGABRT/SIGFPE/SIGSEGV/SIGTERM
 * have no asynchronous source, but signal() and
 * raise() work for all of them: a registered
 * handler runs on raise(), SIG_IGN makes raise() a
 * successful no-op, and the default action
 * terminates with exit code 128+sig (SIGABRT via
 * abort(), 134).  Unknown numbers fail honestly
 * (SIG_ERR / -1).  There is no asynchronous
 * delivery beyond the SIGINT key path.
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
