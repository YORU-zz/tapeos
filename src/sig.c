/* SIG.C - signal/raise sample (2026-12-24,
   extended 2026-12-29 for B35).
   SIGINT is delivered at key input through the
   HOOKSV KEYIN stage: install HOOKSV first with
   USE HOOKSV, then compile and run this.  Press
   ESC (or Ctrl-C) at the PRESS prompt, then type a
   line; the handler runs and the key still reaches
   gets().  The second prompt runs under SIG_IGN,
   so ESC is consumed.  The other standard signals
   (here SIGTERM and SIGFPE) have no asynchronous
   source, but registration and raise() work.
   Unregister SIGINT before main returns, or KEYIN
   would point into a dead image.  Raising a signal
   whose handler is SIG_DFL terminates the program
   with exit code 128+sig, so this sample does not
   do that. */
int got;
char buf[81];
int handler(int sig) { got = sig; return 0; }
int main() {
    got = 0;
    printf("SIGREG %d\n", signal(SIGINT, handler));
    printf("PRESS ESC THEN A LINE\n");
    gets(buf);
    printf("GOT %d [%s]\n", got, buf);
    printf("IGN %d\n", signal(SIGINT, SIG_IGN));
    printf("PRESS ESC THEN A LINE\n");
    gets(buf);
    printf("GOT %d [%s] RAISEIGN %d\n", got, buf,
           raise(SIGINT));
    printf("UNREG %d\n", signal(SIGINT, SIG_DFL));
    got = 0;
    printf("TERMREG %d\n", signal(SIGTERM, handler));
    printf("TERMRAISE %d\n", raise(SIGTERM));
    printf("GOT %d\n", got);
    printf("FPEIGN %d\n", signal(SIGFPE, SIG_IGN));
    printf("FPERAISE %d\n", raise(SIGFPE));
    printf("GOT %d\n", got);
    printf("BAD %d %d\n", signal(3, handler),
           raise(3));
    return 0;
}
