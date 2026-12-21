/* thsp5.c - Tiny HSP load, prescan and main */
#include "thsp.h"

int sys_rettype;
int funcbase;
static char secbuf[256];
static char incbuf[512];
static int upcase1(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
int load_file(char *file, char *buf, int cap)
{
#ifdef TH_HOST
    FILE *f;
    int n;
    f = fopen(file, "rb");
    if (!f) return -1;
    n = (int)fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;
    return n;
#else
    char name10[10];
    int drv, old, ent, rec, left, len, i, c;
    drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    if (file[0] && upcase1(file[1] & 255) == 'D' &&
        file[2] >= '0' && file[2] <= '9' &&
        file[3] == ':') {
        if (upcase1(file[0] & 255) == 'F' &&
            file[2] == '0')
            drv = 0;
        else if (upcase1(file[0] & 255) == 'R' &&
                 file[2] == '0')
            drv = 1;
        else
            return -1;
        file += 4;
    }
    if (file[0] == '/') file++;
    i = 0;
    while (file[i]) {
        c = file[i] & 255;
        if (i >= 10 || c <= 32 || c == '/' || c == ':')
            return -1;
        name10[i] = upcase1(c);
        i++;
    }
    if (i == 0) return -1;
    while (i < 10) name10[i++] = ' ';
    old = __cc_peek(K_CURDRV);
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, name10[i] & 255);
    __cc_poke(K_CURDRV, drv);
    ent = 0;
    if (__cc_fs_begin() == 0)
        ent = __cc_fs_find();
    __cc_poke(K_CURDRV, old);
    if (ent == 0) return -1;
    rec = __cc_peek16(ent + 10);
    left = __cc_peek16(ent + 12);
    len = 0;
    while (left > 0 && len < cap - 1) {
        int n;
        if (__cc_blk_read(drv, rec, secbuf) != 0)
            break;
        rec++;
        n = left > 256 ? 256 : left;
        if (n > cap - 1 - len) n = cap - 1 - len;
        for (i = 0; i < n; i++) {
            buf[len] = secbuf[i];
            len++;
        }
        left -= n;
    }
    buf[len] = 0;
    return len;
#endif
}

/* Expand #include lines from scratch into dst.
 * One level of nesting through incbuf. */
static int append_text(char *dst, int cap, int len,
                       char *text)
{
    int i;
    i = 0;
    while (text[i] && len < cap - 1) {
        dst[len] = text[i];
        len++;
        i++;
    }
    dst[len] = 0;
    return len;
}
static int is_include_line(char *line, char *file,
                           int cap)
{
    int i;
    int j;
    i = 0;
    while (line[i] == ' ' || line[i] == '\t') i++;
    if (line[i] != '#') return 0;
    i++;
    if (!(line[i] == 'i' && line[i + 1] == 'n' &&
          line[i + 2] == 'c'))
        return 0;
    while (line[i] && line[i] != '"') i++;
    if (line[i] != '"') return 0;
    i++;
    j = 0;
    while (line[i] && line[i] != '"' &&
           j < cap - 1) {
        file[j] = line[i];
        j++;
        i++;
    }
    file[j] = 0;
    return 1;
}
int expand_includes(char *dst, int cap)
{
    int len;
    int i;
    char line[256];
    char file[64];
    len = 0;
    dst[0] = 0;
    i = 0;
    while (scratch[i]) {
        int j;
        j = 0;
        while (scratch[i] && scratch[i] != '\n' &&
               j < 255) {
            line[j] = scratch[i];
            j++;
            i++;
        }
        line[j] = 0;
        if (scratch[i] == '\n') i++;
        if (is_include_line(line, file, 64)) {
            int n;
            n = load_file(file, incbuf, 512);
            if (n < 0) {
                seterr("include not found");
                return -1;
            }
            len = append_text(dst, cap, len, incbuf);
            len = append_text(dst, cap, len, "\n");
        } else {
            len = append_text(dst, cap, len, line);
            len = append_text(dst, cap, len, "\n");
        }
    }
    return len;
}

