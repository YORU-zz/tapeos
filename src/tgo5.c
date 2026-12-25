/* tgo5.c - Tiny Go primary expressions. */
#include "tgo.h"
void parse_primary(void);
/* package selector call: fmt.Println etc.
 * pkg name already consumed, '.' current. */
static int parse_pkg_call(char *pkg)
{
    char name[64];
    int i, argc;
    expect_sym(".");
    expect_id();
    for (i = 0; toktext[i]; i++) name[i] = toktext[i];
    name[i] = 0;
    next_tok();
    if (!is_sym("(")) {
        /* e.g. math.Pi: push 3 (int subset) */
        emit(OP_PUSH, 3);
        return 1;
    }
    parse_call_args(&argc);
    if (s_eq(pkg, "fmt")) {
        if (s_eq(name, "Println")) emit(OP_PRINTLN, argc);
        else if (s_eq(name, "Print")) emit(OP_PRINT, argc);
        else if (s_eq(name, "Printf")) emit(OP_PRINTF, argc);
        else if (s_eq(name, "Sprintf")) emit(OP_PKG, argc * 256 + 20);
        else { seterr("unknown fmt func"); emit(OP_PUSHNIL, 0); }
    } else if (s_eq(pkg, "runtime")) {
        emit(OP_GOSCHED, 0);
        emit(OP_PUSHNIL, 0);
    } else if (s_eq(pkg, "time")) {
        emit(OP_GOSCHED, 0); /* Sleep: cooperative yield */
        emit(OP_PUSHNIL, 0);
    } else if (s_eq(pkg, "os")) {
        if (s_eq(name, "Exit")) emit(OP_EXIT, argc);
        else { seterr("unknown os func"); emit(OP_PUSHNIL, 0); }
    } else if (s_eq(pkg, "strings")) {
        int c;
        c = 0;
        if (s_eq(name, "Contains")) c = 1;
        else if (s_eq(name, "HasPrefix")) c = 2;
        else if (s_eq(name, "HasSuffix")) c = 3;
        else if (s_eq(name, "ToUpper")) c = 4;
        else if (s_eq(name, "ToLower")) c = 5;
        else if (s_eq(name, "Repeat")) c = 6;
        else if (s_eq(name, "Index")) c = 7;
        else if (s_eq(name, "Join")) c = 8;
        else if (s_eq(name, "Split")) c = 9;
        else if (s_eq(name, "TrimSpace")) c = 10;
        else if (s_eq(name, "ReplaceAll")) c = 11;
        if (c) emit(OP_PKG, argc * 256 + c);
        else { seterr("unknown strings func"); emit(OP_PUSHNIL, 0); }
    } else if (s_eq(pkg, "strconv")) {
        if (s_eq(name, "Itoa")) emit(OP_PKG, argc * 256 + 12);
        else if (s_eq(name, "Atoi")) emit(OP_PKG, argc * 256 + 13);
        else { seterr("unknown strconv func"); emit(OP_PUSHNIL, 0); }
    } else if (s_eq(pkg, "math")) {
        if (s_eq(name, "Sqrt")) emit(OP_PKG, argc * 256 + 14);
        else if (s_eq(name, "Abs")) emit(OP_PKG, argc * 256 + 15);
        else if (s_eq(name, "Max")) emit(OP_PKG, argc * 256 + 16);
        else if (s_eq(name, "Min")) emit(OP_PKG, argc * 256 + 17);
        else if (s_eq(name, "Pow")) emit(OP_PKG, argc * 256 + 18);
        else { seterr("unknown math func"); emit(OP_PUSHNIL, 0); }
    } else if (s_eq(pkg, "sort")) {
        if (s_eq(name, "Ints")) emit(OP_PKG, argc * 256 + 19);
        else { seterr("unknown sort func"); emit(OP_PUSHNIL, 0); }
    } else {
        seterr("unknown package");
        emit(OP_PUSHNIL, 0);
    }
    return 1;
}
static int is_pkg(char *s)
{
    return s_eq(s, "fmt") || s_eq(s, "runtime") ||
        s_eq(s, "time") || s_eq(s, "os") ||
        s_eq(s, "strings") || s_eq(s, "strconv") ||
        s_eq(s, "math") || s_eq(s, "sort");
}

/* builtin call; name consumed, '(' current.
 * Returns 1 if handled. */
