/* lint.c - LINT: static checker for C sources
 * (see docs/programs/lint.md).  Written in C for
 * CC, in the m4 line of language tools.
 *
 * Checks (token level, no full parse):
 *   E-COMMENT  unterminated comment
 *   E-STRING   unterminated string / char literal
 *   E-BRACKET  unbalanced or mismatched () {} []
 *   E-DUPDEF   duplicate function definition
 *   W-NESTCOM  comment start inside a comment
 *   W-CONDASSIGN  assignment in an if/while condition
 *   W-UNSAFE   gets/strcpy/strcat/sprintf call
 *   W-NORETURN non-void function without a return
 *   W-IMPLICIT function defined with no return type
 *   W-OLDSTYLE K&R parameter declarations
 *   W-UNDECL   call to an undeclared function
 *   W-UNUSED   function defined but never called
 *   W-LONGLINE line over 127 chars (GETLIN limit)
 *   W-NONEWL   no newline at end of file
 *
 * Usage (82 argument convention; argument form
 * runs to completion, no interactive input):
 *   LINT [-V] FILE...
 *   LINT -            (stdin, line-cooked)
 * Diagnostics are the data: FILE:LINE: CODE msg
 * on stdout, nothing else.  Exit 0 clean, 1 any
 * diagnostic, 2 usage or unreadable file. */
#include "lint.h"




struct Func funcs[MAXFUNC];
int nfunc;
struct Frame frames[MAXFRAME];
int nframe;
char brk_ch[MAXBRACK];
int brk_line[MAXBRACK];
int nbrk;
char *fname;
int ndiag;
int curfunc;     /* index or -1 */
int curdepth;    /* brace depth of body */
int bracedepth;
struct Frame await;
int have_await;

char *keywords[] = {
    "if", "while", "for", "switch", "return",
    "sizeof", "do", "else", "case", "default",
    "break", "continue", "goto", "typedef",
    "struct", "union", "enum", "static", "extern",
    "const", "volatile", "register", "auto",
    "void", "char", "short", "int", "long",
    "float", "double", "signed", "unsigned", 0
};

/* library names a call may use undeclared: the
 * clib surface a TapeOS C program normally sees */
char *known[] = {
    "printf", "fprintf", "sprintf", "snprintf",
    "vprintf", "vfprintf", "vsprintf", "puts",
    "putchar", "getchar", "fgets", "fputs",
    "fgetc", "fputc", "fopen", "fclose", "fread",
    "fwrite", "fseek", "ftell", "rewind", "remove",
    "rename", "perror", "malloc", "calloc",
    "realloc", "free", "exit", "abort", "atoi",
    "atol", "atof", "abs", "labs", "rand", "srand",
    "strlen", "strcpy", "strncpy", "strcat",
    "strncat", "strcmp", "strncmp", "strchr",
    "strrchr", "strstr", "strtok", "memcpy",
    "memmove", "memset", "memcmp", "memchr",
    "isalpha", "isdigit", "isspace", "isupper",
    "islower", "toupper", "tolower", "gets",
    "setjmp", "longjmp", "signal", "raise",
    "sscanf", "scanf", "fscanf",
    "time", "clock", "sin", "cos", "tan", "sqrt",
    "exp", "log", "pow", "fabs", "floor", "ceil",
    "main", 0
};

int in_list(char **list, char *name)
{
    int i;
    for (i = 0; list[i] != 0; i++)
        if (strcmp(list[i], name) == 0)
            return 1;
    return 0;
}

void diag(int line, char *code, char *msg,
                 char *name)
{
    tio_printf("%s:%d: %s %s", fname, line, code, msg);
    if (name != 0 && name[0] != 0)
        tio_printf(" %s", name);
    tio_printf("\r\n");
    ndiag++;
}

