/* tjulia32.c - Tiny Julia string literal */
#include "tjulia.h"

extern int lastident;
static int unescape_c(int c)
{
    if (c == 'n') return '\n';
    if (c == 't') return '\t';
    if (c == 'r') return '\r';
    if (c == '0') return 0;
    if (c == 'a') return 7;
    if (c == 'b') return 8;
    if (c == 'f') return 12;
    if (c == 'v') return 11;
    if (c == 'e') return 27;
    return c;
}
/* string literal with interpolation; tokstr raw */
void eval_string_literal(int eval)
{
    char raw[32];
    char res[128];
    int i, j;
    s_copy(raw, tokstr, 32);
    next_tok();
    lvkind = 0;
    if (!eval) { push_nothing(); return; }
    i = 0;
    j = 0;
    while (raw[i] && j < 250) {
        if (raw[i] == '\\' && raw[i + 1]) {
            res[j++] = unescape_c(raw[i + 1] & 255);
            i += 2;
        } else if (raw[i] == '$' &&
                   (raw[i + 1] == '(' ||
                    (raw[i + 1] >= 'a' &&
                     raw[i + 1] <= 'z') ||
                    (raw[i + 1] >= 'A' &&
                     raw[i + 1] <= 'Z') ||
                    raw[i + 1] == '_')) {
            char sub[96];
            char vb[128];
            int k;
            if (raw[i + 1] == '(') {
                int nest;
                nest = 1;
                i += 2;
                k = 0;
                while (raw[i] && nest > 0) {
                    if (raw[i] == '(') nest++;
                    if (raw[i] == ')') {
                        nest--;
                        if (nest == 0) { i++; break; }
                    }
                    if (k < 158) sub[k++] = raw[i];
                    i++;
                }
                sub[k] = 0;
            } else {
                i++;
                k = 0;
                while ((raw[i] >= 'a' && raw[i] <= 'z') ||
                       (raw[i] >= 'A' && raw[i] <= 'Z') ||
                       (raw[i] >= '0' && raw[i] <= '9') ||
                       raw[i] == '_') {
                    if (k < 158) sub[k++] = raw[i];
                    i++;
                }
                sub[k] = 0;
            }
            {
                int st[6];
                char ss[32];
                char *oldsrc;
                oldsrc = src;
                state_save(st, ss);
                lex_init(sub);
                parse_expr(1);
                val_to_str(vst[vsp - 1], vsa[vsp - 1],
                           vsb[vsp - 1], vb, 128, 0);
                vsp--;
                state_restore(oldsrc, st, ss);
            }
            for (k = 0; vb[k] && j < 250; k++)
                res[j++] = vb[k];
        } else {
            res[j++] = raw[i++];
        }
    }
    res[j] = 0;
    push_str(res);
}
void parse_primary(int eval);
void parse_postfix(int eval);
void parse_pow(int eval);
void parse_mul(int eval);
void parse_add(int eval);
void parse_range_expr(int eval);
void parse_cmp(int eval);
void parse_and(int eval);
void parse_or(int eval);
void parse_pipe(int eval);
void parse_ternary(int eval);
void parse_pair(int eval);
int parse_anon(int eval, int *params, int npar);
int parse_anon_block(int eval, int *params, int npar);
int parse_comprehension(int eval, int *st, char *ss,
                        char *exprsrc);
int try_generator_arg(int eval);

