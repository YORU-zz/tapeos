#include "tperl.h"
Val *builtin2_b(char *name, int ctx)
{
    Val *args[MAXARG];
    int n, i;
    if (scmp(name, "open") == 0) {
        int paren = 0;
        char fhname[24];
        int have_name = 0;
        LvEnt lv;
        int lkind = LV_NONE;
        Val *mode_v = 0, *file_v = 0;
        int fh, mode = 'r';
        char fname[64];
        fhname[0] = 0;
        skip();
        if (*p == '(') { paren = 1; p++; }
        skip();
        if (peek_word("my") || peek_word("our") ||
            peek_word("local")) {
            char kw[24];
            read_ident(kw, 24);
            eval_decl(scmp(kw, "our") != 0);
            lkind = lv_kind;
            lv.kind = lv_kind; lv.sym = lv_sym;
            lv.arr = lv_arr; lv.hash = lv_hash;
            lv.idx = lv_idx; lv.key = lv_key;
        } else if (*p == '$') {
            Val *v = eval_assign(0);
            vdec(v);
            lkind = lv_kind;
            lv.kind = lv_kind; lv.sym = lv_sym;
            lv.arr = lv_arr; lv.hash = lv_hash;
            lv.idx = lv_idx; lv.key = lv_key;
        } else if (isalpha_(*p)) {
            read_ident(fhname, 24);
            have_name = 1;
        }
        skip();
        if (*p == ',') {
            p++;
            mode_v = eval_bin(3, 0);
            skip();
            if (*p == ',') {
                p++;
                file_v = eval_bin(3, 0);
            }
        }
        if (paren) expect_ch(')');
        if (!file_v && mode_v) {
            /* two-arg: mode_v is "<file" etc */
            file_v = mode_v;
            mode_v = 0;
        }
        if (!file_v) return 0;
        sncpy(fname, file_v->s, 63);
        if (mode_v) {
            if (mode_v->s[0] == '>') mode = 'w';
            else mode = 'r';
            if (mode_v->s[0] == '>' &&
                mode_v->s[1] == '>')
                mode = 'a';
        } else {
            if (fname[0] == '<') {
                mode = 'r';
                smove(fname, fname + 1,
                        slen(fname));
            } else if (fname[0] == '>') {
                if (fname[1] == '>') {
                    mode = 'a';
                    smove(fname, fname + 2,
                            slen(fname) - 1);
                } else {
                    mode = 'w';
                    smove(fname, fname + 1,
                            slen(fname));
                }
            }
            while (fname[0] == ' ')
                smove(fname, fname + 1,
                        slen(fname));
        }
        if (mode == 'a') {
            /* append: read old content, then
             * open write and replay */
            int rf = fh_open(fname, 'r');
            SBuf b;
            sb_init(&b);
            if (rf >= 0) {
                int c;
                while ((c = fh_getc(rf)) >= 0)
                    sb_ch(&b, c);
                fh_close(rf);
            }
            fh = fh_open(fname, 'w');
            if (fh >= 0 && b.n > 0) {
                Val *old = vnew(b.s, b.n);
                fh_write(fh, old);
                vdec(old);
            }
            hfree(b.s);
        } else {
            fh = fh_open(fname, mode);
        }
        vdec(mode_v);
        vdec(file_v);
        if (fh < 0) return 0;
        if (have_name) fh_register(fhname, fh);
        if (lkind != LV_NONE) {
            Val *mk = fh_marker(fh);
            lv_kind = lkind;
            lv_sym = lv.sym; lv_arr = lv.arr;
            lv_hash = lv.hash; lv_idx = lv.idx;
            lv_key = lv.key;
            lv_set(mk);
            vdec(mk);
        }
        return vnum(1);
    }
    if (scmp(name, "close") == 0 ||
        scmp(name, "eof") == 0 ||
        scmp(name, "binmode") == 0 ||
        scmp(name, "readline") == 0 ||
        scmp(name, "getc") == 0 ||
        scmp(name, "fileno") == 0) {
        int fh = 0;
        skip();
        if (*p == '(') {
            p++;
            skip();
            if (*p == ')') { p++; }
            else if (isalpha_(*p)) {
                char *save = p;
                char id[24];
                read_ident(id, 24);
                if (fh_by_name(id) >= 0) {
                    fh = fh_by_name(id);
                    expect_ch(')');
                } else {
                    p = save;
                    n = eval_list(args, MAXARG);
                    expect_ch(')');
                    fh = n > 0 ?
                        fh_of_val(args[0]) : 0;
                    free_args(args, n);
                }
            } else {
                n = eval_list(args, MAXARG);
                expect_ch(')');
                fh = n > 0 ? fh_of_val(args[0]) : 0;
                free_args(args, n);
            }
        } else {
            n = parse_args(args, MAXARG);
            fh = n > 0 ? fh_of_val(args[0]) : 0;
            free_args(args, n);
        }
        if (fh < 0) fh = 0;
        if (name[0] == 'c' && name[1] == 'l')
            return fh_close(fh) ? vnum(1) : 0;
        if (name[0] == 'e')
            return (fh >= 3 && fhs[fh].eof) ?
                vnum(1) : vstr("");
        if (name[0] == 'b') return vnum(1);
        if (name[0] == 'f') return vnum(fh);
        if (name[0] == 'r') return fh_readline(fh);
        /* getc */
        if (fh == 0) {
            Val *line = fh_readline(0);
            int c = line && line->len ?
                (unsigned char)line->s[0] : -1;
            vdec(line);
            return c < 0 ? 0 : vnew((char *)&c, 1);
        }
        {
            int c = fh_getc(fh);
            char t[2];
            if (c < 0) return 0;
            t[0] = c; t[1] = 0;
            return vnew(t, 1);
        }
    }
    return 0;
}

