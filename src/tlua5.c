/* tlua5.c - Tiny Lua load/main/REPL */
#include "tlua.h"
#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
static int upcase(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
static char secbuf[256];
int load_script(char *file)
{
#ifdef TL_HOST
    FILE *f;
    int len;
    f = fopen(file, "rb");
    if (!f)
        return -1;
    len = (int)fread(srcbuf, 1, SRCSZ - 1, f);
    fclose(f);
    srcbuf[len] = 0;
    return len;
#else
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
    while (i < 10) {
        name10[i] = ' ';
        i++;
    }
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
        for (i = 0; i < n; i++) {
            srcbuf[len] = secbuf[i];
            len++;
        }
        left -= n;
    }
    srcbuf[len] = 0;
    return len;
#endif
}
static void tlua_init(void)
{
    int i;
    vsp = 0;
    strp = 0;
    nvar = 0;
    curframe = 0;
    nextframe = 0;
    depth = 0;
    nfunc = 0;
    eerr = 0;
    emsg = "";
    flow = 0;
    exitcode = 0;
    mn = 0;
    vabase = 0;
    van = 0;
    expr_call = 0;
    rndseed = 12345;
    for (i = 0; i < MAXTAB; i++) {
        tused[i] = 0;
        tlen[i] = 0;
    }
    register_builtins();
}
static void set_arg_table(char *file, int argc, char **argv)
{
    Val tab;
    Val k;
    Val v;
    int i;
    tab.t = T_TABLE;
    tab.n = new_table();
    tab.s = "";
    k.t = T_INT;
    k.n = 0;
    k.s = "";
    v.t = T_STR;
    v.n = 0;
    v.s = pool_cstr(file);
    table_set(&tab, &k, &v);
    vabase = 0;
    van = 0;
    for (i = 0; i < argc && i < 16; i++) {
        k.n = i + 1;
        v.s = pool_cstr(argv[i]);
        table_set(&tab, &k, &v);
        if (van < 32) {
            vastack[van] = v;
            van++;
        }
    }
    set_var("arg", &tab);
}
static int run_source(void)
{
    int i;
    /* shebang line */
    if (srcbuf[0] == '#' && srcbuf[1] == '!') {
        i = 0;
        while (srcbuf[i] && srcbuf[i] != '\n') {
            srcbuf[i] = ' ';
            i++;
        }
    }
    ep = srcbuf;
    exec_block();
    if (flow == 4)
        return exitcode;
    if (eerr) {
        out_s("TLUA: error: ");
        out_s(emsg);
        out_s("\r\n");
        return 1;
    }
    return 0;
}
/* REPL continuation: unbalanced block keywords
 * or brackets (strings/comments ignored) */
