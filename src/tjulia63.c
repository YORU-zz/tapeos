/* tjulia63.c - Tiny Julia run/repl helpers */
#include "tjulia.h"
void run_source(char *s)
{
    lex_init(s);
    parse_block(1);
    vsp--;
}
static int count_word(char *s, char *w)
{
    int i, j, n, wl;
    n = 0;
    wl = s_len(w);
    for (i = 0; s[i]; i++) {
        if (i > 0 && ((s[i - 1] >= 'a' &&
                       s[i - 1] <= 'z') ||
                      (s[i - 1] >= 'A' &&
                       s[i - 1] <= 'Z') ||
                      s[i - 1] == '_'))
            continue;
        for (j = 0; j < wl; j++)
            if (s[i + j] != w[j]) break;
        if (j == wl) {
            int after;
            after = s[i + wl] & 255;
            if (!((after >= 'a' && after <= 'z') ||
                  (after >= 'A' && after <= 'Z') ||
                  (after >= '0' && after <= '9') ||
                  after == '_' || after == '!'))
                n++;
        }
    }
    return n;
}
int block_balance(char *s)
{
    return count_word(s, "function") +
           count_word(s, "if") +
           count_word(s, "for") +
           count_word(s, "while") +
           count_word(s, "begin") +
           count_word(s, "let") +
           count_word(s, "try") +
           count_word(s, "struct") +
           count_word(s, "module") +
           count_word(s, "do") -
           count_word(s, "end");
}