struct Func *func_get(char *name)
{
    int i;
    for (i = 0; i < nfunc; i++)
        if (strcmp(funcs[i].name, name) == 0)
            return &funcs[i];
    if (nfunc >= MAXFUNC)
        return 0;
    i = nfunc++;
    strncpy(funcs[i].name, name, 15);
    funcs[i].name[15] = 0;
    funcs[i].file[0] = 0;
    funcs[i].defline = 0;
    funcs[i].callline = 0;
    funcs[i].defined = 0;
    funcs[i].declared = 0;
    funcs[i].called = 0;
    funcs[i].isvoid = 0;
    funcs[i].hasret = 0;
    return &funcs[i];
}

int is_name1(int c)
{
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') || c == '_';
}

int is_name(int c)
{
    return is_name1(c) || (c >= '0' && c <= '9');
}

/* resolve the awaited name(...) by the token that
 * follows its closing paren: kind is '{', ';' or
 * 0 for anything else */
void resolve_await(int kind)
{
    struct Func *f;
    if (!have_await)
        return;
    have_await = 0;
    if (await.name[0] == 0)
        return;
    f = func_get(await.name);
    if (f == 0)
        return;
    if (kind == '{' && await.depth == 0) {
        if (f->defined)
            diag(await.line, "E-DUPDEF",
                 "duplicate definition of",
                 await.name);
        f->defined = 1;
        f->defline = await.line;
        strncpy(f->file, fname, 15);
        f->file[15] = 0;
        f->isvoid =
            strcmp(await.type, "void") == 0;
        f->hasret = 0;
        if (await.type[0] == 0)
            diag(await.line, "W-IMPLICIT",
                 "no return type on", await.name);
        if (await.oldstyle)
            diag(await.line, "W-OLDSTYLE",
                 "K&R parameter declarations on",
                 await.name);
        curfunc = (int)(f - funcs);
        curdepth = bracedepth + 1;
    } else if (kind == ';' && await.depth == 0 &&
               await.type[0] != 0) {
        f->declared = 1;
    } else {
        if (!f->called) {
            f->callline = await.line;
            if (f->file[0] == 0) {
                strncpy(f->file, fname, 15);
                f->file[15] = 0;
            }
        }
        f->called = 1;
        if (strcmp(await.name, "gets") == 0 ||
            strcmp(await.name, "strcpy") == 0 ||
            strcmp(await.name, "strcat") == 0 ||
            strcmp(await.name, "sprintf") == 0 ||
            strcmp(await.name, "vsprintf") == 0)
            diag(await.line, "W-UNSAFE",
                 "unsafe call to", await.name);
    }
}

void bracket_push(int c, int line)
{
    if (nbrk < MAXBRACK) {
        brk_ch[nbrk] = (char)c;
        brk_line[nbrk] = line;
        nbrk++;
    }
}

void bracket_pop(int c, int line)
{
    int open;
    open = c == ')' ? '(' : c == '}' ? '{' : '[';
    if (nbrk == 0 || brk_ch[nbrk - 1] != open) {
        diag(line, "E-BRACKET",
             "mismatched closing bracket", 0);
        return;
    }
    nbrk--;
}

void finish_func(void)
{
    struct Func *f;
    if (curfunc < 0)
        return;
    f = &funcs[curfunc];
    if (!f->isvoid && !f->hasret &&
        strcmp(f->name, "main") != 0)
        diag(f->defline, "W-NORETURN",
             "no return in", f->name);
    curfunc = -1;
}

int main(int argc, char **argv)
{
    int i;
    int err;
    int files;
    ndiag = 0;
    nfunc = 0;
    err = 0;
    files = 0;
    for (i = 0; i < argc; i++) {
        if (files == 0 &&
            (strcmp(argv[i], "-V") == 0 ||
             strcmp(argv[i], "--version") == 0)) {
            tio_printf("LINT 1.0\r\n");
            return 0;
        }
        if (files == 0 &&
            strcmp(argv[i], "--") == 0) {
            files = 1;
            continue;
        }
        files = 1;
        if (lint_file(argv[i]) != 0)
            err = 2;
    }
    lint_finish();
    if (files == 0) {
        tio_printf("USAGE: LINT [-V] FILE...\r\n");
        return 2;
    }
    if (err != 0)
        return err;
    return ndiag > 0 ? 1 : 0;
}