static int block_balance(char *s)
{
    int bal;
    int i;
    char name[NAMELEN];
    bal = 0;
    i = 0;
    while (s[i]) {
        if (s[i] == '"' || s[i] == '\'') {
            int q;
            q = s[i];
            i++;
            while (s[i] && s[i] != q) {
                if (s[i] == '\\' && s[i+1])
                    i++;
                i++;
            }
            if (s[i])
                i++;
            continue;
        }
        if (s[i] == '-' && s[i+1] == '-') {
            while (s[i] && s[i] != '\n')
                i++;
            continue;
        }
        if (s[i] == '(' || s[i] == '{' || s[i] == '[')
            bal++;
        if (s[i] == ')' || s[i] == '}' || s[i] == ']')
            bal--;
        if (is_name_start(s[i] & 255)) {
            int j;
            j = 0;
            while (is_name_char(s[i] & 255)) {
                if (j < NAMELEN - 1) {
                    name[j] = s[i];
                    j++;
                }
                i++;
            }
            name[j] = 0;
            if (s_eq(name, "function") ||
                s_eq(name, "if") ||
                s_eq(name, "for") ||
                s_eq(name, "while") ||
                s_eq(name, "repeat"))
                bal++;
            else if (s_eq(name, "end") ||
                     s_eq(name, "until"))
                bal--;
            continue;
        }
        i++;
    }
    return bal;
}
/* REPL heuristic: statement or expression? */
static int repl_is_stmt(char *s)
{
    int i;
    int depth;
    char name[NAMELEN];
    i = 0;
    while (s[i] == ' ' || s[i] == '\t')
        i++;
    if (!s[i])
        return 1;
    if (s[i] == '=')
        return 0;
    if (is_name_start(s[i] & 255)) {
        int j;
        int k;
        j = 0;
        k = i;
        while (is_name_char(s[k] & 255)) {
            if (j < NAMELEN - 1) {
                name[j] = s[k];
                j++;
            }
            k++;
        }
        name[j] = 0;
        if (s_eq(name, "local") ||
            s_eq(name, "function") ||
            s_eq(name, "if") ||
            s_eq(name, "while") ||
            s_eq(name, "for") ||
            s_eq(name, "repeat") ||
            s_eq(name, "do") ||
            s_eq(name, "return") ||
            s_eq(name, "break"))
            return 1;
    }
    /* top-level single = means assignment */
    depth = 0;
    for (i = 0; s[i]; i++) {
        if (s[i] == '"' || s[i] == '\'') {
            int q;
            q = s[i];
            i++;
            while (s[i] && s[i] != q) {
                if (s[i] == '\\' && s[i+1])
                    i++;
                i++;
            }
            if (!s[i])
                break;
            continue;
        }
        if (s[i] == '(' || s[i] == '{' || s[i] == '[')
            depth++;
        if (s[i] == ')' || s[i] == '}' || s[i] == ']')
            depth--;
        if (depth == 0 && s[i] == '=' &&
            s[i+1] != '=' &&
            !(i > 0 && (s[i-1] == '=' ||
                        s[i-1] == '~' ||
                        s[i-1] == '<' ||
                        s[i-1] == '>')))
            return 1;
    }
    return 0;
}
static int repl(void)
{
    static char linebuf[256];
    int n;
    int i;
    out_s("TLUA (TINY LUA)  os.exit() to exit\r\n");
    set_arg_table("", 0, progargv);
    for (;;) {
        out_s("lua> ");
        n = __cc_getlin(linebuf, 250);
        if (n < 0)
            break;
        s_ncpy(srcbuf, linebuf, SRCSZ);
        while (block_balance(srcbuf) > 0) {
            int cur;
            out_s(">> ");
            n = __cc_getlin(linebuf, 250);
            if (n < 0)
                break;
            cur = s_len(srcbuf);
            if (cur < SRCSZ - 260) {
                srcbuf[cur] = '\n';
                srcbuf[cur+1] = 0;
                s_ncpy(&srcbuf[cur+1], linebuf,
                       SRCSZ - cur - 1);
            }
        }
        eerr = 0;
        emsg = "";
        flow = 0;
        ep = srcbuf;
        skip_ws();
        if (!*ep)
            continue;
        if (*ep == '=') {
            Val vals[MAXARGS];
            int cnt;
            ep++;
            cnt = parse_exprlist(vals, MAXARGS);
            if (!eerr) {
                for (i = 0; i < cnt; i++) {
                    char buf[128];
                    if (i > 0)
                        __cc_conout('\t');
                    val_str(&vals[i], buf, 128);
                    out_s(buf);
                }
                out_s("\r\n");
            }
        } else if (repl_is_stmt(srcbuf)) {
            exec_block();
        } else {
            Val vals[MAXARGS];
            int cnt;
            cnt = parse_exprlist(vals, MAXARGS);
            if (!eerr && cnt > 0) {
                for (i = 0; i < cnt; i++) {
                    char buf[128];
                    if (i > 0)
                        __cc_conout('\t');
                    val_str(&vals[i], buf, 128);
                    out_s(buf);
                }
                out_s("\r\n");
            }
        }
        if (flow == 4)
            return exitcode;
        if (eerr) {
            out_s("TLUA: error: ");
            out_s(emsg);
            out_s("\r\n");
            eerr = 0;
        }
        flow = 0;
    }
    return 0;
}
int tlua_main(int argc, char **argv)
{
    progargc = argc;
    progargv = argv;
    tlua_init();
    if (argc >= 1 &&
        (s_eq(argv[0], "-V") ||
         s_eq(argv[0], "--version"))) {
        out_s("TLUA (TINY LUA)\r\n");
        return 0;
    }
    if (argc >= 1 &&
        (s_eq(argv[0], "-h") ||
         s_eq(argv[0], "--help"))) {
        out_s("TLUA FILE.LUA [ARGS...]\r\n");
        out_s("TLUA -c 'print(\"hi\")'\r\n");
        out_s("TLUA -V\r\n");
        out_s("TLUA (interactive)\r\n");
        return 0;
    }
    if (argc < 1)
        return repl();
    if (s_eq(argv[0], "-c") || s_eq(argv[0], "-e")) {
        if (argc < 2)
            return 1;
        s_ncpy(srcbuf, argv[1], SRCSZ);
        set_arg_table("-c", argc - 2, argv + 2);
        return run_source();
    }
    if (s_eq(argv[0], "-")) {
        /* script from console lines until EOF */
        static char linebuf[256];
        int n;
        int cur;
        srcbuf[0] = 0;
        cur = 0;
        for (;;) {
            n = __cc_getlin(linebuf, 250);
            if (n < 0)
                break;
            if (cur + n + 2 >= SRCSZ)
                break;
            s_ncpy(&srcbuf[cur], linebuf, SRCSZ - cur);
            cur = s_len(srcbuf);
            srcbuf[cur] = '\n';
            srcbuf[cur+1] = 0;
            cur++;
        }
        set_arg_table("-", argc - 1, argv + 1);
        return run_source();
    }
    if (load_script(argv[0]) < 0) {
        out_s("TLUA: LOAD ERROR\r\n");
        return 1;
    }
    set_arg_table(argv[0], argc - 1, argv + 1);
    return run_source();
}
#ifdef TL_HOST
int main(int argc, char **argv)
{
    return tlua_main(argc - 1, argv + 1);
}
#endif
