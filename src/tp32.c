#include "tperl.h"
Val *do_require(char *name, int is_use,
                       Val **imports, int nimp)
{
    Sym *inc = sym_get("INC");
    Sym *incarr = sym_get("INC");
    Hash *inch = sym_hash(inc);
    Arr *inca = sym_arr(incarr);
    Val *key = vstr(name);
    char *src = 0;
    int srclen = 0;
    char found[80];
    char modpkg[24];
    int i;
    found[0] = 0;
    sncpy(modpkg, name, 23);
    if (is_use != 2 && hash_get(inch, key)) {
        vdec(key);
        if (is_use == 1)
            import_subs(modpkg, imports, nimp,
                        imports != 0);
        return vnum(1);
    }
    /* build candidate file names */
    {
        char cand[4][64];
        int ncand = 0;
        int is_path = 0;
        for (i = 0; name[i]; i++)
            if (name[i] == '/' || name[i] == '.' ||
                (name[i] == ':' &&
                 name[i+1] != ':' &&
                 (i == 0 || name[i-1] != ':')))
                is_path = 1;
        if (is_path) {
            sncpy(cand[ncand++], name, 63);
        } else {
            /* Foo::Bar -> FOO/BAR.PM, Foo/Bar.pm */
            char up[64], orig[64];
            int j;
            sncpy(up, name, 50);
            sncpy(orig, name, 50);
            for (j = 0; up[j]; j++) {
                if (up[j] == ':' &&
                    up[j+1] == ':') {
                    up[j] = '/';
                    /* shift left */
                    smove(up + j + 1, up + j + 2,
                            slen(up + j + 2) + 1);
                }
                up[j] = toupper_(up[j]);
            }
            for (j = 0; orig[j]; j++) {
                if (orig[j] == ':' &&
                    orig[j+1] == ':') {
                    orig[j] = '/';
                    smove(orig + j + 1,
                            orig + j + 2,
                            slen(orig + j + 2) + 1);
                }
            }
            sncpy(cand[ncand], up, 55);
            scpy(cand[ncand] + slen(cand[ncand]),
                 ".PM");
            ncand++;
            sncpy(cand[ncand], orig, 55);
            scpy(cand[ncand] + slen(cand[ncand]),
                 ".pm");
            ncand++;
            sncpy(cand[ncand++], up, 63);
        }
        /* try direct, then @INC entries */
        for (i = 0; i < ncand && !src; i++) {
            src = read_whole_file(cand[i],
                                  &srclen);
            if (src) sncpy(found, cand[i], 79);
        }
        for (i = 0; i < inca->n && !src; i++) {
            int j;
            Val *dir = inca->v[i];
            if (!dir) continue;
            for (j = 0; j < ncand && !src; j++) {
                char path[96];
                sncpy(path, dir->s, 60);
                if (path[0] &&
                    path[slen(path)-1] != '/' &&
                    path[slen(path)-1] != ':')
                    scpy(path + slen(path), "/");
                scpy(path + slen(path), cand[j]);
                src = read_whole_file(path,
                                      &srclen);
                if (src) sncpy(found, path, 79);
            }
        }
    }
    if (!src) {
        char buf[96];
        if (is_use == 2) {
            vdec(key);
            return 0;
        }
        scpy(buf, "Can't locate ");
        scpy(buf + slen(buf), name);
        scpy(buf + slen(buf), " in @INC");
        die_msg(buf);
        vdec(key);
        return 0;
    }
    {
        Val *fv = vstr(found);
        hash_set(inch, key, fv);
        {
            char alt[64];
            int j;
            sncpy(alt, name, 50);
            for (j = 0; alt[j]; j++)
                if (alt[j] == ':' &&
                    alt[j+1] == ':') {
                    alt[j] = '/';
                    smove(alt + j + 1, alt + j + 2,
                          slen(alt + j + 2) + 1);
                }
            if (!(slen(alt) > 3 &&
                  alt[slen(alt)-3] == '.'))
                scpy(alt + slen(alt), ".pm");
            {
                Val *ak = vstr(alt);
                hash_set(inch, ak, fv);
                vdec(ak);
            }
        }
        vdec(fv);
    }
    vdec(key);
    /* execute module */
    {
        char *save_p = p;
        char save_pkg[24];
        Val *save_last = lastv;
        int save_flow = flow;
        int save_nbegin = nbegin;
        int save_nend = nend;
        Val *result;
        sncpy(save_pkg, curpkg, 23);
        sncpy(curpkg, "main", 23);
        {
            char *save_src = cur_src_start;
            cur_src_start = src;
            prescan(src);
        /* BEGIN blocks from this module */
        {
            int b;
            for (b = save_nbegin; b < nbegin; b++) {
                Val *r = exec_block_value(
                    begin_bodies[b]);
                vdec(r);
                if (flow) break;
            }
            nbegin = save_nbegin;
        }
        lastv = 0;
        flow = 0;
        p = src;
        exec_block();
        result = vinc(lastv);
        vdec(lastv);
        lastv = save_last;
        sncpy(curpkg, save_pkg, 23);
        p = save_p;
        cur_src_start = save_src;
        }
        if (flow == 4 || flow == 5) {
            vdec(result);
            return 0;
        }
        flow = save_flow;
        (void)save_nend;
        if (is_use != 2 && !vtrue(result)) {
            char buf[96];
            scpy(buf, name);
            scpy(buf + slen(buf),
                 " did not return a true value");
            die_msg(buf);
            vdec(result);
            return 0;
        }
        if (is_use == 1) {
            /* module package: name as given
             * (Foo::Bar) */
            import_subs(modpkg, imports, nimp,
                        imports != 0);
        }
        return result;
    }
}

