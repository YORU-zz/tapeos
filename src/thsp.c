/* thsp.c - Tiny HSP: a small HSP (Hot Soup
 * Processor) compatible interpreter for TapeOS,
 * written in C for CC.
 * Reproduction-side flavour (language shelf),
 * not a novel mechanism.
 *
 * HSP core subset for a text console: mes,
 * variables and arrays (dim/sdim, a.i / a(i)),
 * string handling, repeat/loop with cnt,
 * while/wend, do/until, if/else with braces,
 * switch/case, goto/gosub with *labels,
 * #deffunc/#defcfunc, #define/#include,
 * note commands, rnd and string functions.
 * Integers are 16-bit; no floating point, no
 * GUI objects (button/input boxes), no graphics
 * windows: screen/boxf and friends are accepted
 * as no-ops on the text console (see
 * docs/lang-tinyhsp.md for the full matrix).
 *
 * Usage (82 argument convention; argument
 * form runs to completion, no interactive
 * input; stdout is the program's own output):
 *   THSP FILE.HSP [ARGS...]
 *   THSP -c 'mes "hi"'
 *   THSP -V
 *   THSP            (interactive, end to exit)
 */
#include "thsp.h"
#ifdef TH_HOST
int __cc_conout(int c) { putchar(c); return c; }
int __cc_keyin(void) { int c = getchar(); return c < 0 ? 13 : c; }
int __cc_getlin(char *buf, int max)
{
    int n;
    if (!fgets(buf, max, stdin)) return -1;
    n = (int)strlen(buf);
    while (n > 0 && (buf[n-1] == '\n' || buf[n-1] == '\r'))
        buf[--n] = 0;
    return n;
}
int __cc_peek(int a) { (void)a; return 0; }
int __cc_poke(int a, int v) { (void)a; return v; }
int __cc_peek16(int a) { (void)a; return 0; }
int __cc_poke16(int a, int v) { (void)a; return v; }
int __cc_fs_begin(void) { return -1; }
int __cc_fs_find(void) { return 0; }
int __cc_blk_read(int d, int r, char *b)
{ (void)d; (void)r; (void)b; return -1; }
#endif

char srcbuf[SRCSZ];
char scratch[SCRSZ];
char *lexsrc;
int lexpos;
int lexline;
int toktype;
int tokval;
int tokfrac;
char toktext[VARNAMELEN + 8];
char tokstr[VALSTRSZ];
int err;
char *errmsg;
int errline;
int exitcode;
int flow;
int flowdepth;
int framedepth;
int progargc;
char **progargv;
int interactive;

char varname[MAXVAR][VARNAMELEN];
int vartype[MAXVAR];
int vardim1[MAXVAR];
int vardim2[MAXVAR];
int varoff[MAXVAR];
int nvar;
int intpool[MAXINTPOOL];
int nintpool;
char strpool[MAXSTRSLOT][STRSLOTSZ];
int nstrpool;

char labname[MAXLABEL][VARNAMELEN];
int labpos[MAXLABEL];
int nlabel;
char funcname[MAXFUNC][VARNAMELEN];
int funcpos[MAXFUNC];
int funcnparam[MAXFUNC];
char funcparam[MAXFUNC][MAXPARAM][VARNAMELEN];
int funcptype[MAXFUNC][MAXPARAM];
int funcisvalue[MAXFUNC];
int nfunc;
char defname[MAXDEFINE][VARNAMELEN];
char deftext[MAXDEFINE][40];
int ndefine;
int enumval;

int valtype[MAXVAL];
int valint[MAXVAL];
char valstr[MAXVAL][VALSTRSZ];
int nval;

int sys_stat;
char sys_refstr[VALSTRSZ];
int sys_strsize;
int notevar;
int rndseed;
int curx;
int cury;
int pendx;
int calldepth;
int gosubpos[16];
int gosubdepth[16];
int ngosub;
char linebuf[160];

