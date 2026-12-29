/* tclas8.c - Tiny COBOL file table, COPY
 * copybook inclusion and DATA division
 * parsing, split from tclas2.c for CC's
 * per-file relocation cap (B37). */
#include "tclas.h"
extern int cob_flow;
void cob_exec_stmt(char *p, int *pc, int end);
#define MAXFILE 4
#define MAXGROUP 8
#define MAXFIELD 8
char fname_[MAXFILE][NAMELEN];
char fpath[MAXFILE][48];
char frec[MAXFILE][NAMELEN];
char fstatus[MAXFILE][NAMELEN];
int nfile;
int fopen_idx;
char gname_[MAXGROUP][NAMELEN];
char gfield[MAXGROUP][MAXFIELD][NAMELEN];
int gnfield[MAXGROUP];
int ngroup;
int proc_start;
char *cob_trim(char *p);
int find_file(char *name)
{
    int i;
    for (i = 0; i < nfile; i++)
        if (s_eq(fname_[i], name))
            return i;
    return -1;
}
void set_status(int fi, char *code)
{
    if (fi >= 0 && fstatus[fi][0])
        set_sval(fstatus[fi], code);
}
int find_group(char *name)
{
    int i;
    for (i = 0; i < ngroup; i++)
        if (s_eq(gname_[i], name))
            return i;
    return -1;
}
/* COPY: load the copybook, normalise it the
   way normalize() treats the main source
   (uppercase, hyphen to underscore except
   END-), split it into lines and hand the
   lines to the caller through a swapped
   ltext/nlines.  Returns line count or -1;
   the caller restores with copy_restore. */
static char *save_ltext[MAXLINE];
static int save_nlines;
static int save_proc;
static char *copy_lines[MAXLINE];
void copy_normalize(char *b)
{
    int i;
    int q;
    q = 0;
    for (i = 0; b[i]; i++) {
        int c;
        c = b[i] & 255;
        if (q) {
            if (c == q)
                q = 0;
        } else if (c == '"' || c == '\'')
            q = c;
        else {
            b[i] = upc(c);
            if (c == '-' &&
                !(i >= 3 && b[i - 3] == 'E' &&
                  b[i - 2] == 'N' &&
                  b[i - 1] == 'D') &&
                i > 0 &&
                ((b[i - 1] >= 'A' &&
                  b[i - 1] <= 'Z') ||
                 (b[i - 1] >= '0' &&
                  b[i - 1] <= '9')) &&
                ((b[i + 1] >= 'A' &&
                  b[i + 1] <= 'Z') ||
                 (b[i + 1] >= 'a' &&
                  b[i + 1] <= 'z')))
                b[i] = '_';
        }
    }
}
int copy_load(char *name)
{
    char *text;
    char *p;
    int len;
    int n;
    int i;
    text = tf_load_text(name, &len);
    if (!text)
        return -1;
    copy_normalize(text);
    n = 0;
    p = text;
    while (*p && n < MAXLINE) {
        char *start;
        int l;
        start = p;
        copy_lines[n] = start;
        while (*p && *p != '\n')
            p++;
        if (*p == '\n') {
            *p = 0;
            p++;
        }
        l = s_len(start);
        if (l > 0 && start[l - 1] == '\r')
            start[l - 1] = 0;
        n++;
    }
    for (i = 0; i < nlines; i++)
        save_ltext[i] = ltext[i];
    save_nlines = nlines;
    save_proc = proc_start;
    for (i = 0; i < n; i++)
        ltext[i] = copy_lines[i];
    nlines = n;
    proc_start = 0;
    return n;
}
void copy_restore(void)
{
    int i;
    for (i = 0; i < save_nlines; i++)
        ltext[i] = save_ltext[i];
    nlines = save_nlines;
    proc_start = save_proc;
}
/* read a COPY operand: "file" or bare name
   (bare name gains .CPY when it has no dot) */
