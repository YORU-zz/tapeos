/* SCMSAMP.C - CC + Tiny Scheme unified ABI sample
 * (roadmap 249).  Build on the CC disk:
 *   CC SCMSAMP.C SCMSAMP.OBJ
 *   TLINK SCMSAMP   (with CCRT.OBJ + CLIB.A)
 * SCMCORE must be on the FD or RAMDISK root (it is on
 * this disk).  No file I/O: SCMCORE and CFIO share the
 * 0x9000 seat. */
#include "stdio.h"
#include "scheme.h"

int main(void)
{
    char buf[128];
    char *argv[3];
    int n;
    scmeval("(define (fact n)"
            " (if (= n 0) 1 (* n (fact (- n 1)))))");
    n = scmcall("fact", 1, 7);
    printf("fact(7) = %d (err %d)\r\n", n, scmerr());
    /* A list result: not convertible to int, so the
       S-expression form is the way to get it. */
    n = scmeval_sexpr("(list 1 \"a\" 'sym #t #f '()"
                      " (cons 1 2))", buf, sizeof(buf));
    printf("sexpr (%d) = %s (err %d)\r\n",
           n, buf, scmerr());
    /* argv form: each string is read as one datum. */
    scmeval("(define (mix a b c)"
            " (list c b a (get-argc) (get-argv)))");
    argv[0] = "42";
    argv[1] = "\"hi\"";
    argv[2] = "(1 2)";
    n = scmcall_argv("mix", 3, argv, buf, sizeof(buf));
    printf("argv (%d) = %s (err %d)\r\n",
           n, buf, scmerr());
    return 0;
}
