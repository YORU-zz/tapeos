/* stdlib.c - CC library stdlib (see stdlib.h). */
#include "stdlib.h"

int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_sig_install(int handler, int mode);
int __cc_sig_remove(void);
int __cc_exec_stub(int drv, int start, int size,
                   int load, char *args);
void __exit(int code);
extern int (*__stdio_close_fn)(void);

#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904

int atoi(char *s)
{
    int i;
    int sign;
    int v;
    i = 0;
    sign = 1;
    v = 0;
    while (s[i] == ' ' || s[i] == '\t' ||
           s[i] == '\n' || s[i] == '\r')
        i++;
    if (s[i] == '-') {
        sign = -1;
        i++;
    } else if (s[i] == '+') {
        i++;
    }
    while (s[i] >= '0' && s[i] <= '9')
        v = v * 10 + (s[i++] - '0');
    return sign * v;
}

int abs(int n)
{
    return n < 0 ? -n : n;
}

/* ---- signal (stdlib.h) ----
   SIGINT is delivered at key input through the
   HOOKSV KEYIN chain.  The other standard signals
   (SIGILL/SIGABRT/SIGFPE/SIGSEGV/SIGTERM) have no
   asynchronous source on TapeOS, but registration
   and raise() work for all of them (B35): a
   registered handler runs on raise(), SIG_IGN
   makes raise() a successful no-op, and the
   default action terminates the program with exit
   code 128+sig (SIGABRT through abort(), 134).
   Unknown signal numbers fail honestly. */
static sighandler_t sig_table[6];
static int sig_installed;       /* SIGINT KEYIN stage */

/* Index into sig_table, or -1 for an unknown
   signal.  A 6-entry table, not 16: M4 links this
   member and sits within a few bytes of the CFIO
   pool seat. */
static int sig_index(int sig)
{
    if (sig == SIGINT) return 0;
    if (sig == 4) return 1;     /* SIGILL */
    if (sig == 6) return 2;     /* SIGABRT */
    if (sig == 8) return 3;     /* SIGFPE */
    if (sig == 11) return 4;    /* SIGSEGV */
    if (sig == SIGTERM) return 5;
    return -1;
}

sighandler_t signal(int sig, sighandler_t handler)
{
    sighandler_t prev;
    int idx;
    idx = sig_index(sig);
    if (idx < 0) {
        errno = 4;
        return SIG_ERR;
    }
    prev = sig_table[idx];
    if (sig == SIGINT) {
        if (handler == SIG_DFL) {
            if (sig_installed &&
                __cc_sig_remove() != 0) {
                errno = 1;
                return SIG_ERR;
            }
            sig_installed = 0;
        } else {
            if (__cc_sig_install((int)handler,
                    handler == SIG_IGN) != 0) {
                errno = 1;  /* HOOKSV not resident */
                return SIG_ERR;
            }
            sig_installed = 1;
        }
    }
    sig_table[idx] = handler;
    return prev;
}

/* ---- atexit / abort / raise ---- */
/* An array of function pointers; CC hung on this
 * declarator until the 2026-12-23 declarator fix
 * (B40), when it was stored as ints. */
static void (*atexit_fns[8])(void);
static int atexit_n;

int atexit(void (*fn)(void))
{
    if (fn == NULL || atexit_n >= 8)
        return -1;
    atexit_fns[atexit_n++] = fn;
    return 0;
}

/* Terminate with code: no atexit handlers; open
   files are closed so staged writes survive (see
   stdlib.h), and the SIGINT KEYIN stage is
   unregistered.  Shared by abort() and the default
   signal action, which also keeps this member
   small enough for M4's pool-seat limit. */
static void sig_terminate(int code)
{
    if (__stdio_close_fn)
        __stdio_close_fn();
    if (sig_installed) {
        __cc_sig_remove();
        sig_installed = 0;
    }
    __exit(code);
    for (;;)
        ;
}

void abort(void)
{
    sig_terminate(134);
}

int raise(int sig)
{
    sighandler_t handler;
    int idx;
    idx = sig_index(sig);
    if (idx < 0) {
        errno = 4;
        return -1;
    }
    handler = sig_table[idx];
    if (handler == SIG_IGN)
        return 0;               /* ignored: no-op */
    if (handler != SIG_DFL) {
        handler(sig);
        return 0;
    }
    /* Default action: terminate with 128+sig
       (SIGABRT: 134, the historical abort() code).
       Before B35 raise() of a default signal other
       than SIGABRT returned -1. */
    sig_terminate(128 + sig);
    return 0;
}

