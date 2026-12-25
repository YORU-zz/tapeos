/* tupl.c - TUPL: Tiny Update Propagation
 * Language (formerly TIAD, renamed 2026-12-19
 * when TIAD became the pad GUI environment).
 * Text pads connected by slots; when a pad value
 * changes, the update propagates along slot
 * references and dependent pads recompute and
 * re-render (dataflow / reactive model, after
 * Tanaka Yuzuru's IntelligentPad; wish 54).
 * This is a reproduction-side flavour addition,
 * not a novel mechanism.
 *
 * Pad file format (one pad per line):
 *   NAME = 100              value pad (integer)
 *   NAME = "text"           string value pad
 *   @NAME !CMD args         command action pad:
 *                           run CMD (template
 *                           rendered) on change
 *   NAME := PRICE + TAX     computed pad (expr)
 *   NAME ~= Total {TOTAL}   text pad (template)
 *   @NAME changed to {NAME} action pad: when NAME
 *                           changes, print the
 *                           rendered template
 *   ; comment
 * Expression: integers, pad references, + - * / %,
 * parentheses, unary minus.  Division by zero and
 * references to text pads are errors.
 *
 * Usage (82 argument convention; argument form
 * runs to completion with no interactive input):
 *   TUPL FILE               list all pads
 *   TUPL FILE get NAME      print one pad
 *   TUPL FILE set N V ...   set value pads, then
 *                           propagate; print the
 *                           pads that changed and
 *                           fire action pads
 *   TUPL -V                 banner
 */
#define NULL 0
/* No stdio library is linked; the pad file
 * is read through the legacy FS services in
 * tupl2.c (root only, name 1-10 chars), so
 * no .CFIO load is needed. */
int __cc_conout(int c);

#define MAXPAD 24
#define MAXACT 8
#define NAMELEN 13
#define BODYLEN 65

/* pad kinds */
#define K_VALUE 0
#define K_EXPR 1
#define K_TEXT 2
#define K_STR 3
int system2(char *cmd);

static char pname[MAXPAD][NAMELEN];
static char pbody[MAXPAD][BODYLEN];
static int pkind[MAXPAD];
static int pval[MAXPAD];
static int npad;

char tupl_aname[MAXACT][NAMELEN];
char tupl_abody[MAXACT][BODYLEN];
int tupl_nact;

int tupl_s_len(char *s)
{
    int n;
    n = 0;
    while (s[n])
        n++;
    return n;
}
static int s_eq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return a[i] == b[i];
}
void tupl_s_cpy(char *d, char *s)
{
    int i;
    i = 0;
    while (s[i]) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
static void s_cat(char *d, char *s)
{
    tupl_s_cpy(d + tupl_s_len(d), s);
}
void tupl_s_ncpy(char *d, char *s, int n)
{
    int i;
    i = 0;
    while (i < n - 1 && s[i]) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
static int s_has(char *hay, char *needle)
{
    int i;
    int j;
    for (i = 0; hay[i]; i++) {
        j = 0;
        while (needle[j] && hay[i + j] == needle[j])
            j++;
        if (needle[j] == 0)
            return 1;
    }
    return 0;
}
static int s_atoi(char *s)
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
    }
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s - '0');
        s++;
    }
    return neg ? -v : v;
}
static void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++)
        __cc_conout(s[i]);
}
static void out_i(int v)
{
    char b[16];
    int i;
    int neg;
    neg = 0;
    if (v < 0) { neg = 1; v = -v; }
    i = 15;
    b[i] = 0;
    if (v == 0)
        b[--i] = '0';
    while (v > 0) {
        b[--i] = '0' + v % 10;
        v = v / 10;
    }
    if (neg)
        b[--i] = '-';
    out_s(&b[i]);
}
static void err_s(char *s) { out_s(s); }

static char *ep;        /* expression cursor */
static int eerr;

static int find_pad(char *name)
{
    int i;
    for (i = 0; i < npad; i++)
        if (s_eq(pname[i], name))
            return i;
    return -1;
}

static int is_name_start(int c)
{
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') || c == '_';
}

int tupl_is_name_char(int c)
{
    return is_name_start(c) ||
           (c >= '0' && c <= '9');
}

static void skip_ws(void)
{
    while (*ep == ' ' || *ep == '\t')
        ep++;
}

static int parse_expr(void);

