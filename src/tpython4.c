/* tpython4.c - Tiny Python statements/main */
#include "tpython.h"
int is_blank(int i)
{
    char *p;
    p = ltext[i];
    while (*p == ' ' || *p == '\t')
        p++;
    return *p == 0 || *p == '#';
}
int block_end(int start, int end,
                     int indent)
{
    int i;
    for (i = start; i < end; i++) {
        if (is_blank(i))
            continue;
        if (lindent[i] <= indent)
            return i;
    }
    return end;
}
int starts_kw(char *p, char *kw)
{
    int i;
    i = 0;
    while (kw[i] && p[i] == kw[i])
        i++;
    return kw[i] == 0 && !is_name_char(p[i]);
}
char *strip_comment(char *p)
{
    int q;
    q = 0;
    while (*p) {
        if (q) {
            if (*p == '\\' && p[1])
                p++;
            else if (*p == q)
                q = 0;
        } else if (*p == '"' || *p == '\'')
            q = *p;
        else if (*p == '#') {
            *p = 0;
            break;
        }
        p++;
    }
    return p;
}

int exec_stmt(int i, int end, int indent)
{
    char *p;
    int bend;
    Val cond;
    curline = i + 1;
    p = ltext[i] + lindent[i];
    bend = block_end(i + 1, end, indent);
    if (starts_kw(p, "if")) {
        int j;
        ep = p + 2;
        cond = *parse_expr();
        if (truthy(&cond) && !eerr) {
            exec_range(i + 1, bend,
                       lindent[i + 1] > indent ?
                       next_indent(i + 1, bend) :
                       indent + 1);
            /* skip elif/else chain */
            j = bend;
            while (j < end && !is_blank(j) &&
                   lindent[j] == indent &&
                   (starts_kw(ltext[j] + indent,
                              "elif") ||
                    starts_kw(ltext[j] + indent,
                              "else")))
                j = block_end(j + 1, end, indent);
            return j;
        }
        j = bend;
        while (j < end && !is_blank(j) &&
               lindent[j] == indent &&
               starts_kw(ltext[j] + indent,
                         "elif")) {
            int eb;
            eb = block_end(j + 1, end, indent);
            curline = j + 1;
            ep = ltext[j] + indent + 4;
            cond = *parse_expr();
        if (truthy(&cond) && !eerr) {
                exec_range(j + 1, eb,
                           next_indent(j + 1, eb));
                j = eb;
                while (j < end && !is_blank(j) &&
                       lindent[j] == indent &&
                       (starts_kw(ltext[j] + indent,
                                  "elif") ||
                        starts_kw(ltext[j] + indent,
                                  "else")))
                    j = block_end(j + 1, end,
                                  indent);
                return j;
            }
            j = eb;
        }
        if (j < end && !is_blank(j) &&
            lindent[j] == indent &&
            starts_kw(ltext[j] + indent, "else")) {
            int eb;
            eb = block_end(j + 1, end, indent);
            exec_range(j + 1, eb,
                       next_indent(j + 1, eb));
            return eb;
        }
        return j;
    }
    if (starts_kw(p, "with")) {
        char name[NAMELEN];
        Val fv;
        ep = p + 4;
        fv = *parse_expr();
        name[0] = 0;
        if (match("as"))
            read_name(name);
        if (name[0])
            set_var(name, &fv);
        exec_range(i + 1, bend,
                   next_indent(i + 1, bend));
        if (fv.t == T_FILE)
            pyf_close(fv.n);
        return bend;
    }
    if (starts_kw(p, "while")) {
        int guard;
        guard = 0;
        while (!eerr && flow == 0) {
            curline = i + 1;
            ep = p + 5;
            cond = *parse_expr();
            if (!truthy(&cond))
                break;
            exec_range(i + 1, bend,
                       next_indent(i + 1, bend));
            if (flow == 1) {
                flow = 0;
                break;
            }
            if (flow == 2)
                flow = 0;
            if (++guard > 100000) {
                seterr("loop too long");
                break;
            }
        }
        return bend;
    }
    if (starts_kw(p, "for")) {
        char name[NAMELEN];
        Val it;
        int k;
        int cnt;
        ep = p + 3;
        read_name(name);
        if (!match("in")) {
            seterr("for needs in");
            return bend;
        }
        it = *parse_expr();
        if (it.t == T_FILE) {
            static char lbuf[512];
            int r;
            while (!eerr && flow == 0) {
                r = pyf_readline(it.n, lbuf,
                                 512);
                if (r <= 0)
                    break;
                { Val tv; tv = *mk(T_STR, 0,
                           pool_str(lbuf, r));
                  set_var(name, &tv); }
                exec_range(i + 1, bend,
                           next_indent(i + 1,
                                       bend));
                if (flow == 1) {
                    flow = 0;
                    break;
                }
                if (flow == 2)
                    flow = 0;
            }
            return bend;
        }
        cnt = 0;
        if (it.t == T_LIST)
            cnt = llen[it.n];
        else if (it.t == T_STR)
            cnt = s_len(it.s);
        else
            seterr("not iterable");
        for (k = 0; k < cnt && !eerr &&
             flow == 0; k++) {
            if (it.t == T_LIST)
                set_var(name, &litems[it.n][k]);
            else {
                char buf[2];
                buf[0] = it.s[k];
                buf[1] = 0;
                { Val tv; tv = *mk(T_STR, 0,
                           pool_str(buf, 1));
                  set_var(name, &tv); }
            }
            exec_range(i + 1, bend,
                       next_indent(i + 1, bend));
            if (flow == 1) {
                flow = 0;
                break;
            }
            if (flow == 2)
                flow = 0;
        }
        return bend;
    }
    if (starts_kw(p, "def")) {
        char name[NAMELEN];
        int fi;
        int j;
        ep = p + 3;
        read_name(name);
        skip_ws();
        fi = find_func(name);
        if (fi < 0) {
            if (nfunc >= MAXFUNC) {
                seterr("too many functions");
                return bend;
            }
            fi = nfunc++;
        }
        s_ncpy(fname[fi], name, NAMELEN);
        fparams[fi][0] = 0;
        if (*ep == '(') {
            ep++;
            j = 0;
            while (*ep && *ep != ')' && j < 47)
                fparams[fi][j++] = *ep++;
            fparams[fi][j] = 0;
            if (*ep == ')')
                ep++;
        }
        fstart[fi] = i + 1;
        fend[fi] = bend;
        findent[fi] = next_indent(i + 1, bend);
        return bend;
    }
    exec_simple(p);
    return i + 1;
}
int next_indent(int start, int end)
{
    int i;
    for (i = start; i < end; i++)
        if (!is_blank(i))
            return lindent[i];
    return 0;
}
int exec_range(int start, int end,
                      int indent)
{
    int i;
    i = start;
    while (i < end && !eerr && flow == 0) {
        if (is_blank(i)) {
            i++;
            continue;
        }
        if (lindent[i] < indent)
            break;
        if (lindent[i] > indent) {
            curline = i + 1;
            seterr("bad indent");
            break;
        }
        i = exec_stmt(i, end, indent);
    }
    return i;
}