static void add_label(char *name, int pos)
{
    if (find_label(name) >= 0) return;
    if (nlabel >= MAXLABEL) return;
    s_copy(labname[nlabel], name, VARNAMELEN);
    labpos[nlabel] = pos;
    nlabel++;
}
static void add_define(char *name, char *text)
{
    int di;
    di = find_define(name);
    if (di < 0) {
        if (ndefine >= MAXDEFINE) return;
        di = ndefine;
        ndefine++;
        s_copy(defname[di], name, VARNAMELEN);
    }
    s_copy(deftext[di], text, 40);
}
static void prescan_directive(void)
{
    /* '#' already consumed */
    char dir[VARNAMELEN];
    lex_next();
    if (toktype != T_ID) return;
    s_copy(dir, toktext, VARNAMELEN);
    if (s_eq(dir, "deffunc") ||
        s_eq(dir, "defcfunc")) {
        int fi;
        int isvalue;
        isvalue = s_eq(dir, "defcfunc");
        lex_next();
        if (toktype != T_ID) return;
        fi = find_func(toktext);
        if (fi < 0) {
            if (nfunc >= MAXFUNC) return;
            fi = nfunc;
            nfunc++;
            s_copy(funcname[fi], toktext,
                   VARNAMELEN);
        }
        funcisvalue[fi] = isvalue;
        funcnparam[fi] = 0;
        /* parameter list to end of line */
        for (;;) {
            char w1[VARNAMELEN];
            char w2[VARNAMELEN];
            int nw;
            nw = 0;
            w1[0] = 0;
            w2[0] = 0;
            for (;;) {
                int t;
                t = lex_peek_type();
                if (t == T_EOL || t == T_EOF) break;
                if (lex_peek_sym() == ',') break;
                lex_next();
                if (toktype == T_ID) {
                    if (nw == 0)
                        s_copy(w1, toktext,
                               VARNAMELEN);
                    else if (nw == 1)
                        s_copy(w2, toktext,
                               VARNAMELEN);
                    nw++;
                }
            }
            if (nw > 0 &&
                funcnparam[fi] < MAXPARAM) {
                int pi;
                pi = funcnparam[fi];
                if (nw >= 2) {
                    s_copy(funcparam[fi][pi], w2,
                           VARNAMELEN);
                    if (s_eq(w1, "str"))
                        funcptype[fi][pi] = 1;
                    else if (s_eq(w1, "var") ||
                             s_eq(w1, "array"))
                        funcptype[fi][pi] = 2;
                    else if (s_eq(w1, "local"))
                        funcptype[fi][pi] = 3;
                    else
                        funcptype[fi][pi] = 0;
                } else {
                    s_copy(funcparam[fi][pi], w1,
                           VARNAMELEN);
                    funcptype[fi][pi] = 0;
                }
                funcnparam[fi]++;
            }
            if (lex_peek_sym() == ',') {
                lex_next();
                continue;
            }
            break;
        }
        if (lex_peek_type() == T_EOL) lex_next();
        funcpos[fi] = lexpos;
        return;
    }
    if (s_eq(dir, "define") || s_eq(dir, "const")) {
        char name[VARNAMELEN];
        char text[64];
        int i;
        lex_next();
        if (toktype != T_ID) return;
        s_copy(name, toktext, VARNAMELEN);
        while (lexsrc[lexpos] == ' ' ||
               lexsrc[lexpos] == '\t')
            lexpos++;
        i = 0;
        while (lexsrc[lexpos] &&
               lexsrc[lexpos] != '\n' &&
               i < 63) {
            text[i] = lexsrc[lexpos];
            i++;
            lexpos++;
        }
        text[i] = 0;
        if (text[0] == 0) s_copy(text, "1", 64);
        add_define(name, text);
        return;
    }
    if (s_eq(dir, "enum")) {
        char name[VARNAMELEN];
        char text[16];
        int v;
        lex_next();
        if (toktype != T_ID) return;
        s_copy(name, toktext, VARNAMELEN);
        v = enumval;
        if (lex_peek_sym() == '=') {
            lex_next();
            lex_next();
            if (toktype == T_NUM) v = tokval;
        }
        enumval = v + 1;
        /* itoa */
        {
            int i;
            int neg;
            unsigned int u;
            neg = 0;
            u = (unsigned int)v;
            if (v < 0) {
                neg = 1;
                u = (unsigned int)(-v);
            }
            i = 15;
            text[i] = 0;
            if (u == 0) { i--; text[i] = '0'; }
            while (u > 0) {
                i--;
                text[i] = '0' + (int)(u % 10);
                u = u / 10;
            }
            if (neg) { i--; text[i] = '-'; }
            add_define(name, &text[i]);
        }
        return;
    }
    /* other directives: skip line */
    while (lex_peek_type() != T_EOL &&
           lex_peek_type() != T_EOF)
        lex_next();
}
void prescan(void)
{
    int stmtstart;
    lexsrc = srcbuf;
    lexpos = 0;
    lexline = 1;
    stmtstart = 1;
    for (;;) {
        lex_next();
        if (toktype == T_EOF) break;
        if (toktype == T_EOL) {
            stmtstart = 1;
            continue;
        }
        if (toktype == T_SYM &&
            (tokval == ':' || tokval == '{' ||
             tokval == '}')) {
            stmtstart = 1;
            continue;
        }
        if (stmtstart && toktype == T_SYM &&
            tokval == '*') {
            lex_next();
            if (toktype == T_ID)
                add_label(toktext, lexpos);
            stmtstart = 0;
            continue;
        }
        if (stmtstart && toktype == T_SYM &&
            tokval == '#') {
            prescan_directive();
            stmtstart = 1;
            continue;
        }
        stmtstart = 0;
    }
    lexpos = 0;
    lexline = 1;
    err = 0;
}
void th_init(void)
{
    int i;
    nvar = 0;
    nintpool = 0;
    nstrpool = 0;
    nlabel = 0;
    nfunc = 0;
    ndefine = 0;
    enumval = 0;
    nval = 0;
    err = 0;
    errmsg = "";
    errline = 0;
    exitcode = 0;
    flow = FL_NORMAL;
    flowdepth = 0;
    framedepth = 0;
    funcbase = 0;
    sys_stat = 0;
    sys_refstr[0] = 0;
    sys_strsize = 0;
    sys_rettype = 0;
    notevar = -1;
    rndseed = 12345;
    curx = 0;
    cury = 0;
    pendx = 0;
    calldepth = 0;
    ngosub = 0;
    interactive = 0;
    for (i = 0; i < MAXINTPOOL; i++) intpool[i] = 0;
    get_var("cnt");
    {
        int vi;
        vi = get_var("dir_cmdline");
        var_alloc(vi, 1, 1, 1);
    }
}
static void exec_top(void)
{
    flow = FL_NORMAL;
    framedepth = 0;
    funcbase = 0;
    exec_block(0);
    while (flow == FL_GOTO && !err) {
        flow = FL_NORMAL;
        exec_block(0);
    }
}
int main(int argc, char **argv)
{
    int i;
    int n;
#ifdef TH_HOST
    argc--;
    argv++;
#endif
    th_init();
    progargc = 0;
    progargv = argv;
    if (argc >= 1 &&
        (s_eq(argv[0], "-V") ||
         s_eq(argv[0], "--version"))) {
        out_s("THSP (TINY HSP)\r\n");
        return 0;
    }
    if (argc < 1) {
        interactive = 1;
        out_s("THSP (TINY HSP)  end to exit\r\n");
        for (;;) {
            out_s("hsp> ");
            n = __cc_getlin(linebuf, 150);
            if (n < 0) break;
            if (s_eq(linebuf, "end") ||
                s_eq(linebuf, "bye") ||
                s_eq(linebuf, "quit"))
                break;
            s_copy(srcbuf, linebuf, SRCSZ);
            s_cat(srcbuf, "\n", SRCSZ);
            nlabel = 0;
            nfunc = 0;
            ndefine = 0;
            prescan();
            err = 0;
            exec_top();
            if (err) {
                out_s("THSP: error: ");
                out_s(errmsg);
                out_s("\r\n");
                err = 0;
            }
            if (flow == FL_END) break;
        }
        return 0;
    }
    if (s_eq(argv[0], "-c")) {
        if (argc < 2) return 1;
        s_copy(srcbuf, argv[1], SRCSZ);
        s_cat(srcbuf, "\n", SRCSZ);
        progargc = argc - 1;
        progargv = argv + 1;
    } else {
        progargc = argc;
        progargv = argv;
        n = load_file(argv[0], scratch, SCRSZ);
        if (n < 0) {
            out_s("THSP: LOAD ERROR\r\n");
            return 1;
        }
        if (expand_includes(srcbuf, SRCSZ) < 0) {
            out_s("THSP: error: ");
            out_s(errmsg);
            out_s("\r\n");
            return 1;
        }
    }
    {
        int vi;
        vi = find_var("dir_cmdline");
        if (vi >= 0) {
            char buf[VALSTRSZ];
            buf[0] = 0;
            for (i = 1; i < progargc; i++) {
                if (i > 1) s_cat(buf, " ", VALSTRSZ);
                s_cat(buf, progargv[i], VALSTRSZ);
            }
            var_set_str(vi, 0, buf);
        }
    }
    prescan();
    err = 0;
    exec_top();
    if (err) {
        out_s("THSP: error: ");
        out_s(errmsg);
        out_s(" (line ");
        out_n(errline);
        out_s(")\r\n");
        return 1;
    }
    return exitcode;
}