void read_copy_name(char *buf, int cap)
{
    char name[NAMELEN];
    int i;
    int dot;
    skip_ws();
    if (is_str_start()) {
        parse_str(buf, cap);
        return;
    }
    read_name(name);
    s_ncpy(buf, name, cap);
    dot = 0;
    for (i = 0; buf[i]; i++)
        if (buf[i] == '.')
            dot = 1;
    if (!dot && s_len(buf) + 4 < cap) {
        int l;
        l = s_len(buf);
        buf[l] = '.';
        buf[l + 1] = 'C';
        buf[l + 2] = 'P';
        buf[l + 3] = 'Y';
        buf[l + 4] = 0;
    }
}
/* one DATA line: level name PIC ...
   [OCCURS n] [VALUE v].  Level 01 with no
   PIC opens a group; deeper levels join it
   as fields (and are plain variables). */
static int cur_group;
void parse_data_line(char *p)
{
    char name[NAMELEN];
    char buf[STRLEN];
    int level;
    int type;
    int dim;
    int hasval;
    int val;
    int haspic;
    ep = p;
    skip_ws();
    if (*ep < '0' || *ep > '9')
        return;
    level = 0;
    while (*ep >= '0' && *ep <= '9') {
        level = level * 10 + (*ep - '0');
        ep++;
    }
    read_name(name);
    if (!name[0] || s_eq(name, "FILLER"))
        return;
    type = 0;
    dim = 0;
    hasval = 0;
    val = 0;
    haspic = 0;
    buf[0] = 0;
    while (*ep) {
        if (kw("PIC") || kw("PICTURE")) {
            haspic = 1;
            skip_ws();
            if (*ep == 'X' || *ep == 'A')
                type = 1;
            while (*ep && *ep != ' ' &&
                   *ep != '\t')
                ep++;
        } else if (kw("OCCURS")) {
            dim = parse_expr();
        } else if (kw("VALUE")) {
            skip_ws();
            if (is_str_start()) {
                parse_str(buf, STRLEN);
                type = 1;
            } else
                val = parse_expr();
            hasval = 1;
        } else if (*ep == '.')
            break;
        else {
            while (*ep && *ep != ' ' &&
                   *ep != '\t')
                ep++;
        }
        skip_ws();
    }
    if (level == 1 && !haspic) {
        if (ngroup < MAXGROUP) {
            cur_group = ngroup;
            ngroup++;
            s_ncpy(gname_[cur_group], name,
                   NAMELEN);
            gnfield[cur_group] = 0;
        } else
            cur_group = -1;
        return;
    }
    if (level == 1)
        cur_group = -1;
    else if (cur_group >= 0 &&
             gnfield[cur_group] < MAXFIELD) {
        s_ncpy(gfield[cur_group]
                     [gnfield[cur_group]],
               name, NAMELEN);
        gnfield[cur_group]++;
    }
    make_var(name, type, dim);
    if (hasval) {
        if (type)
            set_sval(name, buf);
        else
            set_ival(name, -1, val);
    }
}
void parse_data(void)
{
    int i;
    int in_data;
    int cur_fd;
    int last_fi;
    char name[NAMELEN];
    in_data = 0;
    cur_fd = -1;
    last_fi = -1;
    cur_group = -1;
    proc_start = nlines;
    for (i = 0; i < nlines; i++) {
        char *p;
        p = cob_trim(ltext[i]);
        ep = p;
        if (peek_kw("PROCEDURE")) {
            proc_start = i + 1;
            break;
        }
        if (peek_kw("DATA")) {
            in_data = 1;
            continue;
        }
        /* SELECT name ASSIGN TO "file"
           [FILE STATUS IS var] (ENVIRONMENT) */
        if (kw("SELECT")) {
            int fi;
            read_name(name);
            fi = find_file(name);
            if (fi < 0 && nfile < MAXFILE) {
                fi = nfile;
                nfile++;
                s_ncpy(fname_[fi], name,
                       NAMELEN);
                fpath[fi][0] = 0;
                frec[fi][0] = 0;
                fstatus[fi][0] = 0;
            }
            last_fi = fi;
            if (fi >= 0) {
                kw("ASSIGN");
                kw("TO");
                skip_ws();
                if (is_str_start())
                    parse_str(fpath[fi], 48);
                else
                    read_name(fpath[fi]);
                /* scan the rest for STATUS */
                while (*ep) {
                    if (kw("STATUS")) {
                        kw("IS");
                        read_name(
                            fstatus[fi]);
                        break;
                    }
                    ep++;
                }
            }
            continue;
        }
        /* FILE STATUS continuation line of
           the previous SELECT */
        if (last_fi >= 0 && peek_kw("FILE")) {
            while (*ep) {
                if (kw("STATUS")) {
                    kw("IS");
                    read_name(
                        fstatus[last_fi]);
                    break;
                }
                ep++;
            }
            continue;
        }
        if (!in_data)
            continue;
        if (kw("COPY")) {
            char path[48];
            int n;
            int j;
            read_copy_name(path, 48);
            n = copy_load(path);
            if (n < 0) {
                seterr("COPY file not found");
                continue;
            }
            for (j = 0; j < n; j++)
                parse_data_line(
                    cob_trim(ltext[j]));
            copy_restore();
            continue;
        }
        /* FD name. then its 01 record */
        if (kw("FD")) {
            read_name(name);
            cur_fd = find_file(name);
            continue;
        }
        if (peek_kw("FILE") ||
            peek_kw("WORKING-STORAGE") ||
            peek_kw("LINKAGE") ||
            peek_kw("SECTION"))
            continue;
        {
            char *save;
            int level;
            save = ep;
            skip_ws();
            level = 0;
            while (*ep >= '0' && *ep <= '9') {
                level = level * 10 +
                        (*ep - '0');
                ep++;
            }
            read_name(name);
            ep = save;
            if (cur_fd >= 0 && level == 1 &&
                name[0]) {
                s_ncpy(frec[cur_fd], name,
                       NAMELEN);
                cur_fd = -1;
            }
        }
        parse_data_line(p);
    }
    if (proc_start >= nlines)
        proc_start = 0;
}
int cob_eval_cond(void);
int cob_find_block_end(int start, int end,
                       char *endkw, int *else_pc);
