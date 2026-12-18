/* tpython6.c - Tiny Python simple statements/main */
#include "tpython.h"
void exec_simple(char *text)
{
    char *p;
    p = text;
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p == 0)
        return;
    if (starts_kw(p, "pass"))
        return;
    if (starts_kw(p, "break")) {
        flow = 1;
        return;
    }
    if (starts_kw(p, "continue")) {
        flow = 2;
        return;
    }
    if (starts_kw(p, "return")) {
        ep = p + 6;
        skip_ws();
        retval = *ep ? *parse_expr() : *mknone();
        flow = 3;
        return;
    }
    if (starts_kw(p, "global")) {
        ep = p + 6;
        for (;;) {
            char name[NAMELEN];
            read_name(name);
            if (name[0] && ngname < 16) {
                s_ncpy(gname[ngname], name,
                       NAMELEN);
                gframe[ngname] = curframe;
                ngname++;
            }
            skip_ws();
            if (*ep == ',') {
                ep++;
                continue;
            }
            break;
        }
        return;
    }
    if (starts_kw(p, "import")) {
        char name[NAMELEN];
        ep = p + 6;
        read_name(name);
        if (s_eq(name, "sys"))
            { Val tv; tv = *mk(T_MOD, 0, NULL); set_var("sys", &tv); }
        else
            seterr("only import sys");
        return;
    }
    if (starts_kw(p, "del")) {
        char name[NAMELEN];
        int i;
        ep = p + 3;
        read_name(name);
        i = curframe > 0 ?
            find_var(name, curframe) : -1;
        if (i < 0)
            i = find_var(name, 0);
        if (i >= 0)
            vframe[i] = -1;
        else
            seterr("del undefined");
        return;
    }
    /* assignment? scan top level for = or aug-op */
    {
        char *q;
        int depthb;
        int qte;
        q = p;
        depthb = 0;
        qte = 0;
        while (*q) {
            if (qte) {
                if (*q == '\\' && q[1])
                    q++;
                else if (*q == qte)
                    qte = 0;
            } else if (*q == '"' || *q == '\'')
                qte = *q;
            else if (*q == '(' || *q == '[')
                depthb++;
            else if (*q == ')' || *q == ']')
                depthb--;
            else if (depthb == 0 &&
                     (*q == '=' ||
                      ((q[0] == '+' || q[0] == '-' ||
                        q[0] == '*' || q[0] == '%' ||
                        q[0] == '/') &&
                       q[1] == '=' &&
                       !(q[0] == '/' &&
                         q[1] == '=' &&
                         0))))
                break;
            q++;
        }
        if (*q && depthb == 0) {
            /* check not == <= >= != */
            if (*q == '=' &&
                (q[1] == '=' ||
                 (q > p && (q[-1] == '<' ||
                            q[-1] == '>' ||
                            q[-1] == '!' ||
                            q[-1] == '=')))) {
                /* comparison expression */
            } else {
                do_assign(p, q);
                return;
            }
        }
    }
    ep = p;
    parse_expr();
    skip_ws();
    if (*ep == ';') {
        ep++;
        exec_simple(ep);
    } else if (*ep != 0 && !eerr)
        seterr("trailing characters");
}

void do_assign(char *lhs, char *op)
{
    char name[NAMELEN];
    int aug;
    Val v;
    aug = 0;
    if (*op != '=') {
        aug = *op;
        if (op[0] == '/' && op[1] == '/' &&
            op[2] == '=') {
            aug = '/';
            ep = op + 3;
        } else
            ep = op + 2;
    } else
        ep = op + 1;
    /* LHS: name or name[index] */
    {
        char *save;
        save = ep;
        ep = lhs;
        read_name(name);
        skip_ws();
        if (*ep == '[') {
            int idx;
            Val base;
            ep++;
            { Val tv; tv = *parse_expr(); idx = to_int(&tv); }
            skip_ws();
            if (*ep == ']')
                ep++;
            base = *get_var(name);
            ep = save;
            v = *parse_expr();
            if (aug) {
                Val old;
                old = base.t == T_LIST &&
                    idx >= 0 &&
                    idx < llen[base.n] ?
                    litems[base.n][idx] :
                    *mknone();
                v = *arith(&old, &v, aug);
            }
            if (base.t != T_LIST) {
                seterr("item assignment "
                       "needs list");
                return;
            }
            if (idx < 0)
                idx += llen[base.n];
            if (idx < 0 || idx >= llen[base.n]) {
                seterr("index out of range");
                return;
            }
            litems[base.n][idx] = v;
            return;
        }
        ep = save;
    }
    v = *parse_expr();
    if (aug) {
        Val old;
        old = *get_var(name);
        v = *arith(&old, &v, aug);
    }
    set_var(name, &v);
    skip_ws();
    if (*ep == ';') {
        ep++;
        exec_simple(ep);
    }
}

int strcmp_(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return a[i] - b[i];
}
int contains(Val *cont, Val *item)
{
    int i;
    if (cont->t == T_LIST) {
        for (i = 0; i < llen[cont->n]; i++)
            if (val_eq(&litems[cont->n][i], item))
                return 1;
        return 0;
    }
    if (cont->t == T_STR && item->t == T_STR) {
        int j;
        for (i = 0; cont->s[i]; i++) {
            j = 0;
            while (item->s[j] &&
                   cont->s[i + j] == item->s[j])
                j++;
            if (item->s[j] == 0)
                return 1;
        }
        return item->s[0] == 0;
    }
    seterr("in needs list or str");
    return 0;
}

