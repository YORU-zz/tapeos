/* scm.c -- Small-C sample: calling into the embedded
   Tiny Scheme core (roadmap 61).  The session disk also
   carries SCMCORE; the runtime entry loads it before
   main runs (the scmcall/scmeval code generation pulls
   the loader routine in).  Definitions persist across
   calls for the whole run.
   Writes the result signature ("SCRS", tag 1) at
   0xE680: words at +8 are:
     scmeval("(+ 40 2)")     = 42
     scmcall("fact", 1, 7)   = 5040  (fact defined below)
     scmcall("sq", 1, 12)    = 144   (sq defined below)
     scmerr() after (/ 1 0)  = 9     (E_DIV0)
     scmcall("nosuch", 1, 1) = 0, scmerr() = 1 (E_UNBOUND)
     scmerr() after scmcall("fact", 1, 20000) = 252 (E_RANGE)
     scmerr() after scmeval("(cons 1 2)")  = 253 (E_RESULT)
   Roadmap 149 (host-service binding): a hand-assembled
   host service is registered with scmbind and called
   from Scheme by name; after unregistering (addr 0) the name is #f
   and calling it is E_NOTPROC (7), and a never-bound
   name is E_UNBOUND (1).  Extra signature words at
   +24: bind slot, (host-inc 41), (host-len "hello"),
   err after unbind call, err after unbound call.
   Run on a disk WITHOUT SCMCORE, every call returns 0
   (scmbind returns -1) and scmerr() reports 251 (0xFB,
   core not loaded); the scmnc session checks that case.
   The same source runs under SCC (compiled) and SCI
   (JIT) with identical results. */

int main()
{
    int *sig;
    char *svc;

    sig = (int *)0xE680;
    sig[0] = 0x4353;            /* 'S','C' */
    sig[1] = 0x5352;            /* 'R','S' */
    sig[2] = 1;
    scmeval("(begin (define (fact n) (if (= n 0) 1 (* n (fact (- n 1))))) 0)");
    scmeval("(begin (define (sq x) (* x x)) 0)");
    sig[4] = scmeval("(+ 40 2)");
    sig[5] = scmcall("fact", 1, 7);
    sig[6] = scmcall("sq", 1, 12);
    scmeval("(quotient 1 0)");
    sig[7] = scmerr();
    sig[8] = scmcall("nosuch", 1, 1);
    sig[9] = scmerr();
    scmcall("fact", 1, 20000);
    sig[10] = scmerr();
    scmeval("(cons 1 2)");
    sig[11] = scmerr();

    /* host-inc: DE = argv; return argv[0] + 1.
       ex de,hl ld e,(hl) inc hl ld d,(hl) ex de,hl
       inc hl ret */
    svc = (char *)0x7f00;
    svc[0] = 0xeb; svc[1] = 0x5e; svc[2] = 0x23;
    svc[3] = 0x56; svc[4] = 0xeb; svc[5] = 0x23;
    svc[6] = 0xc9;
    sig[12] = scmbind("host-inc", svc, 1);
    sig[13] = scmeval("(host-inc 41)");
    /* host-len: argv[0] = string ptr; return length. */
    svc[0] = 0xeb; svc[1] = 0x5e; svc[2] = 0x23;
    svc[3] = 0x56; svc[4] = 0xeb; svc[5] = 0x01;
    svc[6] = 0; svc[7] = 0; svc[8] = 0x7e;
    svc[9] = 0xb7; svc[10] = 0x28; svc[11] = 4;
    svc[12] = 0x23; svc[13] = 0x03; svc[14] = 0x18;
    svc[15] = 0xf8; svc[16] = 0x60; svc[17] = 0x69;
    svc[18] = 0xc9;
    scmbind("host-len", svc, 1 + 16);
    sig[14] = scmeval("(host-len \"hello\")");
    scmbind("host-inc", 0, 0);
    scmeval("(host-inc 1)");
    sig[15] = scmerr();
    scmeval("(nosuch-svc 1)");
    sig[16] = scmerr();

    printf("EVAL=%d FACT=%d SQ=%d\n", sig[4], sig[5], sig[6]);
    printf("ERR=%d %d\n", sig[7], sig[9]);

    return 0;
}
