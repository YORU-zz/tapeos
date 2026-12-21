/* thsp6.c - Tiny HSP built-in commands */
#include "thsp.h"

static char *command_names[] = {
    "mes", "print", "logmes", "dialog", "input",
    "cls", "color", "pos", "title", "font",
    "screen", "buffer", "gsel", "redraw", "boxf",
    "line", "pset", "circle", "wait", "await",
    "dim", "sdim", "notesel", "noteadd",
    "notedel", "noteget", "exist", "bload",
    "poke", "wpoke", "randomize", "assert",
    "getkey", "stick", "objsize", "button",
    "chkbox", "combox", "listbox", "mesbox"
};
#define NCOMMAND 40
int exec_command_peek(char *name)
{
    int i;
    for (i = 0; i < NCOMMAND; i++)
        if (s_eq(command_names[i], name)) return 1;
    return 0;
}
static void discard_args(void)
{
    int n;
    int i;
    n = parse_args(NULL, NULL, 0);
    for (i = 0; i < n; i++) nval--;
}
static int arg_int(void)
{
    parse_expr();
    return val_pop_int();
}
static void arg_str(char *buf, int cap)
{
    parse_expr();
    val_pop_str(buf, cap);
}
static int parse_var_ref(int *idx)
{
    int vi;
    lex_next();
    if (toktype != T_ID) {
        seterr("variable expected");
        *idx = 0;
        return get_var("stat");
    }
    vi = get_var(toktext);
    *idx = parse_index_pub(vi);
    return vi;
}
int exec_command(char *name)
{
    char buf[VALSTRSZ];
    int a;
    int b;
    int vi;
    int idx;
    if (!exec_command_peek(name)) return 0;
    if (s_eq(name, "mes") || s_eq(name, "print") ||
        s_eq(name, "logmes") ||
        s_eq(name, "dialog")) {
        if (is_sep() || lex_peek_sym() == '}') {
            out_s("\r\n");
            return 1;
        }
        for (;;) {
            while (pendx > curx) out_s(" ");
            pendx = 0;
            parse_expr();
            val_pop_str(buf, VALSTRSZ);
            out_s(buf);
            if (lex_peek_sym() == ',') {
                lex_next();
                out_s(" ");
                continue;
            }
            break;
        }
        out_s("\r\n");
        return 1;
    }
    if (s_eq(name, "input")) {
        vi = parse_var_ref(&idx);
        if (lex_peek_sym() == ',') {
            lex_next();
            arg_int();
        }
        a = __cc_getlin(linebuf, 150);
        if (a < 0) linebuf[0] = 0;
        var_set_str(vi, idx, linebuf);
        return 1;
    }
    if (s_eq(name, "cls")) {
        if (!is_sep() && lex_peek_sym() != '}')
            discard_args();
        for (a = 0; a < 24; a++) out_s("\r\n");
        curx = 0;
        cury = 0;
        pendx = 0;
        return 1;
    }
    if (s_eq(name, "pos")) {
        a = arg_int();
        b = 0;
        if (lex_peek_sym() == ',') {
            lex_next();
            b = arg_int();
        }
        while (cury < b) out_s("\r\n");
        pendx = a;
        return 1;
    }
    if (s_eq(name, "wait")) {
        a = 100;
        if (!is_sep() && lex_peek_sym() != '}')
            a = arg_int();
        delay_ms(a * 10);
        return 1;
    }
    if (s_eq(name, "await")) {
        a = 0;
        if (!is_sep() && lex_peek_sym() != '}')
            a = arg_int();
        delay_ms(a);
        return 1;
    }
    if (s_eq(name, "dim") || s_eq(name, "sdim")) {
        int d1;
        int d2;
        lex_next();
        if (toktype != T_ID) {
            seterr("variable expected");
            return 1;
        }
        vi = get_var(toktext);
        d1 = 16;
        d2 = 1;
        if (lex_peek_sym() == ',') {
            lex_next();
            d1 = arg_int();
            if (s_eq(name, "sdim")) {
                /* first arg is byte size; the
                   slot size is fixed (64) */
                d1 = 1;
                if (lex_peek_sym() == ',') {
                    lex_next();
                    d1 = arg_int();
                }
            }
            if (lex_peek_sym() == ',') {
                lex_next();
                d2 = arg_int();
            }
        }
        var_alloc(vi, s_eq(name, "sdim") ? 1 : 0,
                  d1, d2);
        return 1;
    }
    if (s_eq(name, "notesel")) {
        lex_next();
        if (toktype == T_ID)
            notevar = get_var(toktext);
        else
            seterr("variable expected");
        return 1;
    }
    if (s_eq(name, "noteadd")) {
        arg_str(buf, VALSTRSZ);
        a = -1;
        if (lex_peek_sym() == ',') {
            lex_next();
            a = arg_int();
        }
        note_add(buf, a);
        return 1;
    }
    if (s_eq(name, "notedel")) {
        a = arg_int();
        note_del(a);
        return 1;
    }
    if (s_eq(name, "noteget")) {
        vi = parse_var_ref(&idx);
        a = 0;
        if (lex_peek_sym() == ',') {
            lex_next();
            a = arg_int();
        }
        note_get(buf, VALSTRSZ, a);
        var_set_str(vi, idx, buf);
        return 1;
    }
    if (s_eq(name, "exist")) {
        arg_str(buf, VALSTRSZ);
        a = load_file(buf, scratch, SCRSZ);
        sys_stat = a;
        sys_strsize = a < 0 ? 0 : a;
        return 1;
    }
    if (s_eq(name, "bload")) {
        char file[VALSTRSZ];
        arg_str(file, VALSTRSZ);
        if (lex_peek_sym() == ',') lex_next();
        vi = parse_var_ref(&idx);
        a = load_file(file, scratch, SCRSZ);
        sys_stat = a;
        sys_strsize = a < 0 ? 0 : a;
        if (a >= 0) var_set_str(vi, idx, scratch);
        return 1;
    }
    if (s_eq(name, "poke") || s_eq(name, "wpoke")) {
        a = arg_int();
        b = 0;
        if (lex_peek_sym() == ',') {
            lex_next();
            b = arg_int();
        }
        if (s_eq(name, "poke"))
            __cc_poke(a, b & 255);
        else
            __cc_poke16(a, b);
        return 1;
    }
    if (s_eq(name, "randomize")) {
        if (!is_sep() && lex_peek_sym() != '}')
            rndseed = arg_int();
        else
            rndseed = 12345;
        if (rndseed == 0) rndseed = 1;
        return 1;
    }
    if (s_eq(name, "assert")) {
        a = arg_int();
        if (!a) seterr("assertion failed");
        return 1;
    }
    if (s_eq(name, "getkey")) {
        vi = parse_var_ref(&idx);
        b = 0;
        if (lex_peek_sym() == ',') {
            lex_next();
            b = arg_int();
        }
        a = __cc_keyin();
        var_set_int(vi, idx, a == b ? 1 : 0);
        return 1;
    }
    if (s_eq(name, "stick")) {
        vi = parse_var_ref(&idx);
        if (lex_peek_sym() == ',') {
            lex_next();
            arg_int();
        }
        a = __cc_keyin();
        var_set_int(vi, idx, a);
        return 1;
    }
    /* Accepted no-ops on the text console:
       color/title/font/screen/buffer/gsel/
       redraw/boxf/line/pset/circle and the GUI
       object commands.  Arguments are parsed
       and discarded; see lang-tinyhsp.md. */
    if (!is_sep() && lex_peek_sym() != '}')
        discard_args();
    return 1;
}