int cob_exec_range(int start, int end);
/* EVALUATE / COPY / file statements, moved
   out of exec_stmt (tclas2.c) for CC's
   per-file relocation cap.  Returns 1 when
   the statement was one of these. */
int cob_exec_ext(int *pc, int end)
{
    char name[NAMELEN];
    char buf[STRLEN];
    if (kw("EVALUATE")) {
        int sel;
        int is_true;
        int end_pc;
        int else_pc;
        int i;
        int done;
        int nest;
        is_true = kw("TRUE");
        sel = is_true ? 1 : cob_eval_cond();
        end_pc = cob_find_block_end(*pc + 1, end,
                                "END-EVALUATE",
                                &else_pc);
        done = 0;
        i = *pc + 1;
        nest = 0;
        while (i < end_pc && !eerr && !cob_flow) {
            char *p2;
            p2 = cob_trim(ltext[i]);
            ep = p2;
            if (peek_kw("IF") ||
                peek_kw("PERFORM") ||
                peek_kw("EVALUATE"))
                nest++;
            else if (peek_kw("END-IF") ||
                     peek_kw("END-PERFORM") ||
                     peek_kw("END-EVALUATE")) {
                if (nest > 0)
                    nest--;
            } else if (nest == 0 &&
                       peek_kw("WHEN")) {
                int match;
                int j;
                int jnest;
                kw("WHEN");
                if (kw("OTHER"))
                    match = !done;
                else if (is_true)
                    match = cob_eval_cond();
                else {
                    match = 0;
                    for (;;) {
                        int v2;
                        if (kw("THRU") ||
                            kw("THROUGH")) {
                            v2 = parse_expr();
                            if (sel <= v2)
                                match = 1;
                        } else {
                            v2 = parse_expr();
                            if (v2 == sel)
                                match = 1;
                            skip_ws();
                            if (peek_kw("THRU") ||
                                peek_kw("THROUGH")) {
                                int hi;
                                kw("THRU");
                                kw("THROUGH");
                                hi = parse_expr();
                                if (sel >= v2 &&
                                    sel <= hi)
                                    match = 1;
                            }
                        }
                        skip_ws();
                        if (kw("ALSO"))
                            continue;
                        break;
                    }
                }
                /* body runs to the next WHEN at
                   this level or END-EVALUATE */
                j = i + 1;
                jnest = 0;
                while (j < end_pc) {
                    char *p3;
                    p3 = cob_trim(ltext[j]);
                    ep = p3;
                    if (peek_kw("IF") ||
                        peek_kw("PERFORM") ||
                        peek_kw("EVALUATE"))
                        jnest++;
                    else if (peek_kw("END-IF") ||
                             peek_kw("END-PERFORM") ||
                             peek_kw("END-EVALUATE")) {
                        if (jnest == 0)
                            break;
                        jnest--;
                    } else if (jnest == 0 &&
                               peek_kw("WHEN"))
                        break;
                    j++;
                }
                if (match && !done) {
                    cob_exec_range(i + 1, j);
                    done = 1;
                }
                i = j;
                continue;
            }
            i++;
        }
        *pc = end_pc;
        return 1;
    }
    if (kw("COPY")) {
        char path[48];
        int n;
        read_copy_name(path, 48);
        n = copy_load(path);
        if (n < 0) {
            seterr("COPY file not found");
            return 1;
        }
        cob_exec_range(0, n);
        copy_restore();
        return 1;
    }
    if (kw("OPEN")) {
        int write;
        int append;
        write = 0;
        append = 0;
        if (kw("OUTPUT"))
            write = 1;
        else if (kw("EXTEND")) {
            write = 1;
            append = 1;
        } else
            kw("INPUT");
        read_name(name);
        {
            int fi;
            fi = find_file(name);
            if (fi < 0) {
                seterr("OPEN unknown file");
                return 1;
            }
            if (tf_open(fpath[fi], write,
                        append) < 0) {
                set_status(fi, "35");
                seterr("OPEN failed");
                return 1;
            }
            fopen_idx = fi;
            set_status(fi, "00");
        }
        return 1;
    }
    if (kw("CLOSE")) {
        read_name(name);
        if (tf_close() < 0)
            seterr("CLOSE failed");
        else
            set_status(find_file(name), "00");
        fopen_idx = -1;
        return 1;
    }
    if (kw("READ")) {
        int fi;
        int got;
        char line[STRLEN];
        char into[NAMELEN];
        char *atend;
        char *notatend;
        into[0] = 0;
        atend = 0;
        notatend = 0;
        read_name(name);
        fi = find_file(name);
        if (kw("INTO"))
            read_name(into);
        skip_ws();
        if (kw("AT")) {
            kw("END");
            atend = ep;
        } else if (kw("NOT")) {
            kw("AT");
            kw("END");
            notatend = ep;
        } else if (*pc + 1 < end) {
            /* AT END / NOT AT END may sit on
               the following line */
            char *nx;
            nx = cob_trim(ltext[*pc + 1]);
            ep = nx;
            if (kw("AT")) {
                kw("END");
                atend = ep;
                (*pc)++;
            } else if (kw("NOT")) {
                kw("AT");
                kw("END");
                notatend = ep;
                (*pc)++;
            }
        }
        got = tf_readline(line, STRLEN);
        if (got) {
            if (into[0])
                set_sval(into, line);
            else if (fi >= 0 && frec[fi][0])
                set_sval(frec[fi], line);
            set_status(fi, "00");
            if (notatend)
                cob_exec_stmt(notatend, pc, end);
        } else {
            set_status(fi, "10");
            if (atend)
                cob_exec_stmt(atend, pc, end);
        }
        return 1;
    }
    if (kw("WRITE") || kw("REWRITE")) {
        char from[NAMELEN];
        from[0] = 0;
        read_name(name);
        if (kw("FROM"))
            read_name(from);
        if (tf_write(get_sval(from[0] ? from
                                      : name)) < 0 ||
            tf_write("\r\n") < 0)
            seterr("WRITE failed");
        else
            set_status(fopen_idx, "00");
        return 1;
    }    return 0;
}
