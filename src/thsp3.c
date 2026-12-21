/* thsp3.c - Tiny HSP statements and commands */
#include "thsp.h"

extern int sys_rettype;
extern int funcbase;

/* Skip tokens until a keyword in {kw1,kw2}
 * at nesting depth 0; consumes it and returns
 * 1 for kw1, 2 for kw2, 0 for EOF/brace end.
 * Nesting: repeat/while/do/switch and braces. */
int skip_to_end(char *kw1, char *kw2)
{
    int depth;
    depth = 0;
    for (;;) {
        lex_next();
        if (toktype == T_EOF) return 0;
        if (toktype == T_SYM && tokval == '{') {
            depth++;
            continue;
        }
        if (toktype == T_SYM && tokval == '}') {
            if (depth > 0) depth--;
            continue;
        }
        if (toktype != T_ID) continue;
        if (s_eq(toktext, "repeat") ||
            s_eq(toktext, "while") ||
            s_eq(toktext, "do") ||
            s_eq(toktext, "switch")) {
            depth++;
            continue;
        }
        if (s_eq(toktext, "loop") ||
            s_eq(toktext, "wend") ||
            s_eq(toktext, "until") ||
            s_eq(toktext, "swend")) {
            if (depth == 0) {
                if (kw1 && s_eq(toktext, kw1)) return 1;
                if (kw2 && s_eq(toktext, kw2)) return 2;
                return 0;
            }
            depth--;
            continue;
        }
        if (depth == 0) {
            if (kw1 && s_eq(toktext, kw1)) return 1;
            if (kw2 && s_eq(toktext, kw2)) return 2;
        }
    }
}
void skip_block_brace(void)
{
    /* current position is just after '{' */
    int depth;
    depth = 1;
    while (depth > 0) {
        lex_next();
        if (toktype == T_EOF) return;
        if (toktype == T_SYM && tokval == '{') depth++;
        else if (toktype == T_SYM && tokval == '}')
            depth--;
    }
}
void skip_one_stmt(void)
{
    int pos;
    int line;
    char name[VARNAMELEN];
    skip_seps();
    lex_save(&pos, &line);
    lex_next();
    if (toktype == T_EOF) return;
    if (toktype == T_SYM && tokval == '{') {
        skip_block_brace();
        return;
    }
    if (toktype == T_ID) {
        s_copy(name, toktext, VARNAMELEN);
        if (s_eq(name, "repeat")) {
            skip_to_end("loop", NULL);
            return;
        }
        if (s_eq(name, "while")) {
            skip_to_end("wend", NULL);
            return;
        }
        if (s_eq(name, "do")) {
            skip_to_end("until", NULL);
            /* skip until condition */
            while (!is_sep() &&
                   lex_peek_type() != T_EOF &&
                   lex_peek_sym() != '}')
                lex_next();
            return;
        }
        if (s_eq(name, "switch")) {
            skip_to_end("swend", NULL);
            return;
        }
        if (s_eq(name, "if")) {
            /* skip condition then one statement
               or braced block, plus else part */
            int paren;
            paren = 0;
            for (;;) {
                int t;
                t = lex_peek_type();
                if (t == T_EOF || t == T_EOL) break;
                if (lex_peek_sym() == '{' &&
                    paren == 0) break;
                if (lex_peek_sym() == ':' &&
                    paren == 0) break;
                lex_next();
                if (toktype == T_SYM &&
                    tokval == '(') paren++;
                if (toktype == T_SYM &&
                    tokval == ')') paren--;
            }
            skip_one_stmt();
            skip_seps();
            lex_save(&pos, &line);
            lex_next();
            if (toktype == T_ID &&
                s_eq(toktext, "else")) {
                if (lex_peek_sym() == '{') {
                    lex_next();
                    skip_block_brace();
                } else {
                    skip_one_stmt();
                }
            } else {
                lex_restore(pos, line);
            }
            return;
        }
    }
    /* plain statement: to separator */
    {
        int paren;
        paren = 0;
        for (;;) {
            int t;
            t = lex_peek_type();
            if (t == T_EOF || t == T_EOL) break;
            if (paren == 0 &&
                (lex_peek_sym() == ':' ||
                 lex_peek_sym() == '}'))
                break;
            lex_next();
            if (toktype == T_SYM && tokval == '(')
                paren++;
            if (toktype == T_SYM && tokval == ')')
                paren--;
        }
    }
}