/* Script reading through the legacy shell FS
 * services (spec 11.1, as CPP's cppplat.c):
 * no .CFIO is loaded, so the image may span
 * the program seat past the 0x9000 pool seat.
 * Root files only, 1..10 char names, optional
 * FD0:/RD0: prefix. */
#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
static int upcase(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
static char secbuf[256];
int load_script(char *file)
{
    char name10[10];
    int drv;
    int old;
    int ent;
    int rec;
    int left;
    int len;
    int i;
    int c;
    drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    if (file[0] && upcase(file[1] & 255) == 'D' &&
        file[2] >= '0' && file[2] <= '9' &&
        file[3] == ':') {
        if (upcase(file[0] & 255) == 'F' &&
            file[2] == '0')
            drv = 0;
        else if (upcase(file[0] & 255) == 'R' &&
                 file[2] == '0')
            drv = 1;
        else
            return -1;
        file += 4;
    }
    if (file[0] == '/')
        file++;
    i = 0;
    while (file[i]) {
        c = file[i] & 255;
        if (i >= 10 || c <= 32 || c == '/' ||
            c == ':')
            return -1;
        name10[i] = upcase(c);
        i++;
    }
    if (i == 0)
        return -1;
    while (i < 10)
        name10[i++] = ' ';
    old = __cc_peek(K_CURDRV);
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, name10[i] & 255);
    __cc_poke(K_CURDRV, drv);
    ent = 0;
    if (__cc_fs_begin() == 0)
        ent = __cc_fs_find();
    __cc_poke(K_CURDRV, old);
    if (ent == 0)
        return -1;
    rec = __cc_peek16(ent + 10);
    left = __cc_peek16(ent + 12);
    len = 0;
    while (left > 0 && len < SRCSZ - 1) {
        int n;
        if (__cc_blk_read(drv, rec, secbuf) != 0)
            break;
        rec++;
        n = left > 256 ? 256 : left;
        if (n > SRCSZ - 1 - len)
            n = SRCSZ - 1 - len;
        for (i = 0; i < n; i++)
            { srcbuf[len] = secbuf[i]; len++; }
        left -= n;
    }
    srcbuf[len] = 0;
    return len;
}
void split_lines(void)
{
    char *p;
    nlines = 0;
    p = srcbuf;
    while (*p && nlines < MAXLINE) {
        char *start;
        int ind;
        start = p;
        ind = 0;
        while (*p == ' ') {
            ind++;
            p++;
        }
        while (*p == '\t') {
            ind += 4;
            p++;
        }
        lindent[nlines] = ind;
        ltext[nlines] = start;
        while (*p && *p != '\n')
            p++;
        if (*p == '\n') {
            *p = 0;
            p++;
        }
        /* strip trailing CR */
        {
            int len;
            len = s_len(start);
            if (len > 0 && start[len - 1] == '\r')
                start[len - 1] = 0;
        }
        strip_comment(start);
        nlines++;
    }
}

int main(int argc, char **argv)
{
    int i;
    /* Do not rely on BSS zeroing: the loaded
       image's tail may hold stale RAM. */
    vsp = 0;
    argsp = 0;
    nlines = 0;
    strp = 0;
    nvar = 0;
    curframe = 0;
    nextframe = 1;
    depth = 0;
    nfunc = 0;
    ngname = 0;
    eerr = 0;
    emsg = "";
    curline = 0;
    flow = 0;
    exitcode = 0;
    for (i = 0; i < MAXLIST; i++) {
        lused[i] = 0;
        llen[i] = 0;
    }
    if (argc >= 1 &&
        (s_eq(argv[0], "-V") ||
         s_eq(argv[0], "--version"))) {
        out_s("TPYTHON (TINY PYTHON)\r\n");
        return 0;
    }
    if (argc < 1) {
        out_s("USAGE: TPYTHON FILE.PY "
              "[ARGS...]\r\n");
        out_s("       TPYTHON -c CODE\r\n");
        return 1;
    }
    nvar = 0;
    nfunc = 0;
    ngname = 0;
    curframe = 0;
    nextframe = 0;
    depth = 0;
    flow = 0;
    eerr = 0;
    emsg = "";
    strp = 0;
    for (i = 0; i < MAXLIST; i++)
        lused[i] = 0;
    if (s_eq(argv[0], "-c")) {
        if (argc < 2)
            return 1;
        s_ncpy(srcbuf, argv[1], SRCSZ);
        progargc = argc - 1;
        progargv = argv + 1;
        progargv[0] = "-c";
    } else {
        if (load_script(argv[0]) < 0) {
            out_s("TPYTHON: LOAD ERROR\r\n");
            return 1;
        }
        progargc = argc;
        progargv = argv;
    }
    { Val tv; tv = *mk(T_STR, 0,
               pool_str("__main__", 8));
      set_var("__name__", &tv); }
    split_lines();
    /* shebang */
    if (nlines > 0 && ltext[0][0] == '#' &&
        ltext[0][1] == '!')
        ltext[0][0] = 0;
    exec_range(0, nlines, 0);
    if (flow == 4)
        return exitcode;
    if (eerr) {
        out_s("TPYTHON: error line ");
        out_i(curline);
        out_s(": ");
        out_s(emsg);
        out_s("\r\n");
        return 1;
    }
    return 0;
}
