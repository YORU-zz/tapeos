#include "tperl.h"
void prescan(char *src)
{
    char *save = p;
    char pkg[24];
    int depth = 0;
    sncpy(pkg, "main", 23);
    p = src;
    for (;;) {
        int c;
        skip();
        c = (unsigned char)*p;
        if (!c) break;
        if (c == '\'' || c == '"' || c == '`') {
            int len;
            char *s;
            p++;
            s = read_delimited(c, &len);
            hfree(s);
            continue;
        }
        if (c == '{') { depth++; p++; continue; }
        if (c == '}') { depth--; p++; continue; }
        if (depth == 0 && isalpha_(c)) {
            char id[24];
            char *idstart = p;
            read_ident(id, 24);
            if (scmp(id, "package") == 0) {
                read_ident(pkg, 24);
                continue;
            }
            if (scmp(id, "sub") == 0) {
                char name[32];
                skip();
                if (isalpha_(*p)) {
                    read_ident(name, 32);
                    skip();
                    if (*p == '(') {
                        int d = 0;
                        while (*p) {
                            if (*p == '(') d++;
                            else if (*p == ')') {
                                d--;
                                if (d == 0) {
                                    p++;
                                    break;
                                }
                            }
                            p++;
                        }
                    }
                    skip();
                    if (*p == '{') {
                        p++;
                        register_sub(name, pkg, p);
                        p = block_end(p);
                        continue;
                    }
                }
                continue;
            }
            if (scmp(id, "BEGIN") == 0 ||
                scmp(id, "END") == 0) {
                skip();
                if (*p == '{') {
                    p++;
                    if (id[0] == 'B') {
                        if (nbegin < 8)
                            begin_bodies[nbegin++] = p;
                    } else {
                        if (nend < 8)
                            end_bodies[nend++] = p;
                    }
                    p = block_end(p);
                    continue;
                }
                continue;
            }
            if (scmp(id, "use") == 0) {
                char savepkg[24];
                sncpy(savepkg, curpkg, 23);
                sncpy(curpkg, pkg, 23);
                p = idstart;
                module_use(1);
                sncpy(curpkg, savepkg, 23);
                continue;
            }
            (void)idstart;
            continue;
        }
        p++;
    }
    p = save;
}

char *read_whole_file(char *name, int *outlen)
{
    int fh = fh_open(name, 'r');
    SBuf b;
    int c;
    if (fh < 0) return 0;
    sb_init(&b);
    while ((c = fh_getc(fh)) >= 0)
        sb_ch(&b, c);
    fh_close(fh);
    *outlen = b.n;
    return b.s;
}

void import_subs(char *modpkg,
                        Val **imports, int nimp,
                        int have_list)
{
    int i;
    if (!have_list) {
        /* @EXPORT in module package */
        char q[40];
        Sym *s;
        sncpy(q, modpkg, 20);
        scpy(q + slen(q), "::EXPORT");
        q[15] = 0;
        s = sym_find(q);
        if (!s || !s->av) return;
        for (i = 0; i < s->av->n; i++) {
            Val *nm = s->av->v[i];
            char full[40];
            Sub *target;
            if (!nm) continue;
            sncpy(full, modpkg, 20);
            scpy(full + slen(full), "::");
            scpy(full + slen(full), nm->s);
            target = 0;
            {
                int j;
                for (j = 0; j < nsub; j++)
                    if (scmp(subpool[j].name,
                             full) == 0)
                        target = &subpool[j];
            }
            if (target)
                register_sub(nm->s, curpkg,
                             target->body);
            /* also import $/@/% EXPORT_OK vars
             * are not handled */
        }
        return;
    }
    for (i = 0; i < nimp; i++) {
        Val *nm = imports[i];
        char full[40];
        Sub *target = 0;
        int j;
        if (!nm) continue;
        sncpy(full, modpkg, 20);
        scpy(full + slen(full), "::");
        scpy(full + slen(full), nm->s);
        for (j = 0; j < nsub; j++)
            if (scmp(subpool[j].name, full) == 0)
                target = &subpool[j];
        if (target)
            register_sub(nm->s, curpkg,
                         target->body);
        else {
            char buf[80];
            scpy(buf, "\"");
            scpy(buf + slen(buf), nm->s);
            scpy(buf + slen(buf),
                 "\" is not exported by ");
            scpy(buf + slen(buf), modpkg);
            die_msg(buf);
            return;
        }
    }
}

