/* scdrv.c -- module sample for the SCI Scheme driver
   (roadmap 158).  main uses the embedded Scheme core
   in the module context (fact) and a global counter;
   the Scheme front end (fe0.scm) runs it with /g
   through VECTAB op 6 and keeps its own state across
   runs.  Signature words at 0xE680+8: g, last result;
   the front end pokes extra/count/run after them. */

int g;
int last;

int main()
{
    int *sig;

    sig = (int *)0xE680;
    sig[0] = 0x4353;            /* 'S','C' */
    sig[1] = 0x5352;            /* 'R','S' */
    sig[2] = 1;
    g = g + 1;
    scmeval("(begin (define (fact n) (if (= n 0) 1 (* n (fact (- n 1))))) 0)");
    last = scmcall("fact", 1, 5) + g;
    sig[4] = g;
    sig[5] = last;
    printf("MAIN g=%d last=%d\n", g, last);
    return last;
}
