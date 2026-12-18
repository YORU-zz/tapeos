/* tash.c - TASH core: strings, variables,
 * tokenizer, word expansion, main.
 * POSIX sh subset; see docs/lang-tash.md. */
#include "tash.h"

int s_len(char *s)
{
    int n;
    n = 0;
    while (s[n])
        n++;
    return n;
}
int s_eq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return a[i] == b[i];
}
void s_cpy(char *d, char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
void s_ncpy(char *d, char *s, int n)
{
    int i;
    i = 0;
    while (s[i] && i < n - 1) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
int s_cmp(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return (a[i] & 255) - (b[i] & 255);
}
void out_c(int c)
{
    if (capon) {
        if (caplen < CAPSZ - 1) {
            capbuf[caplen] = c;
            caplen++;
            capbuf[caplen] = 0;
        }
        return;
    }
    if (c == '\n')
        __cc_conout('\r');
    __cc_conout(c);
}
void out_s(char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        out_c(s[i] & 255);
        i++;
    }
}
void itoa_(int v, char *buf)
{
    char tmp[12];
    int i;
    int n;
    int neg;
    neg = 0;
    if (v < 0) {
        neg = 1;
        v = -v;
    }
    i = 0;
    if (v == 0)
        tmp[i++] = '0';
    while (v > 0) {
        tmp[i++] = '0' + v % 10;
        v = v / 10;
    }
    n = 0;
    if (neg)
        buf[n++] = '-';
    while (i > 0) {
        i--;
        buf[n++] = tmp[i];
    }
    buf[n] = 0;
}
void out_i(int v)
{
    char buf[12];
    itoa_(v, buf);
    out_s(buf);
}
int is_name_start(int c)
{
    return (c >= 'A' && c <= 'Z') ||
        (c >= 'a' && c <= 'z') || c == '_';
}
int is_name_char(int c)
{
    return is_name_start(c) || is_digit(c);
}
int is_digit(int c)
{
    return c >= '0' && c <= '9';
}
int atoi_(char *s)
{
    int v;
    int neg;
    v = 0;
    neg = 0;
    while (*s == ' ' || *s == '\t')
        s++;
    if (*s == '-') {
        neg = 1;
        s++;
    } else if (*s == '+')
        s++;
    while (is_digit(*s & 255)) {
        v = v * 10 + (*s - '0');
        s++;
    }
    return neg ? -v : v;
}

/* variables: frame 0 = global, >0 = function local */
static int find_var(char *name, int frame)
{
    int i;
    for (i = 0; i < nvar; i++)
        if (vframe[i] == frame &&
            s_eq(vname[i], name))
            return i;
    return -1;
}
char *get_var(char *name)
{
    int i;
    if (curframe > 0) {
        i = find_var(name, curframe);
        if (i >= 0)
            return vval[i];
    }
    i = find_var(name, 0);
    if (i >= 0)
        return vval[i];
    return NULL;
}
void set_var_exp(char *name, char *val, int exp)
{
    int i;
    int frame;
    frame = 0;
    if (curframe > 0 &&
        find_var(name, curframe) >= 0)
        frame = curframe;
    i = find_var(name, frame);
    if (i < 0) {
        if (nvar >= MAXVAR)
            return;
        i = nvar;
        nvar++;
        s_ncpy(vname[i], name, 16);
        vframe[i] = frame;
        vexp[i] = 0;
    }
    s_ncpy(vval[i], val, FIELDSZ);
    if (exp >= 0)
        vexp[i] = exp;
}
void set_var(char *name, char *val)
{
    set_var_exp(name, val, -1);
}
int unset_var(char *name)
{
    int i;
    i = -1;
    if (curframe > 0)
        i = find_var(name, curframe);
    if (i < 0)
        i = find_var(name, 0);
    if (i < 0)
        return 0;
    vframe[i] = -1;
    vname[i][0] = 0;
    return 1;
}

/* tokenizer: words keep quotes/expansions raw */
void add_tok(int type, char *start, int len)
{
    int i;
    if (ntok >= MAXTOK)
        return;
    toktype[ntok] = type;
    toktext[ntok] = tokpool + tokp;
    for (i = 0; i < len && tokp < TOKPOOL - 2; i++) {
        tokpool[tokp] = start[i];
        tokp++;
    }
    tokpool[tokp] = 0;
    tokp++;
    ntok++;
}


/* keyword helpers: resident so that string
   literals passed from overlay callers stay
   valid (no overlay swap on the call) */
int is_word(int i, char *w)
{
    return toktype[i] == TK_WORD &&
        s_eq(toktext[i], w);
}
int skip_sep(int i, int e)
{
    while (i < e && (toktype[i] == TK_SEMI ||
                     toktype[i] == TK_NL ||
                     toktype[i] == TK_AMP))
        i++;
    return i;
}
/* find keyword at nesting depth 0 in [s,e);
   returns index or -1 */
int find_kw(int s, int e, char *kw)
{
    int i;
    int depth;
    depth = 0;
    for (i = s; i < e; i++) {
        if (toktype[i] == TK_LP ||
            toktype[i] == TK_LB)
            depth++;
        else if (toktype[i] == TK_RP ||
                 toktype[i] == TK_RB)
            depth--;
        else if (depth == 0 && toktype[i] == TK_WORD) {
            if (s_eq(toktext[i], "if") ||
                s_eq(toktext[i], "while") ||
                s_eq(toktext[i], "until") ||
                s_eq(toktext[i], "for") ||
                s_eq(toktext[i], "case"))
                depth++;
            else if (s_eq(toktext[i], "fi") ||
                     s_eq(toktext[i], "done") ||
                     s_eq(toktext[i], "esac"))
                depth--;
            else if (s_eq(toktext[i], kw))
                return i;
        }
    }
    return -1;
}
/* end (exclusive) of compound starting at s,
   whose closer keyword is close; nested same
   family counted. */
int compound_end(int s, int e, char *open1,
                        char *open2, char *close)
{
    int i;
    int depth;
    depth = 0;
    for (i = s; i < e; i++) {
        if (toktype[i] != TK_WORD)
            continue;
        if (s_eq(toktext[i], open1) ||
            (open2 && s_eq(toktext[i], open2)))
            depth++;
        else if (s_eq(toktext[i], close)) {
            depth--;
            if (depth == 0)
                return i + 1;
        }
    }
    return e;
}
int brace_end(int s, int e, int open_t,
                     int close_t)
{
    int i;
    int depth;
    depth = 0;
    for (i = s; i < e; i++) {
        if (toktype[i] == open_t)
            depth++;
        else if (toktype[i] == close_t) {
            depth--;
            if (depth == 0)
                return i + 1;
        }
    }
    return e;
}


void exp_putc(int c)
{
    if (explen < 127) {
        expbuf[explen] = c;
        explen++;
        expbuf[explen] = 0;
    }
}
void exp_puts(char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        exp_putc(s[i] & 255);
        i++;
    }
}
