/* vec.c -- Scheme vector table sample (roadmap 141).
   probe() asks the embedded Scheme core to call back
   through VECTAB (0xD600, written by the overlay's
   init): op5 reads global g, op2/op3 read function
   0's (twice's) source range, op1 runs a fragment
   planted in FRAGBUF (0xD640). The vector addresses
   are negative fixnums in Scheme (0xD603 = -10749).
   Results land in the SCRS block (tag 1):
     g's value, twice's range start, twice's range
     length, the op1 fragment's value (twice(10) = 20).
   The session runs /g first (main is empty) so the
   runtime entry loads SCMCORE before probe runs. */

int g;

int twice(int n)
{
    return n * 2;
}

int probe()
{
    int *sig;
    char *fb;
    char *s;
    int i;

    sig = (int *)0xE680;
    sig[0] = 0x4353;            /* 'S','C' */
    sig[1] = 0x5352;            /* 'R','S' */
    sig[2] = 1;

    fb = (char *)0xD640;        /* FRAGBUF */
    s = "twice(10);";
    i = 0;
    while (s[i]) {
        fb[i] = s[i];
        i = i + 1;
    }
    fb[i] = 0;

    sig[4] = scmeval("(call -10737 0)");    /* op5: g */
    sig[5] = scmeval("(call -10746 0)");    /* op2: start */
    sig[6] = scmeval("(call -10743 0)");    /* op3: len */
    sig[7] = scmeval("(call -10749 10)");   /* op1: frag */
    return 0;
}

int main()
{
    return 0;
}
