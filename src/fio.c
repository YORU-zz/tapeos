/* fio.c -- Small-C sample: the CFIO file library
   (roadmap 118).  Writes 600 pattern bytes to
   FIO.TXT on the inserted disk (TOSD/FS1, CP/M,
   FAT or Hu-BASIC; a CP/M write asks on the console
   first), reads them back and verifies count and
   checksum.  With an argument ("map") it also checks
   the spec 3.8 name mapping: the TOSD-style name
   ABCDEFGHIJ must land as ABCDEFGH.IJ on a foreign
   disk.  The program waits for one typed line before
   opening anything, so a session can swap the disk
   after CFIO has loaded at entry.  Words under
   "SCRS": [1, 0, 1, 600, checksum, -1, 0, map]. */

int *sig;

void pw(int i, int v)
{
    sig[4 + i] = v;
}

int main(int argc, int *argv)
{
    int h;
    int i;
    int c;
    int n;
    int sum;
    int map;
    char *s;

    sig = (int *)0xE680;
    sig[0] = 0x4353;
    sig[1] = 0x5352;
    sig[2] = 1;

    puts("FIO READY");
    getchar();          /* session disk-swap point */

    h = fopen("FIO.TXT", "w");
    pw(0, h != 0);
    if (h) {
        for (i = 0; i < 600; i++)
            fputc(i % 251, h);
        pw(1, fclose(h));
    } else {
        pw(1, -9);
    }

    h = fopen("FIO.TXT", "r");
    pw(2, h != 0);
    n = 0;
    sum = 0;
    if (h) {
        c = fgetc(h);
        while (c >= 0) {
            n++;
            sum = (sum + c) % 10000;
            c = fgetc(h);
        }
        pw(5, c);       /* EOF = -1 */
        fclose(h);
    } else {
        pw(5, -9);
    }
    pw(3, n);
    pw(4, sum);

    pw(6, fopen("NOSUCH.TXT", "r") != 0);

    /* "map" may sit at argv[0] (compiled launch) or
       later (SCI -s form puts the source name first) */
    map = 0;
    for (i = 0; i < argc; i++) {
        s = argv[i];
        if (s[0] == 'm' && s[1] == 'a' && s[2] == 'p'
            && s[3] == 0)
            map = 1;
    }
    if (map) {
        h = fopen("ABCDEFGHIJ", "w");
        if (h) {
            fputc('X', h);
            fclose(h);
            h = fopen("ABCDEFGH.IJ", "r");
            if (h) {
                pw(7, fgetc(h));
                fclose(h);
            } else {
                pw(7, -2);
            }
        } else {
            pw(7, -3);
        }
    } else {
        pw(7, 0);
    }

    puts("FIO DONE");
    return 0;
}