static int parse_builtin(char *name)
{
    int argc;
    if (s_eq(name, "len")) {
        parse_call_args(&argc); emit(OP_LEN, 0); return 1;
    }
    if (s_eq(name, "cap")) {
        parse_call_args(&argc); emit(OP_CAP, 0); return 1;
    }
    if (s_eq(name, "append")) {
        parse_call_args(&argc);
        emit(OP_APPEND, argc); return 1;
    }
    if (s_eq(name, "close")) {
        parse_call_args(&argc); emit(OP_CLOSE, 0);
        emit(OP_PUSHNIL, 0); return 1;
    }
    if (s_eq(name, "print")) {
        parse_call_args(&argc); emit(OP_PRINT, argc);
        emit(OP_PUSHNIL, 0); return 1;
    }
    if (s_eq(name, "println")) {
        parse_call_args(&argc); emit(OP_PRINTLN, argc);
        emit(OP_PUSHNIL, 0); return 1;
    }
    if (s_eq(name, "panic")) {
        parse_call_args(&argc); emit(OP_PANIC, argc);
        emit(OP_PUSHNIL, 0); return 1;
    }
    if (s_eq(name, "make")) {
        expect_sym("(");
        if (is_id("chan")) {
            next_tok();
            parse_type_zero();
            if (accept_sym(",")) parse_expr();
            else emit(OP_PUSH, 0);
            expect_sym(")");
            emit(OP_MKCHAN, 0);
            return 1;
        }
        if (is_sym("[")) {
            parse_type_zero();
            if (accept_sym(",")) {
                parse_expr(); /* len */
                if (accept_sym(",")) parse_expr(); /* cap */
                else emit(OP_PUSH, 0);
            } else {
                emit(OP_PUSH, 0); emit(OP_PUSH, 0);
            }
            expect_sym(")");
            emit(OP_MKSLICEN, 0);
            return 1;
        }
        seterr("make: only chan/slice");
        parse_type_zero();
        expect_sym(")");
        emit(OP_PUSHNIL, 0);
        return 1;
    }
    if (s_eq(name, "new")) {
        expect_sym("(");
        parse_type_zero();
        expect_sym(")");
        emit(OP_PUSH, 0);
        return 1;
    }
    if (s_eq(name, "copy")) {
        parse_call_args(&argc);
        emit(OP_PKG, argc * 256 + 21);
        return 1;
    }
    if (s_eq(name, "delete")) {
        seterr("maps not supported");
        parse_call_args(&argc);
        emit(OP_PUSHNIL, 0);
        return 1;
    }
    return 0;
}

void parse_primary(void)
{
    char name[64];
    int i;
    if (tok == T_NUM) {
        emit(OP_PUSH, toknum);
        next_tok();
        return;
    }
    if (tok == T_STR) {
        emit(OP_PUSHS, toknum);
        next_tok();
        return;
    }
    if (accept_sym("(")) {
        parse_expr();
        expect_sym(")");
        return;
    }
    if (is_sym("[")) {
        /* slice/array literal []T{...} */
        int n;
        parse_type_zero();
        expect_sym("{");
        n = 0;
        if (!is_sym("}")) {
            for (;;) {
                parse_expr();
                n++;
                if (!accept_sym(",")) break;
                if (is_sym("}")) break;
            }
        }
        expect_sym("}");
        emit(OP_MKSLICE, n);
        return;
    }
    if (is_id("func")) {
        parse_func_literal();
        return;
    }
    if (tok == T_ID) {
        for (i = 0; toktext[i]; i++) name[i] = toktext[i];
        name[i] = 0;
        next_tok();
        if (s_eq(name, "true")) { emit(OP_PUSHB, 1); return; }
        if (s_eq(name, "false")) { emit(OP_PUSHB, 0); return; }
        if (s_eq(name, "nil")) { emit(OP_PUSHNIL, 0); return; }
        if (s_eq(name, "iota")) { emit(OP_PUSH, iota_val); return; }
        if (is_sym(".") && is_pkg(name) &&
            find_local(name) < 0) {
            parse_pkg_call(name);
            return;
        }
        if (is_sym("(") && find_local(name) < 0) {
            if (parse_builtin(name)) return;
            /* named func call */
            {
                int argc, fi;
                fi = find_func(name);
                parse_call_args(&argc);
                emit(OP_CALL, fi * 16 + argc);
                return;
            }
        }
        /* ident before '{' is a block brace
         * (if/for/switch/range), not a composite
         * literal; structs are unsupported and
         * will fail as syntax elsewhere. */
        i = find_local(name);
        if (i >= 0) { emit(OP_LOADL, i); return; }
        /* global (created on use; undefined globals
         * read as nil, documented leniency) */
        emit(OP_LOADG, find_glob(name));
        return;
    }
    errline = tokline;
    seterr("expression expected");
    if (tok != T_EOF) next_tok();
    emit(OP_PUSH, 0);
}

