/* tclas6.c - shared core part 2: comparison
 * expressions, printing, script loading */
#include "tclas.h"
static char secbuf[256];
int name_start(int c);
int name_char(int c);
static int call_builtin(char *name)
{
    int a;
    int b;
    skip_ws();
    if (*ep != '(') {
        seterr("builtin needs (");
        return 0;
    }
    ep++;
    a = parse_cmp();
    b = 0;
    skip_ws();
    if (*ep == ',') {
        ep++;
        b = parse_cmp();
    }
    skip_ws();
    if (*ep == ')')
        ep++;
    if (s_eq(name, "ABS"))
        return a < 0 ? -a : a;
    if (s_eq(name, "MOD"))
        return b == 0 ? 0 : a % b;
    if (s_eq(name, "MIN"))
        return a < b ? a : b;
    if (s_eq(name, "MAX"))
        return a > b ? a : b;
    if (s_eq(name, "SQR"))
        return a * a;
    seterr("unknown builtin");
    return 0;
}
static int parse_atom(void)
{
    char name[NAMELEN];
    int v;
    skip_ws();
    if (*ep == '(') {
        ep++;
        v = parse_cmp();
        skip_ws();
        if (*ep == ')')
            ep++;
        else
            seterr("missing )");
        return v;
    }
    if (*ep >= '0' && *ep <= '9') {
        v = 0;
        while (*ep >= '0' && *ep <= '9') {
            v = v * 10 + (*ep - '0');
            ep++;
        }
        /* swallow a fractional part: integers
           only, documented truncation */
        if (*ep == '.' && ep[1] >= '0' &&
            ep[1] <= '9') {
            ep++;
            while (*ep >= '0' && *ep <= '9')
                ep++;
        }
        return v;
    }
    if (*ep == '[' && mode == MODE_PASCAL) {
        /* set literal [1, 3..5] as a bitmask */
        int mask;
        ep++;
        mask = 0;
        skip_ws();
        if (*ep != ']')
            for (;;) {
                int lo;
                int hi;
                int k;
                lo = parse_cmp();
                hi = lo;
                skip_ws();
                if (ep[0] == '.' &&
                    ep[1] == '.') {
                    ep += 2;
                    hi = parse_cmp();
                }
                for (k = lo; k <= hi; k++)
                    if (k >= 0 && k < 15)
                        mask = mask | (1 << k);
                skip_ws();
                if (*ep == ',') {
                    ep++;
                    continue;
                }
                break;
            }
        skip_ws();
        if (*ep == ']')
            ep++;
        return mask;
    }
    if (name_start(*ep)) {
        read_name(name);
        /* Pascal record field name.field and
           pointer dereference name^ */
        if (mode == MODE_PASCAL) {
            skip_ws();
            if (*ep == '.' && ep[1] != '.' &&
                name_start(ep[1])) {
                char fld[NAMELEN];
                int j;
                int k;
                ep++;
                read_name(fld);
                j = s_len(name);
                if (j < NAMELEN - 2) {
                    name[j] = '.';
                    j++;
                    k = 0;
                    while (fld[k] &&
                           j < NAMELEN - 1) {
                        name[j] = fld[k];
                        j++;
                        k++;
                    }
                    name[j] = 0;
                }
            } else if (*ep == '^') {
                ep++;
                if (tclas_deref_hook)
                    return (*tclas_deref_hook)(
                        name);
                seterr("pointer not supported");
                return 0;
            }
        }
        if (s_eq(name, "TRUE"))
            return 1;
        if (s_eq(name, "FALSE"))
            return 0;
        if (s_eq(name, "ABS") || s_eq(name, "MOD") ||
            s_eq(name, "MIN") || s_eq(name, "MAX") ||
            s_eq(name, "SQR"))
            return call_builtin(name);
        if (s_eq(name, "LEN") ||
            s_eq(name, "LENGTH")) {
            char buf[STRLEN];
            skip_ws();
            if (*ep == '(') {
                ep++;
                skip_ws();
                if (is_str_start()) {
                    parse_str(buf, STRLEN);
                    v = s_len(buf);
                } else {
                    read_name(name);
                    v = s_len(get_sval(name));
                }
                skip_ws();
                if (*ep == ')')
                    ep++;
                return v;
            }
            return 0;
        }
        skip_ws();
        if (*ep == '(') {
            int handled;
            int rv;
            handled = 0;
            rv = tclas_call_hook ?
                 (*tclas_call_hook)(name,
                                    &handled) : 0;
            if (handled)
                return rv;
        }
        if (*ep == '(' || *ep == '[') {
            int close;
            int idx;
            close = *ep == '(' ? ')' : ']';
            ep++;
            idx = parse_cmp();
            /* FORTRAN/Pascal arrays are 1-based
               in the samples; keep the index
               as written (0 slot unused) */
            skip_ws();
            if (*ep == close)
                ep++;
            else
                seterr("missing ] or )");
            return get_ival(name, idx);
        }
        return get_ival(name, -1);
    }
    seterr("expression expected");
    if (*ep)
        ep++;
    return 0;
}
static int parse_unary(void)
{
    skip_ws();
    if (*ep == '-') {
        ep++;
        return -parse_unary();
    }
    if (*ep == '+') {
        ep++;
        return parse_unary();
    }
    if (kw(".NOT.") || kw("NOT"))
        return parse_unary() ? 0 : 1;
    return parse_atom();
}
static int parse_mul(void)
{
    int v;
    int r;
    int op;
    v = parse_unary();
    for (;;) {
        skip_ws();
        op = 0;
        if (*ep == '*') {
            if (ep[1] == '*') {
                int e;
                int acc;
                ep += 2;
                e = parse_unary();
                acc = 1;
                while (e > 0) {
                    acc = acc * v;
                    e--;
                }
                v = acc;
                continue;
            }
            op = '*';
            ep++;
        } else if (*ep == '/') {
            op = '/';
            ep++;
        } else if (kw("MOD"))
            op = '%';
        else if (kw("DIV"))
            op = '/';
        else
            break;
        r = parse_unary();
        if (op == '*')
            v = v * r;
        else if (op == '/') {
            if (r == 0) {
                seterr("division by zero");
                return 0;
            }
            v = v / r;
        } else {
            if (r == 0) {
                seterr("division by zero");
                return 0;
            }
            v = v % r;
        }
    }
    return v;
}
static int parse_add(void)
{
    int v;
    int r;
    v = parse_mul();
    for (;;) {
        skip_ws();
        if (*ep == '+') {
            ep++;
            r = parse_mul();
            v = v + r;
        } else if (*ep == '-') {
            ep++;
            r = parse_mul();
            v = v - r;
        } else
            break;
    }
    return v;
}
int parse_cmp(void)
{
    int v;
    int r;
    v = parse_add();
    for (;;) {
        skip_ws();
        if (mode == MODE_PASCAL && kw("IN")) {
            r = parse_add();
            v = (v >= 0 && v < 31 &&
                 (r & (1 << v))) ? 1 : 0;
        } else if (kw(".AND.") || kw("AND")) {
            r = parse_add();
            v = (v && r) ? 1 : 0;
        } else if (kw(".OR.") || kw("OR")) {
            r = parse_add();
            v = (v || r) ? 1 : 0;
        } else if (kw(".LE.")) {
            r = parse_add();
            v = v <= r;
        } else if (kw(".GE.")) {
            r = parse_add();
            v = v >= r;
        } else if (kw(".NE.")) {
            r = parse_add();
            v = v != r;
        } else if (kw(".EQ.")) {
            r = parse_add();
            v = v == r;
        } else if (kw(".LT.")) {
            r = parse_add();
            v = v < r;
        } else if (kw(".GT.")) {
            r = parse_add();
            v = v > r;
        } else if (ep[0] == '<' && ep[1] == '=') {
            ep += 2;
            r = parse_add();
            v = v <= r;
        } else if (ep[0] == '>' && ep[1] == '=') {
            ep += 2;
            r = parse_add();
            v = v >= r;
        } else if (ep[0] == '<' && ep[1] == '>') {
            ep += 2;
            r = parse_add();
            v = v != r;
        } else if (ep[0] == '!' && ep[1] == '=') {
            ep += 2;
            r = parse_add();
            v = v != r;
        } else if (ep[0] == '=' && ep[1] == '=') {
            ep += 2;
            r = parse_add();
            v = v == r;
        } else if (*ep == '<') {
            ep++;
            r = parse_add();
            v = v < r;
        } else if (*ep == '>') {
            ep++;
            r = parse_add();
            v = v > r;
        } else if (*ep == '=' &&
                   1) {
            ep++;
            r = parse_add();
            v = v == r;
        } else
            break;
    }
    return v;
}
int parse_expr(void)
{
    return parse_cmp();
}
/* print a comma/space separated list of
 * string / integer expressions; stops at
 * end of text or a closing bracket owned
 * by the caller */
