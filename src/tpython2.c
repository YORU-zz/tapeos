/* tpython2.c - Tiny Python atoms/postfix */
#include "tpython.h"
Val *parse_atom(void)
{
    Val v;
    char name[NAMELEN];
    skip_ws();
    if (*ep == '(') {
        ep++;
        v = *parse_expr();
        skip_ws();
        if (*ep == ')')
            ep++;
        else
            seterr("expected )");
        return vcopy(&v);
    }
    if (*ep == '[') {
        int li;
        ep++;
        li = new_list();
        skip_ws();
        if (*ep == ']') {
            ep++;
            return mk(T_LIST, li, NULL);
        }
        for (;;) {
            v = *parse_expr();
            if (llen[li] < MAXITEM)
                litems[li][llen[li]++] = v;
            else
                seterr("list too long");
            skip_ws();
            if (*ep == ',') {
                ep++;
                skip_ws();
                if (*ep == ']') {
                    ep++;
                    break;
                }
                continue;
            }
            if (*ep == ']')
                ep++;
            else
                seterr("expected ]");
            break;
        }
        return mk(T_LIST, li, NULL);
    }
    if (*ep == '"' || *ep == '\'') {
        int q;
        static char buf[120];
        int i;
        q = *ep++;
        i = 0;
        while (*ep && *ep != q && i < 119) {
            if (*ep == '\\' && ep[1]) {
                ep++;
                if (*ep == 'n') buf[i++] = '\n';
                else if (*ep == 't') buf[i++] = '\t';
                else if (*ep == 'r') buf[i++] = '\r';
                else buf[i++] = *ep;
                ep++;
            } else
                buf[i++] = *ep++;
        }
        if (*ep == q)
            ep++;
        else
            seterr("unterminated string");
        buf[i] = 0;
        return mk(T_STR, 0, pool_str(buf, i));
    }
    if (*ep >= '0' && *ep <= '9') {
        int n;
        n = 0;
        while (*ep >= '0' && *ep <= '9')
            n = n * 10 + (*ep++ - '0');
        return mkint(n);
    }
    if (is_name_start(*ep)) {
        int fi;
        read_name(name);
        if (s_eq(name, "True"))
            return mk(T_BOOL, 1, NULL);
        if (s_eq(name, "False"))
            return mk(T_BOOL, 0, NULL);
        if (s_eq(name, "None"))
            return mknone();
        skip_ws();
        if (*ep == '(') {
            Val *args;
            int nargs;
            int handled;
            ep++;
            args = &argstack[argsp];
            argsp += 8;
            nargs = parse_args(args, 8);
            fi = find_func(name);
            if (fi >= 0)
                v = *call_user(fi, args, nargs);
            else {
                v = *builtin(name, args, nargs,
                            &handled);
                if (!handled) {
                    seterr("undefined function");
                    v = *mknone();
                }
            }
            argsp -= 8;
            return vcopy(&v);
        }
        return get_var(name);
    }
    seterr("syntax error");
    if (*ep)
        ep++;
    return mknone();
}

Val *slice_val(Val *v, int a, int b,
                     int hasa, int hasb)
{
    int len;
    int i;
    int li;
    if (v->t == T_STR)
        len = s_len(v->s);
    else if (v->t == T_LIST)
        len = llen[v->n];
    else {
        seterr("not subscriptable");
        return mknone();
    }
    if (!hasa) a = 0;
    if (!hasb) b = len;
    if (a < 0) a += len;
    if (b < 0) b += len;
    if (a < 0) a = 0;
    if (b > len) b = len;
    if (b < a) b = a;
    if (v->t == T_STR)
        return mk(T_STR, 0,
                  pool_str(v->s + a, b - a));
    li = new_list();
    for (i = a; i < b && llen[li] < MAXITEM; i++)
        litems[li][llen[li]++] = litems[v->n][i];
    return mk(T_LIST, li, NULL);
}