static int parse_atom(void)
{
    int v;
    int i;
    char name[NAMELEN];
    skip_ws();
    if (*ep == '(') {
        ep++;
        v = parse_expr();
        skip_ws();
        if (*ep != ')')
            eerr = 1;
        else
            ep++;
        return v;
    }
    if (*ep == '-') {
        ep++;
        return -parse_atom();
    }
    if (*ep == '+') {
        ep++;
        return parse_atom();
    }
    if (*ep >= '0' && *ep <= '9') {
        v = 0;
        while (*ep >= '0' && *ep <= '9') {
            v = v * 10 + (*ep - '0');
            ep++;
        }
        return v;
    }
    if (is_name_start(*ep)) {
        i = 0;
        while (tupl_is_name_char(*ep) && i < NAMELEN - 1)
            name[i++] = *ep++;
        name[i] = 0;
        i = find_pad(name);
        if (i < 0 || pkind[i] == K_TEXT ||
            pkind[i] == K_STR) {
            eerr = 1;
            return 0;
        }
        return pval[i];
    }
    eerr = 1;
    return 0;
}

static int parse_term(void)
{
    int v;
    int r;
    int op;
    v = parse_atom();
    for (;;) {
        skip_ws();
        op = *ep;
        if (op != '*' && op != '/' && op != '%')
            return v;
        ep++;
        r = parse_atom();
        if (op == '*')
            v = v * r;
        else if (r == 0) {
            eerr = 1;
            return 0;
        } else if (op == '/')
            v = v / r;
        else
            v = v % r;
    }
}

static int parse_expr(void)
{
    int v;
    int op;
    v = parse_term();
    for (;;) {
        skip_ws();
        op = *ep;
        if (op != '+' && op != '-')
            return v;
        ep++;
        if (op == '+')
            v = v + parse_term();
        else
            v = v - parse_term();
    }
}

static int eval_pad(int i)
{
    int v;
    ep = pbody[i];
    eerr = 0;
    v = parse_expr();
    skip_ws();
    if (*ep != 0)
        eerr = 1;
    return v;
}

/* Render a text template: {NAME} inserts the pad
 * value (integer) or the rendered text pad.  The
 * depth cap turns reference cycles into an error
 * instead of an endless loop. */
static int render(char *tmpl, char *out, int cap,
                  int depth)
{
    int o;
    int i;
    int j;
    char name[NAMELEN];
    char num[16];
    char sub[BODYLEN];
    o = 0;
    if (depth > MAXPAD)
        return -1;
    while (*tmpl && o < cap - 1) {
        if (*tmpl == '{') {
            tmpl++;
            i = 0;
            while (*tmpl && *tmpl != '}' &&
                   i < NAMELEN - 1)
                name[i++] = *tmpl++;
            name[i] = 0;
            if (*tmpl != '}')
                return -1;
            tmpl++;
            j = find_pad(name);
            if (j < 0)
                return -1;
            if (pkind[j] == K_STR) {
                i = 0;
                while (pbody[j][i] && o < cap - 1)
                    out[o++] = pbody[j][i++];
            } else if (pkind[j] == K_TEXT) {
                if (render(pbody[j], sub,
                           BODYLEN, depth + 1) < 0)
                    return -1;
                i = 0;
                while (sub[i] && o < cap - 1)
                    out[o++] = sub[i++];
            } else {
                {
                int vv;
                int ni;
                vv = pval[j];
                ni = 15;
                num[ni] = 0;
                if (vv == 0)
                    num[--ni] = '0';
                if (vv < 0)
                    vv = -vv;
                while (vv > 0) {
                    num[--ni] = '0' + vv % 10;
                    vv = vv / 10;
                }
                if (pval[j] < 0)
                    num[--ni] = '-';
                tupl_s_cpy(num, &num[ni]);
            }
                i = 0;
                while (num[i] && o < cap - 1)
                    out[o++] = num[i++];
            }
        } else {
            out[o++] = *tmpl++;
        }
    }
    out[o] = 0;
    return o;
}

static void print_pad(int i)
{
    char buf[BODYLEN + 32];
    if (pkind[i] == K_STR) {
        out_s(pname[i]);
        out_s("=");
        out_s(pbody[i]);
        out_s("\r\n");
    } else if (pkind[i] == K_TEXT) {
        out_s(pname[i]);
        out_s("=");
        if (render(pbody[i], buf, sizeof(buf), 0) < 0)
            out_s("<error>");
        else
            out_s(buf);
        out_s("\r\n");
    } else {
        out_s(pname[i]);
        out_s("=");
        out_i(pval[i]);
        out_s("\r\n");
    }
}