void print_expr_list(int sep_space)
{
    char buf[STRLEN];
    char name[NAMELEN];
    int first;
    first = 1;
    for (;;) {
        char *save;
        skip_ws();
        if (*ep == 0 || *ep == ')' || *ep == ';' ||
            *ep == '.')
            break;
        if (!first && sep_space)
            out_c(' ');
        first = 0;
        if (is_str_start()) {
            parse_str(buf, STRLEN);
            out_s(buf);
        } else {
            save = ep;
            read_name(name);
            skip_ws();
            if (mode == MODE_PASCAL &&
                *ep == '.' && ep[1] != '.' &&
                name_start(ep[1])) {
                char fld[NAMELEN];
                int j;
                int k;
                ep++;
                read_name(fld);
                j = s_len(name);
                if (j < NAMELEN - 2) {
                    name[j] = '.';
                    j++;
                    k = 0;
                    while (fld[k] &&
                           j < NAMELEN - 1) {
                        name[j] = fld[k];
                        j++;
                        k++;
                    }
                    name[j] = 0;
                }
                skip_ws();
            }
            if (name[0] && *ep != '(' &&
                *ep != '[' && *ep != '+' &&
                *ep != '-' && *ep != '*' &&
                *ep != '/' && *ep != '<' &&
                *ep != '>' && *ep != '=') {
                int i;
                i = find_var(name);
                if (i >= 0 && vtype[i] == 1)
                    out_s(vsval[i]);
                else if (i >= 0)
                    out_i(vival[i]);
                else {
                    ep = save;
                    out_i(parse_expr());
                }
            } else {
                ep = save;
                out_i(parse_expr());
            }
        }
        if (eerr)
            return;
        skip_ws();
        if (*ep == ',') {
            ep++;
            continue;
        }
        if (sep_space && *ep && *ep != ')' &&
            *ep != ';' && *ep != '.')
            continue;
        break;
    }
}
int next_arg_str(char *buf, int cap)
{
    if (argpos >= progargc)
        return 0;
    s_ncpy(buf, progargv[argpos], cap);
    argpos++;
    return 1;
}
int next_arg_int(int *ok)
{
    char buf[32];
    int i;
    int v;
    int neg;
    *ok = next_arg_str(buf, 32);
    if (!*ok)
        return 0;
    i = 0;
    neg = 0;
    if (buf[i] == '-') {
        neg = 1;
        i++;
    }
    v = 0;
    while (buf[i] >= '0' && buf[i] <= '9') {
        v = v * 10 + (buf[i] - '0');
        i++;
    }
    return neg ? -v : v;
}
int load_script(char *file);
void split_lines(void)
{
    char *p;
    nlines = 0;
    p = srcbuf;
    while (*p && nlines < MAXLINE) {
        char *start;
        int len;
        start = p;
        ltext[nlines] = start;
        while (*p && *p != '\n')
            p++;
        if (*p == '\n') {
            *p = 0;
            p++;
        }
        len = s_len(start);
        if (len > 0 && start[len - 1] == '\r')
            start[len - 1] = 0;
        nlines++;
    }
}
/* uppercase outside string literals;
   COBOL hyphens between letters become _ */
void normalize(void)
{
    int i;
    int q;
    q = 0;
    for (i = 0; srcbuf[i]; i++) {
        int c;
        c = srcbuf[i] & 255;
        if (q) {
            if (c == q)
                q = 0;
        } else if (c == '"' || c == '\'')
            q = c;
        else {
            srcbuf[i] = upc(c);
            if (mode == MODE_COBOL && c == '-' &&
                !(i >= 3 && srcbuf[i - 3] == 'E' &&
                  srcbuf[i - 2] == 'N' &&
                  srcbuf[i - 1] == 'D') &&
                i > 0 &&
                ((srcbuf[i - 1] >= 'A' &&
                  srcbuf[i - 1] <= 'Z') ||
                 (srcbuf[i - 1] >= '0' &&
                  srcbuf[i - 1] <= '9')) &&
                ((srcbuf[i + 1] >= 'A' &&
                  srcbuf[i + 1] <= 'Z') ||
                 (srcbuf[i + 1] >= 'a' &&
                  srcbuf[i + 1] <= 'z')))
                srcbuf[i] = '_';
        }
    }
}
