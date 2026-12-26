/* cobase4.c - COBASE B31 input syntaxes:
 * S-expression input and SQL / dBASE syntax
 * switching (.syntax, DECL SYNTAX), mapped
 * onto the dot commands.  Split from cobase3.c
 * for CC's per-file relocation cap.  Modes:
 * 0 dot (default; dot + S-expressions, as
 * OBASE), 1 sexp only, 2 sql, 3 dbase; the
 * switch itself works in every mode.
 * Keywords are case-insensitive, values keep
 * their case. */
#define E_Q 10
extern int isopen;
extern char tname[];
int slen(char *s);
int seq(char *a, char *b);
int out(char *s);
int nl(void);
int errc(int code);
int dot_command(char *line);

static int synmode;
static char xbuf[144];

int upc(int c)
{
    if (c >= 'a' && c <= 'z')
        return c - 32;
    return c;
}

int kw(char *t, char *w)
{
    int i;
    i = 0;
    while (t[i] && w[i]) {
        if (upc(t[i] & 255) != w[i])
            return 0;
        i++;
    }
    return t[i] == w[i];
}

/* split line in place; separators are space,
 * tab, comma, semicolon, parens and '='.
 * Quotes and a leading ' (S-expression atoms)
 * are stripped.  Returns the token count. */
static int issep(int c)
{
    return c == ' ' || c == '\t' || c == ',' ||
        c == ';' || c == '(' || c == ')' ||
        c == '=' || c == '\'' || c == '"' ||
        c == '\r' || c == '\n';
}

static int split(char *line, char **tok, int max)
{
    char *p;
    int n;
    n = 0;
    p = line;
    while (*p) {
        if (issep(*p & 255)) {
            *p++ = 0;
            continue;
        }
        if (n < max)
            tok[n++] = p;
        while (*p && !issep(*p & 255))
            p++;
    }
    return n;
}

/* build ".cmd tok[start..start+n)" and run it */
static int run_dot(char *cmd, char **tok,
                   int start, int n)
{
    int i;
    int j;
    int len;
    len = 0;
    for (i = 0; cmd[i]; i++)
        xbuf[len++] = cmd[i];
    for (i = 0; i < n; i++) {
        xbuf[len++] = ' ';
        for (j = 0; tok[start + i][j]; j++) {
            if (len >= 142)
                return errc(E_Q);
            xbuf[len++] = tok[start + i][j];
        }
    }
    xbuf[len] = 0;
    return dot_command(xbuf);
}

static int ensure_open(char *name)
{
    char *t[1];
    if (isopen && seq(tname, name))
        return 1;
    t[0] = name;
    run_dot(".open", t, 0, 1);
    return isopen && seq(tname, name);
}

int set_syntax(char *name)
{
    char *names;
    int i;
    names = "DOT\0SEXP\0SQL\0DBASE";
    synmode = -1;
    for (i = 0; i < 4; i++) {
        if (kw(name, names))
            synmode = i;
        names += slen(names) + 1;
    }
    if (synmode < 0) {
        synmode = 0;
        return errc(E_Q);
    }
    out("syntax ");
    out(name);
    return nl();
}

/* ---- S-expression / SQL / dBASE input ---- */

static int sexp_line(char **tok, int n)
{
    char cmd[20];
    int i;
    if (n == 0 || slen(tok[0]) > 17)
        return errc(E_Q);
    cmd[0] = '.';
    for (i = 0; tok[0][i]; i++)
        cmd[i + 1] = tok[0][i];
    cmd[i + 1] = 0;
    return run_dot(cmd, tok, 1, n - 1);
}

/* forms shared by SQL and dBASE */
static int common_line(char **tok, int n)
{
    char *kws;
    char *cmds;
    int i;
    kws = "USE\0CLOSE\0QUIT\0EXIT\0HELP\0EXPORT\0IMPORT\0BROWSE\0SHOW\0DIR";
    cmds = ".open\0.close\0.quit\0.quit\0.help\0.export\0.import\0.browse\0.tables\0.tables";
    for (i = 0; i < 10; i++) {
        if (kw(tok[0], kws)) {
            if (i >= 8)
                return run_dot(cmds, tok, 0, 0);
            if ((i == 0 || i == 5 || i == 6) &&
                n != 2)
                return errc(E_Q);
            if (i >= 1 && i <= 4 && n != 1)
                return errc(E_Q);
            if (i == 7 && n > 2)
                return errc(E_Q);
            return run_dot(cmds, tok, 1, n - 1);
        }
        kws += slen(kws) + 1;
        cmds += slen(cmds) + 1;
    }
    if (kw(tok[0], "CREATE")) {
        i = n > 1 && kw(tok[1], "TABLE") ? 2 : 1;
        if (i + 1 >= n)
            return errc(E_Q);
        return run_dot(".create", tok, i, n - i);
    }
    return errc(E_Q);
}