int s_len(char *s)
{
    int n;
    n = 0;
    while (s[n]) n++;
    return n;
}
int s_eq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i]) i++;
    return a[i] == b[i];
}
static int lower1(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}
int s_eqci(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] &&
           lower1(a[i] & 255) == lower1(b[i] & 255))
        i++;
    return lower1(a[i] & 255) == lower1(b[i] & 255);
}
void s_copy(char *d, char *s, int cap)
{
    int i;
    i = 0;
    while (i < cap - 1 && s[i]) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
void s_cat(char *d, char *s, int cap)
{
    int i;
    int j;
    i = s_len(d);
    j = 0;
    while (i < cap - 1 && s[j]) {
        d[i] = s[j];
        i++;
        j++;
    }
    d[i] = 0;
}
int s_cmp(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i]) i++;
    return (a[i] & 255) - (b[i] & 255);
}
int norm16(int v)
{
    v = v & 65535;
    if (v >= 32768) v = v - 65536;
    return v;
}
void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++) {
        __cc_conout(s[i] & 255);
        if (s[i] == '\n') { curx = 0; cury++; }
        else if (s[i] != '\r') curx++;
    }
}
void out_n(int v)
{
    char b[16];
    int i;
    int neg;
    unsigned int u;
    neg = 0;
    u = (unsigned int)v;
    if (v < 0) { neg = 1; u = (unsigned int)(-v); }
    i = 15;
    b[i] = 0;
    if (u == 0) { i--; b[i] = '0'; }
    while (u > 0) {
        i--;
        b[i] = '0' + (int)(u % 10);
        u = u / 10;
    }
    if (neg) { i--; b[i] = '-'; }
    out_s(&b[i]);
}
void seterr(char *m)
{
    if (!err) {
        err = 1;
        errmsg = m;
        errline = lexline;
    }
}

