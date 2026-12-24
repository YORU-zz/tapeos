#include "tperl.h"
void module_use(int is_use)
{
    char id[24];
    char mod[32];
    read_ident(id, 24); /* use */
    skip();
    if (isdig(*p)) {
        /* use 5.010; */
        Val *v = eval_assign(0);
        vdec(v);
        skip();
        if (*p == ';') p++;
        return;
    }
    read_ident(mod, 32);
    if (scmp(mod, "strict") == 0 ||
        scmp(mod, "warnings") == 0 ||
        scmp(mod, "utf8") == 0 ||
        scmp(mod, "feature") == 0 ||
        scmp(mod, "Exporter") == 0 ||
        scmp(mod, "vars") == 0 ||
        scmp(mod, "base") == 0 ||
        scmp(mod, "parent") == 0 ||
        scmp(mod, "bytes") == 0 ||
        scmp(mod, "integer") == 0) {
        /* skip to ; */
        skip_bin(0);
        skip();
        if (*p == ';') p++;
        return;
    }
    if (scmp(mod, "lib") == 0) {
        Val *args[MAXARG];
        int n, i;
        Sym *inc = sym_get("INC");
        Arr *a = sym_arr(inc);
        n = parse_args(args, MAXARG);
        for (i = n - 1; i >= 0; i--) {
            /* unshift */
            arr_grow(a, a->n + 1);
            smove(&a->v[1], &a->v[0],
                    a->n * sizeof(Val *));
            a->v[0] = vinc(args[i]);
            a->n++;
        }
        free_args(args, n);
        skip();
        if (*p == ';') p++;
        return;
    }
    if (scmp(mod, "constant") == 0) {
        /* use constant NAME => value; */
        char cname[24];
        Val *v;
        skip();
        read_ident(cname, 24);
        skip();
        if (p[0] == '=' && p[1] == '>') p += 2;
        v = eval_assign(0);
        if (list_flag) v = list_to_scalar();
        /* register as sub with const body:
         * encode by storing in a symbol and
         * a body that returns it is complex;
         * use a dedicated const sub entry */
        {
            int i;
            char full[40];
            if (scmp(curpkg, "main") == 0)
                sncpy(full, cname, 39);
            else {
                sncpy(full, curpkg, 20);
                scpy(full + slen(full), "::");
                scpy(full + slen(full), cname);
            }
            for (i = 0; i < nsub; i++)
                if (scmp(subpool[i].name, full)
                    == 0)
                    break;
            if (i == nsub && nsub < MAXSUB) {
                sncpy(subpool[nsub].name, full,
                      39);
                sncpy(subpool[nsub].pkg, curpkg,
                      23);
                subpool[nsub].body = 0;
                nsub++;
            }
            if (i < nsub) {
                /* stash value in symbol
                 * __const_<full> */
                char q[40];
                Sym *s;
                scpy(q, "__c_");
                scpy(q + slen(q), full);
                s = sym_get(q);
                vdec(s->sv);
                s->sv = vinc(v);
                subpool[i].body = (char *)1;
            }
        }
        vdec(v);
        skip();
        if (*p == ';') p++;
        return;
    }
    /* general module */
    {
        Val *imports[MAXARG];
        int nimp = 0;
        int have_list = 0;
        skip();
        if (*p == '(') {
            p++;
            skip();
            have_list = 1;
            if (*p != ')')
                nimp = eval_list(imports,
                                 MAXARG);
            expect_ch(')');
        } else if (peek_word("qw")) {
            Val *v;
            have_list = 1;
            v = eval_assign(1);
            if (list_flag) {
                int i;
                nimp = list_n;
                for (i = 0; i < nimp; i++)
                    imports[i] = list_res[i];
                list_flag = 0;
            } else {
                vdec(v);
            }
        } else if (isdig(*p)) {
            Val *v = eval_assign(0);
            vdec(v);
        }
        {
            Val *r = do_require(mod, 1,
                have_list ? imports : 0, nimp);
            vdec(r);
        }
        free_args(imports, nimp);
        skip();
        if (*p == ';') p++;
    }
    (void)is_use;
}

char *libpath_str(void)
{
#ifdef __CC__
    /* ENVEXT LIBPATH cell at 0xE050 (ENV v4, 2026-12-24) when ENV
     * magic present; else default */
    char *magic = (char *)0xE4B0;
    if (magic[0] == 'E' && magic[1] == 'V' &&
        magic[2] >= 4)
        return (char *)0xE050;
    return "FD0:/SHARE;FD0:/LIB;RD0:/SHARE;RD0:/LIB";
#else
    char *e = getenv("LIBPATH");
    return e ? e : "FD0:/SHARE;FD0:/LIB;RD0:/SHARE;RD0:/LIB";
#endif
}

char *path_str(void)
{
#ifdef __CC__
    char *magic = (char *)0xE4B0;
    if (magic[0] == 'E' && magic[1] == 'V' &&
        magic[2] >= 4)
        return (char *)0xE000;
    return "FD0:/BIN;RD0:/BIN";
#else
    char *e = getenv("PATH");
    return e ? e : "FD0:/BIN;RD0:/BIN";
#endif
}

void init_inc_env(void)
{
    Sym *inc = sym_get("INC");
    Arr *a = sym_arr(inc);
    Sym *env = sym_get("ENV");
    Hash *h = sym_hash(env);
    char *lp = libpath_str();
    char buf[160];
    int i, st;
    Val *v;
    arr_push(a, v = vstr("."));
    vdec(v);
    sncpy(buf, lp, 159);
    st = 0;
    for (i = 0; ; i++) {
        if (buf[i] == ';' || buf[i] == 0) {
            if (i > st) {
                v = vnew(buf + st, i - st);
                arr_push(a, v);
                vdec(v);
            }
            if (!buf[i]) break;
            st = i + 1;
        }
    }
    {
        Val *k = vstr("LIBPATH");
        Val *val = vstr(lp);
        hash_set(h, k, val);
        vdec(k); vdec(val);
        k = vstr("PATH");
        val = vstr(path_str());
        hash_set(h, k, val);
        vdec(k); vdec(val);
    }
    /* $/ , $" etc not supported */
    sym_get("0");
    sym_get("@");
    sym_get("_");
    sym_get("ARGV");
    sym_arr(sym_get("ARGV"));
    sym_hash(sym_get("INC"));
}