static int sql_line(char **tok, int n)
{
    int i;
    char *t[4];
    if (kw(tok[0], "SELECT")) {
        i = n > 1 && seq(tok[1], "*") ? 2 : 1;
        if (i < n && kw(tok[i], "FROM")) {
            if (i + 1 >= n ||
                !ensure_open(tok[i + 1]))
                return 0;
            i += 2;
        }
        if (i == n)
            return run_dot(".select", tok, 0, 0);
        if (kw(tok[i], "WHERE") && i + 3 == n)
            return run_dot(".select", tok,
                           i + 1, 2);
        return errc(E_Q);
    }
    if (kw(tok[0], "INSERT")) {
        i = n > 1 && kw(tok[1], "INTO") ? 2 : 1;
        if (i < n && kw(tok[i], "VALUES"))
            i++;
        else if (i + 1 < n &&
                 kw(tok[i + 1], "VALUES")) {
            if (!ensure_open(tok[i]))
                return 0;
            i += 2;
        }
        if (i >= n)
            return errc(E_Q);
        return run_dot(".insert", tok, i, n - i);
    }
    if (kw(tok[0], "UPDATE")) {
        i = 1;
        if (i < n && !kw(tok[i], "SET")) {
            if (!ensure_open(tok[i]))
                return 0;
            i++;
        }
        if (i + 6 == n && kw(tok[i], "SET") &&
            kw(tok[i + 3], "WHERE")) {
            t[0] = tok[i + 1];
            t[1] = tok[i + 2];
            t[2] = tok[i + 4];
            t[3] = tok[i + 5];
            return run_dot(".update", t, 0, 4);
        }
        return errc(E_Q);
    }
    if (kw(tok[0], "DELETE")) {
        i = 1;
        if (i < n && kw(tok[i], "FROM")) {
            if (i + 1 >= n ||
                !ensure_open(tok[i + 1]))
                return 0;
            i += 2;
        }
        if (i + 3 == n && kw(tok[i], "WHERE"))
            return run_dot(".delete", tok,
                           i + 1, 2);
        return errc(E_Q);
    }
    return common_line(tok, n);
}

static int dbase_line(char **tok, int n)
{
    char *t[4];
    if (kw(tok[0], "LIST") ||
        kw(tok[0], "DISPLAY")) {
        if (n == 1)
            return run_dot(".select", tok, 0, 0);
        if (n == 4 && kw(tok[1], "FOR"))
            return run_dot(".select", tok, 2, 2);
        return errc(E_Q);
    }
    if (kw(tok[0], "APPEND") && n >= 2)
        return run_dot(".insert", tok, 1, n - 1);
    if (kw(tok[0], "REPLACE") && n == 7 &&
        kw(tok[2], "WITH") && kw(tok[4], "FOR")) {
        t[0] = tok[1];
        t[1] = tok[3];
        t[2] = tok[5];
        t[3] = tok[6];
        return run_dot(".update", t, 0, 4);
    }
    if (kw(tok[0], "DELETE") && n == 4 &&
        kw(tok[1], "FOR"))
        return run_dot(".delete", tok, 2, 2);
    return common_line(tok, n);
}

/* one input line; return 1 to quit, -1 when
 * the caller should run the dot command on
 * the original (unsplit) text */
int cobase_line(char *line)
{
    char *p;
    char *tok[24];
    int n;
    int fc;
    p = line;
    while (*p == ' ' || *p == '\t')
        p++;
    if (!*p)
        return 0;
    fc = *p;
    /* the syntax switch works in every mode */
    n = split(line, tok, 24);
    if (n >= 2 &&
        ((kw(tok[0], ".SYNTAX") && n == 2) ||
         (kw(tok[0], "SYNTAX") && n == 2 &&
          fc == '(') ||
         (kw(tok[0], "DECL") && n == 3 &&
          kw(tok[1], "SYNTAX")))) {
        set_syntax(tok[n - 1]);
        return 0;
    }
    if (synmode == 2)
        return sql_line(tok, n);
    if (synmode == 3)
        return dbase_line(tok, n);
    if (fc == '(')
        return sexp_line(tok, n);
    if (synmode == 1)
        return errc(E_Q);
    return -1;
}
