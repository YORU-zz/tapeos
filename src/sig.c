/* SIG.C - signal/raise sample (2026-12-24).
   SIGINT only, delivered at key input through the
   HOOKSV KEYIN stage: install HOOKSV first with
   USE HOOKSV, then compile and run this.  Press
   ESC (or Ctrl-C) at the PRESS prompt, then type a
   line; the handler runs and the key still reaches
   gets().  The second prompt runs under SIG_IGN,
   so ESC is consumed.  Unregister before main
   returns, or KEYIN would point into a dead image. */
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
    printf("RAISEDFL %d\n", raise(SIGINT));
    return 0;
}
