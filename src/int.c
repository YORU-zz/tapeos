/* int.c -- interactive session sample (roadmap 141).
   Driven from the SCI REPL in the int session: the
   fragments call init/put/twice/bump, recompile twice
   in place (/c), and run main (/g). put() records the
   results in the SCRS signature block at 0xE680
   (tag 1); the session checks the words:
     42  twice(21) from a fragment
     41  g assigned from a fragment
     42  g after bump()
     84  twice(g) after /c twice (the recompile
         re-reads the source on disk and lands in
         twice's own slot; g and the other
         functions survive it -- /g below then
         exercises main/init/put/twice again)
     42  main's put(4, twice(21)) via /g (a fresh
         run: the runtime entry clears the heap) */

int g;
int *sig;

int init()
{
    sig = (int *)0xE680;
    sig[0] = 0x4353;            /* 'S','C' */
    sig[1] = 0x5352;            /* 'R','S' */
    sig[2] = 1;
    return 0;
}

int put(int i, int v)
{
    sig[4 + i] = v;
    return v;
}

int twice(int n)
{
    return n * 2;
}

int bump()
{
    g = g + 1;
    return g;
}

int main()
{
    init();
    put(4, twice(21));
    return 0;
}
