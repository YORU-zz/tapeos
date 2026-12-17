/* SCMSAMP.C - CC + Tiny Scheme unified ABI sample
 * (roadmap 249).  Build on the CC disk:
 *   CC SCMSAMP.C SCMSAMP.OBJ
 *   TLINK SCMSAMP   (with CCRT.OBJ + CLIB.A)
 * SCMCORE must be on the FD or RAMDISK root (it is on
 * this disk).  No file I/O: SCMCORE and CFIO share the
 * 0x9000 seat. */
#include "stdio.h"
#include "scheme.h"
#include "scmlib.h"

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
    /* scmlib handles: list build / walk / convert,
       then GC pressure with a live handle. */
    {
        int a[5];
        int b[5];
        int i;
        scm_val lst;
        scm_val str;
        scm_val keep;
        for (i = 0; i < 5; i++)
            a[i] = (i + 1) * 10;
        lst = scm_list_from_ints(a, 5);
        n = scm_list_to_ints(lst, b, 5);
        printf("scmlib list len=%d type=%d %d..%d\r\n",
               scm_length(lst), scm_type(lst),
               b[0], b[4]);
        str = scm_from_string("hi \"x\"");
        n = scm_to_string(str, buf, sizeof(buf));
        printf("scmlib str (%d) = %s type=%d\r\n",
               n, buf, scm_type(str));
        keep = scm_cons(scm_from_int(7), lst);
        for (i = 0; i < 200; i++)
            scmeval("(define junk (list 1 2 3 4 5 6 7 8))");
        printf("scmlib gc freed=%d keep-type=%d len=%d\r\n",
               scm_collect(), scm_type(keep),
               scm_length(keep));
        scm_release(keep);
        scm_release(str);
        scm_release(lst);
    }
    return 0;
}
