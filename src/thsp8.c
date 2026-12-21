/* thsp8.c - Tiny HSP statement dispatch
 * (split from thsp3.c: CC relocation cap) */
#include "thsp.h"

extern int sys_rettype;

void exec_stmt(void)
{
    int pos;
    int line;
    char name[VARNAMELEN];
    skip_seps();
    lex_save(&pos, &line);
    lex_next();
    if (toktype == T_EOF || toktype == T_EOL)
        return;
    if (toktype == T_SYM && tokval == '*') {
        /* label definition */
        lex_next();
        return;
    }
    if (toktype == T_SYM && tokval == '{') {
        exec_block(framedepth + 1);
        return;
    }
    if (toktype == T_SYM && tokval == '#') {
        while (lex_peek_type() != T_EOL &&
               lex_peek_type() != T_EOF)
            lex_next();
        return;
    }
    if (toktype != T_ID) {
        seterr("statement expected");
        return;
    }
    s_copy(name, toktext, VARNAMELEN);
    /* control structures */
    if (s_eq(name, "if")) { stmt_if(); return; }
    if (s_eq(name, "repeat")) {
        stmt_repeat();
        return;
    }
    if (s_eq(name, "while")) {
        stmt_while();
        return;
    }
    if (s_eq(name, "do")) { stmt_do(); return; }
    if (s_eq(name, "switch")) {
        stmt_switch();
        return;
    }
    if (s_eq(name, "goto")) { do_goto(0); return; }
    if (s_eq(name, "gosub")) { do_goto(1); return; }
    if (s_eq(name, "on")) { stmt_on(); return; }
    if (s_eq(name, "return")) {
        if (!is_sep() && lex_peek_sym() != '}') {
            parse_expr();
            if (valtype[nval - 1] == 1) {
                val_pop_str(sys_refstr, VALSTRSZ);
                sys_stat = 0;
                sys_rettype = 1;
            } else {
                sys_stat = val_pop_int();
                sys_refstr[0] = 0;
                sys_rettype = 0;
            }
        }
        flow = FL_RETURN;
        flowdepth = framedepth - 1;
        return;
    }
    if (s_eq(name, "break")) {
        flow = FL_BREAK;
        flowdepth = framedepth - 1;
        return;
    }
    if (s_eq(name, "continue")) {
        flow = FL_CONTINUE;
        flowdepth = framedepth - 1;
        return;
    }
    if (s_eq(name, "swbreak")) {
        flow = FL_SWBREAK;
        flowdepth = framedepth;
        return;
    }
    if (s_eq(name, "end") || s_eq(name, "stop")) {
        if (s_eq(name, "end") && !is_sep() &&
            lex_peek_sym() != '}') {
            parse_expr();
            exitcode = val_pop_int();
        }
        flow = FL_END;
        return;
    }
    /* assignment / inc-dec / user command /
       built-in command: look ahead */
    {
        int savepos2;
        int saveline2;
        int sym;
        lex_save(&savepos2, &saveline2);
        sym = lex_peek_sym();
        if (sym == '=' || sym == SY_AADD ||
            sym == SY_ASUB || sym == SY_AMUL ||
            sym == SY_ADIV || sym == SY_AMOD ||
            sym == SY_INC || sym == SY_DEC ||
            sym == '.' || sym == '(') {
            /* could be assignment with index, or
               a defcfunc call statement, or a
               command with parenthesised args.
               Decide: user/builtin function call
               only when '(' and name is a
               function; '.' is always index. */
            if (sym == '(' &&
                (find_func(name) >= 0 ||
                 is_builtin_func(name))) {
                int fi;
                fi = find_func(name);
                if (fi >= 0) {
                    call_func(fi, 0);
                } else {
                    builtin_func(name);
                    nval--;
                }
                return;
            }
            if (sym == '(' &&
                exec_command_peek(name)) {
                /* command with paren args */
                exec_command(name);
                return;
            }
            /* assignment */
            {
                int vi;
                int idx;
                int op;
                vi = get_var(name);
                idx = 0;
                if (sym == '.' || sym == '(') {
                    /* reuse index parser through a
                       helper in thsp2 via expr?
                       parse here manually */
                    idx = parse_index_pub(vi);
                }
                lex_next();
                if (toktype != T_SYM) {
                    seterr("assignment expected");
                    return;
                }
                op = tokval;
                if (op == SY_INC || op == SY_DEC) {
                    int v;
                    v = var_get_int(vi, idx);
                    var_set_int(vi, idx,
                        v + (op == SY_INC ? 1 : -1));
                    return;
                }
                parse_expr();
                if (op == '=') {
                    if (valtype[nval - 1] == 1) {
                        char buf[VALSTRSZ];
                        val_pop_str(buf, VALSTRSZ);
                        var_set_str(vi, idx, buf);
                    } else {
                        var_set_int(vi, idx,
                                    val_pop_int());
                    }
                } else {
                    int rhs;
                    int cur;
                    rhs = val_pop_int();
                    cur = var_get_int(vi, idx);
                    if (op == SY_AADD) cur += rhs;
                    else if (op == SY_ASUB) cur -= rhs;
                    else if (op == SY_AMUL) cur *= rhs;
                    else if (op == SY_ADIV) {
                        if (rhs == 0)
                            seterr("divide by zero");
                        else cur = cur / rhs;
                    } else if (op == SY_AMOD) {
                        if (rhs == 0)
                            seterr("divide by zero");
                        else cur = cur % rhs;
                    }
                    var_set_int(vi, idx, cur);
                }
                return;
            }
        }
        lex_restore(savepos2, saveline2);
    }
    {
        int fi;
        fi = find_func(name);
        if (fi >= 0) {
            call_func(fi, 0);
            return;
        }
    }
    if (exec_command(name)) return;
    seterr("unknown command");
}