/* ---- lexer ---- */
static int is_idstart(int c)
{
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') || c == '_';
}
static int is_idchar(int c)
{
    return is_idstart(c) || (c >= '0' && c <= '9');
}
void lex_save(int *pos, int *line)
{
    *pos = lexpos;
    *line = lexline;
}
void lex_restore(int pos, int line)
{
    lexpos = pos;
    lexline = line;
}
void lex_next(void)
{
    tokfrac = -1;
    int c;
    int i;
    tokval = 0;
    toktext[0] = 0;
    tokstr[0] = 0;
    for (;;) {
        c = lexsrc[lexpos] & 255;
        if (c == ' ' || c == '\t' || c == '\r') {
            lexpos++;
            continue;
        }
        if (c == ';') {
            while (lexsrc[lexpos] &&
                   lexsrc[lexpos] != '\n')
                lexpos++;
            continue;
        }
        if (c == '/' && lexsrc[lexpos + 1] == '/') {
            while (lexsrc[lexpos] &&
                   lexsrc[lexpos] != '\n')
                lexpos++;
            continue;
        }
        if (c == '/' && lexsrc[lexpos + 1] == '*') {
            lexpos += 2;
            while (lexsrc[lexpos] &&
                   !(lexsrc[lexpos] == '*' &&
                     lexsrc[lexpos + 1] == '/')) {
                if (lexsrc[lexpos] == '\n') lexline++;
                lexpos++;
            }
            if (lexsrc[lexpos]) lexpos += 2;
            continue;
        }
        break;
    }
    c = lexsrc[lexpos] & 255;
    if (c == 0) { toktype = T_EOF; return; }
    if (c == '\n') {
        lexpos++;
        lexline++;
        toktype = T_EOL;
        return;
    }
    if (c == '"') {
        lexpos++;
        i = 0;
        while (lexsrc[lexpos] && lexsrc[lexpos] != '"' &&
               lexsrc[lexpos] != '\n') {
            if (lexsrc[lexpos] == '\\' &&
                lexsrc[lexpos + 1]) {
                lexpos++;
                c = lexsrc[lexpos] & 255;
                if (c == 'n') c = '\n';
                else if (c == 't') c = '\t';
                else if (c == 'r') c = '\r';
            } else {
                c = lexsrc[lexpos] & 255;
            }
            if (i < VALSTRSZ - 1) tokstr[i++] = c;
            lexpos++;
        }
        tokstr[i] = 0;
        if (lexsrc[lexpos] == '"') lexpos++;
        else seterr("unterminated string");
        toktype = T_STR;
        return;
    }
    if (c == '\'') {
        /* character literal 'a' */
        lexpos++;
        tokval = lexsrc[lexpos] & 255;
        if (tokval == '\\') {
            lexpos++;
            tokval = lexsrc[lexpos] & 255;
            if (tokval == 'n') tokval = '\n';
            else if (tokval == 't') tokval = '\t';
            else if (tokval == 'r') tokval = '\r';
        }
        lexpos++;
        if (lexsrc[lexpos] == '\'') lexpos++;
        toktype = T_NUM;
        return;
    }
    if (c >= '0' && c <= '9') {
        int v;
        v = 0;
        if (c == '0' &&
            (lexsrc[lexpos + 1] == 'x' ||
             lexsrc[lexpos + 1] == 'X')) {
            lexpos += 2;
            for (;;) {
                c = lower1(lexsrc[lexpos] & 255);
                if (c >= '0' && c <= '9')
                    v = v * 16 + c - '0';
                else if (c >= 'a' && c <= 'f')
                    v = v * 16 + c - 'a' + 10;
                else break;
                lexpos++;
            }
        } else {
            while (lexsrc[lexpos] >= '0' &&
                   lexsrc[lexpos] <= '9') {
                v = v * 10 + lexsrc[lexpos] - '0';
                lexpos++;
            }
            if (lexsrc[lexpos] == '.') {
                /* no float: 1.5 truncates to 1,
                   but a.0 index form is an ident
                   followed by .digit, not this */
                int save;
                save = lexpos;
                lexpos++;
                if (lexsrc[lexpos] >= '0' &&
                    lexsrc[lexpos] <= '9') {
                    /* keep the fraction: in the
                       a.2.1 index form it is the
                       second index (parse_index_pub
                       reads tokfrac); as a float
                       literal it is truncated */
                    tokfrac = 0;
                    while (lexsrc[lexpos] >= '0' &&
                           lexsrc[lexpos] <= '9') {
                        tokfrac = tokfrac * 10 +
                            lexsrc[lexpos] - '0';
                        lexpos++;
                    }
                } else {
                    lexpos = save;
                }
            }
        }
        tokval = norm16(v);
        toktype = T_NUM;
        return;
    }
    if (c == '$' &&
        is_idchar(lexsrc[lexpos + 1] & 255)) {
        int v;
        v = 0;
        lexpos++;
        for (;;) {
            c = lower1(lexsrc[lexpos] & 255);
            if (c >= '0' && c <= '9')
                v = v * 16 + c - '0';
            else if (c >= 'a' && c <= 'f')
                v = v * 16 + c - 'a' + 10;
            else break;
            lexpos++;
        }
        tokval = norm16(v);
        toktype = T_NUM;
        return;
    }
    if (is_idstart(c)) {
        i = 0;
        while (is_idchar(lexsrc[lexpos] & 255)) {
            if (i < VARNAMELEN - 1)
                toktext[i++] =
                    lower1(lexsrc[lexpos] & 255);
            lexpos++;
        }
        toktext[i] = 0;
        toktype = T_ID;
        return;
    }
    /* symbols */
    lexpos++;
    toktype = T_SYM;
    tokval = c;
    c = lexsrc[lexpos] & 255;
    if (tokval == '=' && c == '=') {
        lexpos++; tokval = SY_EQ;
    } else if (tokval == '!' && c == '=') {
        lexpos++; tokval = SY_NE;
    } else if (tokval == '<' && c == '=') {
        lexpos++; tokval = SY_LE;
    } else if (tokval == '>' && c == '=') {
        lexpos++; tokval = SY_GE;
    } else if (tokval == '<' && c == '>') {
        lexpos++; tokval = SY_NE;
    } else if (tokval == '<' && c == '<') {
        lexpos++; tokval = SY_SHL;
    } else if (tokval == '>' && c == '>') {
        lexpos++; tokval = SY_SHR;
    } else if (tokval == '&' && c == '&') {
        lexpos++; tokval = SY_AND;
    } else if (tokval == '|' && c == '|') {
        lexpos++; tokval = SY_OR;
    } else if (tokval == '+' && c == '+') {
        lexpos++; tokval = SY_INC;
    } else if (tokval == '-' && c == '-') {
        lexpos++; tokval = SY_DEC;
    } else if (tokval == '+' && c == '=') {
        lexpos++; tokval = SY_AADD;
    } else if (tokval == '-' && c == '=') {
        lexpos++; tokval = SY_ASUB;
    } else if (tokval == '*' && c == '=') {
        lexpos++; tokval = SY_AMUL;
    } else if (tokval == '/' && c == '=') {
        lexpos++; tokval = SY_ADIV;
    } else if (tokval == '\\' && c == '=') {
        lexpos++; tokval = SY_AMOD;
    }
}
int lex_peek_type(void)
{
    int pos;
    int line;
    int t;
    lex_save(&pos, &line);
    lex_next();
    t = toktype;
    lex_restore(pos, line);
    return t;
}
int lex_peek_sym(void)
{
    int pos;
    int line;
    int t;
    lex_save(&pos, &line);
    lex_next();
    t = (toktype == T_SYM) ? tokval : -1;
    lex_restore(pos, line);
    return t;
}
int is_sep(void)
{
    int t;
    t = lex_peek_type();
    return t == T_EOL || t == T_EOF ||
           lex_peek_sym() == ':';
}
void skip_seps(void)
{
    for (;;) {
        if (lex_peek_type() == T_EOL) lex_next();
        else if (lex_peek_sym() == ':') lex_next();
        else break;
    }
}

