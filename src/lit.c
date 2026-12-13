/* lit.c -- Small-C sample: numeric and escape literals
   (roadmap 106). Octal numbers (0 prefix) already
   existed; the \0nnn octal escape and the \xhh hex
   escape are new. Words under "SCRS" at 0xE688 + 2*i:
     010 = 8, 0377 = 255, 0x1f = 31, 123,
     '\0101' = 65, '\x41' = 65, '\x1f' = 31, '\0' = 0,
     '\n' = 10, '\t' = 9, '\r' = 13,
     "A\0102\x43D"[1] = 66, [2] = 67,
     "\x41B"[1] = 66 ('B': \x takes at most 2 digits),
     "\08"[1] = 56 ('8': not an octal digit, kept),
     "\xg"[0] = 120 ('x': no hex digit, kept as before),
     '\\' = 92, '\'' = 39, '\"' = 34, '\a' = 97 ('a'),
     '\0377' = 255, '\0400' = 0 (wraps modulo 256),
     '\xFF' = 255, 010 + 0x10 + 10 = 34.
   The same source runs under SCC and SCI. */

int *sig;

void pw(int i, int v)
{
    sig[4 + i] = v;
}

int main()
{
    char *s;

    sig = (int *)0xE680;
    sig[0] = 0x4353;
    sig[1] = 0x5352;
    sig[2] = 1;

    pw(0, 010);
    pw(1, 0377);
    pw(2, 0x1f);
    pw(3, 123);
    pw(4, '\0101');
    pw(5, '\x41');
    pw(6, '\x1f');
    pw(7, '\0');
    pw(8, '\n');
    pw(9, '\t');
    pw(10, '\r');
    s = "A\0102\x43D";
    pw(11, s[1]);
    pw(12, s[2]);
    s = "\x41B";
    pw(13, s[1]);
    s = "\08";
    pw(14, s[1]);
    s = "\xg";
    pw(15, s[0]);
    pw(16, '\\');
    pw(17, '\'');
    pw(18, '\"');
    pw(19, '\a');
    pw(20, '\0377');
    pw(21, '\0400');
    pw(22, '\xFF');
    pw(23, 010 + 0x10 + 10);
    puts("LIT DONE");
    return 0;
}