/* Execute statements until EOF, '}', a #global
 * directive, or a flow code aimed at or above
 * this depth.  End keywords (loop/wend/until/
 * swend/case/default) are returned through
 * the global endkw when met at this level. */
char endkw[VARNAMELEN];
void exec_block(int depth)
{
    int savedepth;
    savedepth = framedepth;
    framedepth = depth;
    endkw[0] = 0;
    for (;;) {
        int pos;
        int line;
        if (err) break;
        if (flow != FL_NORMAL) {
            if (flow == FL_GOTO &&
                depth <= flowdepth) {
                flow = FL_NORMAL;
                continue;
            }
            if (flow == FL_GOTO) break;
            if (flow == FL_END) break;
            if (flow == FL_RETURN &&
                flowdepth < depth)
                break;
            if ((flow == FL_BREAK ||
                 flow == FL_CONTINUE ||
                 flow == FL_SWBREAK) &&
                flowdepth < depth)
                break;
            /* flow aimed at this level is
               consumed by the handler that
               called exec_block */
            break;
        }
        skip_seps();
        lex_save(&pos, &line);
        lex_next();
        if (toktype == T_EOF) break;
        if (toktype == T_SYM && tokval == '}') break;
        if (toktype == T_SYM && tokval == '#') {
            /* directive line: #global ends a
               function body; others were handled
               in prescan and are skipped */
            lex_next();
            if (toktype == T_ID &&
                s_eq(toktext, "global")) {
                while (lex_peek_type() != T_EOL &&
                       lex_peek_type() != T_EOF)
                    lex_next();
                break;
            }
            if (toktype == T_ID &&
                (s_eq(toktext, "deffunc") ||
                 s_eq(toktext, "defcfunc"))) {
                /* skip function body to #global */
                int stmtstart;
                stmtstart = 0;
                for (;;) {
                    lex_next();
                    if (toktype == T_EOF) break;
                    if (toktype == T_EOL) {
                        stmtstart = 1;
                        continue;
                    }
                    if (stmtstart &&
                        toktype == T_SYM &&
                        tokval == '#') {
                        lex_next();
                        if (toktype == T_ID &&
                            s_eq(toktext,
                                 "global")) {
                            while (lex_peek_type()
                                       != T_EOL &&
                                   lex_peek_type()
                                       != T_EOF)
                                lex_next();
                            break;
                        }
                    }
                    stmtstart = 0;
                }
                continue;
            }
            while (lex_peek_type() != T_EOL &&
                   lex_peek_type() != T_EOF)
                lex_next();
            continue;
        }
        if (toktype == T_ID &&
            (s_eq(toktext, "loop") ||
             s_eq(toktext, "wend") ||
             s_eq(toktext, "until") ||
             s_eq(toktext, "swend") ||
             s_eq(toktext, "case") ||
             s_eq(toktext, "default") ||
             s_eq(toktext, "else"))) {
            s_copy(endkw, toktext, VARNAMELEN);
            break;
        }
        lex_restore(pos, line);
        exec_stmt();
    }
    framedepth = savedepth;
}

static void set_cnt(int v)
{
    int vi;
    vi = get_var("cnt");
    var_set_int(vi, 0, v);
}
static int get_cnt(void)
{
    int vi;
    vi = find_var("cnt");
    if (vi < 0) return 0;
    return var_get_int(vi, 0);
}