long labs(long n)
{
    return n < 0 ? -n : n;
}

void exit(int code)
{
    while (atexit_n > 0) {
        void (*fn)(void);
        fn = atexit_fns[--atexit_n];
        fn();
    }
    /* A staged write that fails at close must not
       exit as success (B35): promote a zero code
       to 1.  A nonzero code already says failure
       and is kept. */
    if (__stdio_close_fn &&
        __stdio_close_fn() != 0 && code == 0)
        code = 1;
    if (sig_installed) {
        __cc_sig_remove();
        sig_installed = 0;
    }
    __exit(code);
    for (;;)
        ;
}

/* ---- exec / system (replacement launch) ---- */
static int upcase(int c)
{
    if (c >= 'a' && c <= 'z')
        return c - 32;
    return c;
}

/* Same TOSD root-name rule as tosplat.c. */
static int parse_name(char *name, char *name10,
                      int *drv)
{
    int i;
    int c;
    if (name[0] && upcase(name[1] & 255) == 'D' &&
        name[2] >= '0' && name[2] <= '9' &&
        name[3] == ':') {
        if (upcase(name[0] & 255) == 'F' &&
            name[2] == '0')
            *drv = 0;
        else if (upcase(name[0] & 255) == 'R' &&
                 name[2] == '0')
            *drv = 1;
        else
            return -1;
        name += 4;
    }
    if (name[0] == '/')
        name++;
    i = 0;
    while (name[i]) {
        c = name[i] & 255;
        if (i >= 10 || c <= 32 || c == 127 ||
            c == '/' || c == '\\' || c == ':')
            return -1;
        name10[i] = c;
        i++;
    }
    if (i == 0)
        return -1;
    while (i < 10)
        name10[i++] = ' ';
    return 0;
}

/* arg_build (kernel) has no length guard: the text
   must fit ARGBUF (8 tokens, about 46 chars). */
static int args_ok(char *args)
{
    int i;
    int tokens;
    int in_tok;
    if (args == NULL)
        return 1;
    i = 0;
    tokens = 0;
    in_tok = 0;
    while (args[i]) {
        if (i >= 40)
            return 0;
        if (args[i] == ' ') {
            in_tok = 0;
        } else if (!in_tok) {
            in_tok = 1;
            tokens++;
            if (tokens > 8)
                return 0;
        }
        i++;
    }
    return 1;
}

int exec(char *name, char *args)
{
    char name10[10];
    int drv;
    int old;
    int ent;
    int start;
    unsigned int size;
    unsigned int load;
    int i;
    if (!args_ok(args)) {
        errno = 4;
        return -1;
    }
    drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    if (parse_name(name, name10, &drv) != 0) {
        errno = 4;
        return -1;
    }
    old = __cc_peek(K_CURDRV);
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, name10[i] & 255);
    __cc_poke(K_CURDRV, drv);
    ent = 0;
    if (__cc_fs_begin() == 0)
        ent = __cc_fs_find();
    __cc_poke(K_CURDRV, old);
    if (ent == 0) {
        errno = 3;
        return -1;
    }
    start = __cc_peek16(ent + 10);
    size = (unsigned int)__cc_peek16(ent + 12);
    load = (unsigned int)__cc_peek16(ent + 14);
    /* Refuse ranges the stub cannot survive or that
       would hit the work page (spec 2.1/2.3). */
    if (size == 0 || load < 0x4000 ||
        load + size > 0xE000 ||
        (load < 0x9100 && load + size > 0x9000)) {
        errno = 4;
        return -1;
    }
    if (__stdio_close_fn)
        __stdio_close_fn();
    if (sig_installed) {
        __cc_sig_remove();
        sig_installed = 0;
    }
    /* Never returns on success. */
    __cc_exec_stub(drv, start, (int)size, (int)load,
                   args == NULL ? "" : args);
    errno = 1;
    return -1;
}

int system(char *cmd)
{
    char name[16];
    int i;
    i = 0;
    while (cmd[i] == ' ')
        i++;
    cmd += i;
    i = 0;
    while (cmd[i] && cmd[i] != ' ') {
        if (i >= 15) {
            errno = 4;
            return -1;
        }
        name[i] = cmd[i];
        i++;
    }
    if (i == 0) {
        errno = 4;
        return -1;
    }
    name[i] = 0;
    while (cmd[i] == ' ')
        i++;
    return exec(name, cmd + i);
}