/* Propagate: recompute computed pads until stable.
 * Returns 0, or -1 on error / cycle (no stable
 * state within npad+2 rounds).  When changed[] is
 * given it records pads whose value moved. */
static int propagate(int *changed)
{
    int round;
    int i;
    int v;
    int moved;
    for (round = 0; round < npad + 2; round++) {
        moved = 0;
        for (i = 0; i < npad; i++) {
            if (pkind[i] != K_EXPR)
                continue;
            v = eval_pad(i);
            if (eerr)
                return -1;
            if (v != pval[i]) {
                pval[i] = v;
                moved = 1;
                if (changed != NULL)
                    changed[i] = 1;
            }
        }
        if (!moved)
            return 0;
    }
    return -1;
}

int tupl_add_pad(char *name, int kind, char *body)
{
    int i;
    if (npad >= MAXPAD)
        return -1;
    if (find_pad(name) >= 0)
        return -1;
    i = npad++;
    tupl_s_cpy(pname[i], name);
    pkind[i] = kind;
    pval[i] = 0;
    tupl_s_ncpy(pbody[i], body, BODYLEN);
    pbody[i][BODYLEN - 1] = 0;
    if (kind == K_VALUE)
        pval[i] = s_atoi(body);
    return 0;
}

int tupl_load_pads(char *file);

int main(int argc, char **argv)
{
    int i;
    int j;
    int changed[MAXPAD];
    char buf[BODYLEN + 32];
    if (argc >= 1 &&
        (s_eq(argv[0], "-V") ||
         s_eq(argv[0], "--version"))) {
        out_s("TUPL\r\n");
        return 0;
    }
    if (argc < 1) {
        err_s("USAGE: TUPL FILE [get|set ...]\r\n");
        return 1;
    }
    npad = 0;
    tupl_nact = 0;
    if (tupl_load_pads(argv[0]) < 0) {
        err_s("TUPL: LOAD ERROR\r\n");
        return 1;
    }
    if (propagate(NULL) < 0) {
        err_s("TUPL: PROPAGATE ERROR\r\n");
        return 1;
    }
    if (argc == 1) {
        for (i = 0; i < npad; i++)
            print_pad(i);
        return 0;
    }
    if (s_eq(argv[1], "get")) {
        if (argc < 3)
            return 1;
        i = find_pad(argv[2]);
        if (i < 0)
            return 1;
        print_pad(i);
        return 0;
    }
    if (s_eq(argv[1], "set")) {
        for (i = 0; i < MAXPAD; i++)
            changed[i] = 0;
        for (i = 2; i + 1 < argc; i += 2) {
            j = find_pad(argv[i]);
            if (j < 0 || (pkind[j] != K_VALUE &&
                          pkind[j] != K_STR))
                return 1;
            if (pkind[j] == K_STR) {
                if (!s_eq(pbody[j], argv[i + 1])) {
                    tupl_s_ncpy(pbody[j],
                                argv[i + 1],
                                BODYLEN);
                    changed[j] = 1;
                }
            } else if (pval[j] !=
                       s_atoi(argv[i + 1])) {
                pval[j] = s_atoi(argv[i + 1]);
                changed[j] = 1;
            }
        }
        if (propagate(changed) < 0) {
err_s("TUPL: PROPAGATE ERROR\r\n");
            return 1;
        }
        for (i = 0; i < npad; i++)
            if (changed[i])
                print_pad(i);
        /* text pads re-render when a slot they use
         * changed; print them after the values */
        for (i = 0; i < npad; i++) {
            if (pkind[i] != K_TEXT)
                continue;
            for (j = 0; j < npad; j++) {
                if (!changed[j])
                    continue;
                tupl_s_cpy(buf, "{");
                s_cat(buf, pname[j]);
                s_cat(buf, "}");
                if (s_has(pbody[i], buf)) {
                    print_pad(i);
                    break;
                }
            }
        }
        /* action pads fire on change */
        for (i = 0; i < tupl_nact; i++) {
            j = find_pad(tupl_aname[i]);
            if (j >= 0 && changed[j]) {
                if (tupl_abody[i][0] == '!') {
                    if (render(tupl_abody[i] + 1,
                               buf, sizeof(buf),
                               0) >= 0)
                        system2(buf);
                } else if (render(tupl_abody[i],
                                  buf,
                                  sizeof(buf),
                                  0) >= 0) {
                    out_s(buf);
                    out_s("\r\n");
                }
            }
        }
        return 0;
    }
    err_s("USAGE: TUPL FILE [get|set ...]\r\n");
    return 1;
}