Val *parse_postfix(void)
{
    Val v;
    v = *parse_atom();
    for (;;) {
        skip_ws();
        if (*ep == '[') {
            int a;
            int b;
            int hasa;
            int hasb;
            int isslice;
            ep++;
            skip_ws();
            hasa = 0;
            hasb = 0;
            isslice = 0;
            a = 0;
            b = 0;
            if (*ep != ':') {
                { Val tv; tv = *parse_expr(); a = to_int(&tv); }
                hasa = 1;
            }
            skip_ws();
            if (*ep == ':') {
                isslice = 1;
                ep++;
                skip_ws();
                if (*ep != ']') {
                    { Val tv; tv = *parse_expr(); b = to_int(&tv); }
                    hasb = 1;
                }
            }
            skip_ws();
            if (*ep == ']')
                ep++;
            else
                seterr("expected ]");
            if (isslice) {
                v = *slice_val(&v, a, b, hasa, hasb);
            } else if (v.t == T_LIST) {
                int idx;
                idx = a;
                if (idx < 0)
                    idx += llen[v.n];
                if (idx < 0 || idx >= llen[v.n]) {
                    seterr("index out of range");
                    v = *mknone();
                } else
                    v = litems[v.n][idx];
            } else if (v.t == T_STR) {
                int idx;
                char buf[2];
                idx = a;
                if (idx < 0)
                    idx += s_len(v.s);
                if (idx < 0 || idx >= s_len(v.s)) {
                    seterr("index out of range");
                    v = *mknone();
                } else {
                    buf[0] = v.s[idx];
                    buf[1] = 0;
                    v = *mk(T_STR, 0,
                           pool_str(buf, 1));
                }
            } else {
                seterr("not subscriptable");
                v = *mknone();
            }
            continue;
        }
        if (*ep == '.') {
            char name[NAMELEN];
            ep++;
            read_name(name);
            skip_ws();
            if (v.t == T_MOD &&
                s_eq(name, "argv") &&
                *ep != '(') {
                int li;
                int i;
                li = new_list();
                for (i = 0; i < progargc &&
                     llen[li] < MAXITEM; i++)
                    litems[li][llen[li]++] = *mk(T_STR, 0,
                           pool_str(progargv[i],
                                    s_len(progargv[i])));
                v = *mk(T_LIST, li, NULL);
                continue;
            }
            if (*ep != '(') {
                if (v.t == T_FILE &&
                    s_eq(name, "closed")) {
                    v = *mk(T_BOOL,
                            pyf_closed(v.n),
                            NULL);
                    continue;
                }
                seterr("attribute not supported");
                continue;
            }
            ep++;
            {
                Val *args;
                int nargs;
                int i;
                static char buf[120];
                args = &argstack[argsp];
                argsp += 8;
                nargs = parse_args(args, 8);
                if (v.t == T_FILE) {
                    static char fbuf[512];
                    int r;
                    if (s_eq(name, "read")) {
                        r = pyf_read(
                            v.n, fbuf, 512,
                            nargs ? to_int(
                                        &args[0])
                                  : -1);
                        if (r < 0) {
                            seterr("read failed");
                            v = *mknone();
                        } else
                            v = *mk(T_STR, 0,
                                pool_str(fbuf,
                                         r));
                    } else if (s_eq(name,
                                    "readline")) {
                        r = pyf_readline(
                            v.n, fbuf, 512);
                        if (r < 0) {
                            seterr("read failed");
                            v = *mknone();
                        } else
                            v = *mk(T_STR, 0,
                                pool_str(fbuf,
                                         r));
                    } else if (s_eq(name,
                                    "readlines")) {
                        int li;
                        li = new_list();
                        for (;;) {
                            r = pyf_readline(
                                v.n, fbuf, 512);
                            if (r <= 0)
                                break;
                            if (llen[li] <
                                MAXITEM)
                                litems[li]
                                  [llen[li]++] =
                                  *mk(T_STR, 0,
                                    pool_str(
                                      fbuf, r));
                        }
                        v = *mk(T_LIST, li,
                                NULL);
                    } else if (s_eq(name,
                                    "write")) {
                        char wbuf[120];
                        if (nargs < 1) {
                            seterr("write() args");
                            v = *mknone();
                        } else {
                            val_str(&args[0],
                                    wbuf, 120, 0);
                            r = pyf_write(v.n,
                                          wbuf);
                            if (r < 0)
                                seterr(
                                  "write failed");
                            v = *mkint(r);
                        }
                    } else if (s_eq(name,
                                    "writelines")) {
                        int li;
                        int k;
                        r = 0;
                        if (nargs >= 1 &&
                            args[0].t ==
                                T_LIST) {
                            li = args[0].n;
                            for (k = 0;
                                 k < llen[li];
                                 k++) {
                                char wbuf[120];
                                val_str(
                                  &litems[li][k],
                                  wbuf, 120, 0);
                                r += pyf_write(
                                    v.n, wbuf);
                            }
                        }
                        v = *mkint(r);
                    } else if (s_eq(name,
                                    "close")) {
                        if (pyf_close(v.n) < 0)
                            seterr(
                              "close failed");
                        v = *mknone();
                    } else if (s_eq(name,
                                    "tell")) {
                        v = *mkint(
                            pyf_tell(v.n));
                    } else if (s_eq(name,
                                    "seek")) {
                        v = *mkint(pyf_seek(
                            v.n,
                            nargs ? to_int(
                                        &args[0])
                                  : 0));
                    } else if (s_eq(name,
                                    "flush")) {
                        v = *mknone();
                    } else {
                        seterr("no such method");
                        v = *mknone();
                    }
                } else if (v.t == T_MOD &&
                    s_eq(name, "exit")) {
                    exitcode = nargs ?
                        to_int(&args[0]) : 0;
                    flow = 4;
                    v = *mknone();
                } else if (v.t == T_LIST &&
                           s_eq(name, "append")) {
                    if (llen[v.n] < MAXITEM)
                        litems[v.n][llen[v.n]++] =
                            args[0];
                    else
                        seterr("list too long");
                    v = *mknone();
                } else if (v.t == T_LIST &&
                           s_eq(name, "pop")) {
                    int idx;
                    idx = nargs ? to_int(&args[0]) :
                        llen[v.n] - 1;
                    if (idx < 0)
                        idx += llen[v.n];
                    if (idx < 0 ||
                        idx >= llen[v.n]) {
                        seterr("pop out of range");
                        v = *mknone();
                    } else {
                        Val r;
                        r = litems[v.n][idx];
                        for (i = idx;
                             i + 1 < llen[v.n]; i++)
                            litems[v.n][i] =
                                litems[v.n][i + 1];
                        llen[v.n]--;
                        v = r;
                    }
                } else if (v.t == T_STR &&
                           (s_eq(name, "upper") ||
                            s_eq(name, "lower"))) {
                    s_ncpy(buf, v.s, 120);
                    for (i = 0; buf[i]; i++) {
                        if (s_eq(name, "upper") &&
                            buf[i] >= 'a' &&
                            buf[i] <= 'z')
                            buf[i] -= 32;
                        if (s_eq(name, "lower") &&
                            buf[i] >= 'A' &&
                            buf[i] <= 'Z')
                            buf[i] += 32;
                    }
                    v = *mk(T_STR, 0,
                           pool_str(buf, s_len(buf)));
                } else if (v.t == T_STR &&
                           s_eq(name, "strip")) {
                    char *p;
                    int len;
                    p = v.s;
                    while (*p == ' ' || *p == '\t' ||
                           *p == '\n' || *p == '\r')
                        p++;
                    len = s_len(p);
                    while (len > 0 &&
                           (p[len - 1] == ' ' ||
                            p[len - 1] == '\t' ||
                            p[len - 1] == '\n' ||
                            p[len - 1] == '\r'))
                        len--;
                    v = *mk(T_STR, 0,
                           pool_str(p, len));
                } else if (v.t == T_STR &&
                           s_eq(name, "split")) {
                    int li;
                    char *p;
                    li = new_list();
                    p = v.s;
                    while (*p) {
                        char *start;
                        while (*p == ' ' ||
                               *p == '\t')
                            p++;
                        if (!*p)
                            break;
                        start = p;
                        while (*p && *p != ' ' &&
                               *p != '\t')
                            p++;
                        if (llen[li] < MAXITEM)
                            litems[li][llen[li]++] = *mk(T_STR, 0,
                                   pool_str(start,
                                            p - start));
                    }
                    v = *mk(T_LIST, li, NULL);
                } else if (v.t == T_STR &&
                           s_eq(name, "join")) {
                    buf[0] = 0;
                    if (nargs == 1 &&
                        args[0].t == T_LIST) {
                        int li;
                        li = args[0].n;
                        for (i = 0; i < llen[li];
                             i++) {
                            char sub[64];
                            if (i > 0)
                                s_ncpy(&buf[s_len(buf)],
                                       v.s,
                                       120 -
                                       s_len(buf));
                            val_str(&litems[li][i],
                                    sub,
                                    64,
                                    0);
                            s_ncpy(&buf[s_len(buf)],
                                   sub,
                                   120 -
                                   s_len(buf));
                        }
                    }
                    v = *mk(T_STR, 0,
                           pool_str(buf, s_len(buf)));
                } else {
                    seterr("no such method");
                    v = *mknone();
                }
                argsp -= 8;
            }
            continue;
        }
        break;
    }
    return vcopy(&v);
}