void stmt_if(void)
{
    int cond;
    parse_expr();
    cond = val_pop_int();
    if (lex_peek_sym() == ':') lex_next();
    if (lex_peek_sym() == '{') {
        lex_next();
        if (cond) {
            exec_block(framedepth + 1);
            /* optional else: skip it */
            {
                int pos;
                int line;
                skip_seps();
                lex_save(&pos, &line);
                lex_next();
                if (toktype == T_ID &&
                    s_eq(toktext, "else")) {
                    if (lex_peek_sym() == ':')
                        lex_next();
                    if (lex_peek_sym() == '{') {
                        lex_next();
                        skip_block_brace();
                    } else {
                        skip_one_stmt();
                    }
                } else {
                    lex_restore(pos, line);
                }
            }
        } else {
            skip_block_brace();
            {
                int pos;
                int line;
                skip_seps();
                lex_save(&pos, &line);
                lex_next();
                if (toktype == T_ID &&
                    s_eq(toktext, "else")) {
                    if (lex_peek_sym() == ':')
                        lex_next();
                    if (lex_peek_sym() == '{') {
                        lex_next();
                        exec_block(framedepth + 1);
                    } else {
                        exec_stmt();
                    }
                } else {
                    lex_restore(pos, line);
                }
            }
        }
        return;
    }
    /* single statement form */
    if (cond) {
        exec_stmt();
        {
            int pos;
            int line;
            /* else on the same logical line:
               only when directly following */
            lex_save(&pos, &line);
            if (lex_peek_sym() == ':') lex_next();
            lex_next();
            if (toktype == T_ID &&
                s_eq(toktext, "else")) {
                if (lex_peek_sym() == ':') lex_next();
                skip_one_stmt();
            } else {
                lex_restore(pos, line);
            }
        }
    } else {
        skip_one_stmt();
        {
            int pos;
            int line;
            lex_save(&pos, &line);
            if (lex_peek_sym() == ':') lex_next();
            lex_next();
            if (toktype == T_ID &&
                s_eq(toktext, "else")) {
                if (lex_peek_sym() == ':') lex_next();
                exec_stmt();
            } else {
                lex_restore(pos, line);
            }
        }
    }
}
void stmt_repeat(void)
{
    int count;
    int start;
    int bodypos;
    int bodyline;
    int i;
    int savecnt;
    count = -1;
    start = 0;
    if (!is_sep() && lex_peek_sym() != '{') {
        parse_expr();
        count = val_pop_int();
        if (lex_peek_sym() == ',') {
            lex_next();
            parse_expr();
            start = val_pop_int();
        }
    }
    if (lex_peek_sym() == '{') lex_next();
    lex_save(&bodypos, &bodyline);
    savecnt = get_cnt();
    i = start;
    for (;;) {
        if (count >= 0 && i >= start + count) {
            lex_restore(bodypos, bodyline);
            skip_to_end("loop", NULL);
            break;
        }
        set_cnt(i);
        lex_restore(bodypos, bodyline);
        flow = FL_NORMAL;
        exec_block(framedepth + 1);
        if (err) break;
        if (flow == FL_BREAK) {
            flow = FL_NORMAL;
            /* pos is after break; skip rest */
            skip_to_end("loop", NULL);
            break;
        }
        if (flow == FL_CONTINUE) {
            flow = FL_NORMAL;
            skip_to_end("loop", NULL);
            i++;
            continue;
        }
        if (flow != FL_NORMAL) break;
        if (!s_eq(endkw, "loop")) {
            seterr("repeat without loop");
            break;
        }
        i++;
    }
    set_cnt(savecnt);
}
void stmt_while(void)
{
    int condpos;
    int condline;
    int cond;
    lex_save(&condpos, &condline);
    for (;;) {
        lex_restore(condpos, condline);
        parse_expr();
        cond = val_pop_int();
        if (lex_peek_sym() == '{') lex_next();
        if (!cond) {
            skip_to_end("wend", NULL);
            break;
        }
        flow = FL_NORMAL;
        exec_block(framedepth + 1);
        if (err) break;
        if (flow == FL_BREAK) {
            flow = FL_NORMAL;
            skip_to_end("wend", NULL);
            break;
        }
        if (flow == FL_CONTINUE) {
            flow = FL_NORMAL;
            skip_to_end("wend", NULL);
            continue;
        }
        if (flow != FL_NORMAL) break;
        if (!s_eq(endkw, "wend")) {
            seterr("while without wend");
            break;
        }
    }
}
void stmt_do(void)
{
    int bodypos;
    int bodyline;
    int cond;
    if (lex_peek_sym() == '{') lex_next();
    lex_save(&bodypos, &bodyline);
    for (;;) {
        lex_restore(bodypos, bodyline);
        flow = FL_NORMAL;
        exec_block(framedepth + 1);
        if (err) break;
        if (flow == FL_BREAK) {
            flow = FL_NORMAL;
            skip_to_end("until", NULL);
            while (!is_sep() &&
                   lex_peek_type() != T_EOF)
                lex_next();
            break;
        }
        if (flow == FL_CONTINUE) {
            flow = FL_NORMAL;
            skip_to_end("until", NULL);
            parse_expr();
            cond = val_pop_int();
            if (cond) break;
            continue;
        }
        if (flow != FL_NORMAL) break;
        if (!s_eq(endkw, "until")) {
            seterr("do without until");
            break;
        }
        parse_expr();
        cond = val_pop_int();
        if (cond) break;
    }
}
void stmt_switch(void)
{
    int val;
    int matched;
    int executing;
    parse_expr();
    val = val_pop_int();
    matched = 0;
    executing = 0;
    for (;;) {
        int pos;
        int line;
        if (err || flow == FL_END ||
            flow == FL_GOTO || flow == FL_RETURN)
            break;
        skip_seps();
        lex_save(&pos, &line);
        lex_next();
        if (toktype == T_EOF) break;
        if (toktype == T_ID &&
            s_eq(toktext, "swend")) break;
        if (toktype == T_ID &&
            s_eq(toktext, "case")) {
            int cv;
            parse_expr();
            cv = val_pop_int();
            if (!matched && cv == val) {
                matched = 1;
                executing = 1;
            } else if (matched) {
                executing = 1;
            } else {
                executing = 0;
            }
            continue;
        }
        if (toktype == T_ID &&
            s_eq(toktext, "default")) {
            executing = 1;
            matched = 1;
            continue;
        }
        lex_restore(pos, line);
        if (executing) {
            exec_stmt();
            if (flow == FL_SWBREAK) {
                flow = FL_NORMAL;
                skip_to_end("swend", NULL);
                break;
            }
            if (flow != FL_NORMAL) break;
        } else {
            skip_one_stmt();
        }
    }
}
void do_goto(int isgosub)
{
    char name[VARNAMELEN];
    int li;
    lex_next();
    if (toktype == T_SYM && tokval == '*')
        lex_next();
    if (toktype == T_ID) {
        s_copy(name, toktext, VARNAMELEN);
    } else {
        seterr("label expected");
        return;
    }
    li = find_label(name);
    if (li < 0) {
        seterr("unknown label");
        return;
    }
    if (isgosub) {
        int savepos;
        int saveline;
        if (ngosub >= 16) {
            seterr("gosub depth");
            return;
        }
        ngosub++;
        lex_save(&savepos, &saveline);
        lexpos = labpos[li];
        flow = FL_NORMAL;
        exec_block(framedepth + 1);
        ngosub--;
        if (flow == FL_RETURN) flow = FL_NORMAL;
        if (flow == FL_NORMAL)
            lex_restore(savepos, saveline);
    } else {
        lexpos = labpos[li];
        flow = FL_GOTO;
        flowdepth = funcbase;
    }
}
void stmt_on(void)
{
    int idx;
    int isgosub;
    int i;
    char names[16][VARNAMELEN];
    int n;
    parse_expr();
    idx = val_pop_int();
    lex_next();
    isgosub = 0;
    if (toktype == T_ID && s_eq(toktext, "gosub"))
        isgosub = 1;
    else if (!(toktype == T_ID &&
               s_eq(toktext, "goto"))) {
        seterr("on goto/gosub expected");
        return;
    }
    n = 0;
    for (;;) {
        lex_next();
        if (toktype == T_SYM && tokval == '*')
            lex_next();
        if (toktype == T_ID && n < 16) {
            s_copy(names[n], toktext, VARNAMELEN);
            n++;
        }
        if (lex_peek_sym() == ',') {
            lex_next();
            continue;
        }
        break;
    }
    if (idx < 0 || idx >= n) return;
    {
        int li;
        li = find_label(names[idx]);
        if (li < 0) {
            seterr("unknown label");
            return;
        }
        if (isgosub) {
            int savepos;
            int saveline;
            if (ngosub >= 16) {
                seterr("gosub depth");
                return;
            }
            ngosub++;
            lex_save(&savepos, &saveline);
            lexpos = labpos[li];
            flow = FL_NORMAL;
            exec_block(framedepth + 1);
            ngosub--;
            if (flow == FL_RETURN)
                flow = FL_NORMAL;
            if (flow == FL_NORMAL)
                lex_restore(savepos, saveline);
        } else {
            lexpos = labpos[li];
            flow = FL_GOTO;
            flowdepth = funcbase;
        }
    }
    (void)i;
}

