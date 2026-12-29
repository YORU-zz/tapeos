#include "tperl.h"
int tp_system_args(Val **args, int n);

/* B37 system/exec.  On TapeOS the child runs
 * through PATHRUN -x (PATH/LIBPATH search,
 * #! dispatch, flat/TOSR/RREL images) with
 * the whole 0x4000-0xDFFF span snapshotted
 * to the EMM extent ovl_init reserved, the
 * TASH external-exec shape (src/tash20.c +
 * src/tashexec.z80).  system returns the
 * child's exit code shifted left 8, Perl
 * style ($? >> 8), or -1 when refused (no
 * EMM extent, no PATHRUN, command line past
 * the ARGBUF cap of 8 tokens / 46 bytes).
 * A single string argument is split on
 * spaces (no shell: no pipes, redirection
 * or quoting).  exec runs the child the
 * same way and then exits with its code;
 * the process image is not replaced, so
 * END blocks do not run (documented). */
Val *builtin3_c(char *name, int ctx)
{
    Val *args[MAXARG];
    int n, i;
    if (scmp(name, "sleep") == 0) {
        n = parse_args(args, MAXARG);
        free_args(args, n);
        return vnum(0);
    }
    if (scmp(name, "bless") == 0) {
        n = parse_args(args, MAXARG);
        {
            Val *r = n > 0 ? vinc(args[0]) : 0;
            free_args(args, n);
            return r;
        }
    }
    if (scmp(name, "system") == 0 ||
        scmp(name, "exec") == 0) {
        int isexec;
        int rc;
        isexec = name[0] == 'e';
        n = parse_args(args, MAXARG);
        rc = tp_system_args(args, n);
        free_args(args, n);
        if (isexec) {
            if (rc < 0) {
                die_msg("exec failed");
                return 0;
            }
            exitcode = rc;
            nend = 0;
            flow = 5;
            return vnum(0);
        }
        if (rc < 0)
            return vnum(-1);
        return vnum(rc << 8);
    }
    if (scmp(name, "time") == 0 ||
        scmp(name, "localtime") == 0 ||
        scmp(name, "gmtime") == 0 ||
        scmp(name, "caller") == 0 ||
        scmp(name, "pos") == 0) {
        n = parse_args(args, MAXARG);
        free_args(args, n);
        if (ctx) { set_list(args, 0); return 0; }
        return vnum(0);
    }
    if (is_builtin(name)) {
        /* recognized but not implemented */
        n = parse_args(args, MAXARG);
        free_args(args, n);
        {
            char buf[64];
            scpy(buf, "Unsupported builtin: ");
            scpy(buf + slen(buf), name);
            die_msg(buf);
        }
        return 0;
    }
    /* user sub or bareword */
    {
        Sub *sub = sub_find(name);
        skip();
        if (sub) {
            if (*p == '(') {
                p++;
                skip();
                if (*p == ')') {
                    p++;
                    n = 0;
                } else {
                    n = eval_list(args, MAXARG);
                    expect_ch(')');
                }
            } else if (*p == ';' || *p == '}' ||
                       *p == ')' || *p == ',' ||
                       *p == 0 || *p == ']' ||
                       *p == '*' || *p == '+' ||
                       *p == '-' || *p == '/' ||
                       *p == '%' || *p == '.' ||
                       *p == '<' || *p == '>' ||
                       *p == '=' || *p == '!' ||
                       *p == '&' || *p == '|' ||
                       *p == '?' || *p == ':' ||
                       peek_word("if") ||
                       peek_word("unless") ||
                       peek_word("while") ||
                       peek_word("until")) {
                n = 0;
            } else {
                n = eval_list(args, MAXARG);
            }
            {
                Val *r = call_sub_ctx(sub, args,
                                      n, ctx);
                free_args(args, n);
                return r;
            }
        }
        if (*p == '(') {
            char buf[64];
            scpy(buf, "Undefined subroutine ");
            scpy(buf + slen(buf), name);
            die_msg(buf);
            return 0;
        }
        /* bareword string */
        return vstr(name);
    }
    return 0;
}

Val *builtin(char *name, int ctx)
{
    skip();
    if (p[0] == '=' && p[1] == '>')
        return vstr(name);
    if (scmp(name, "grep") == 0 ||
        scmp(name, "map") == 0 ||
        scmp(name, "sort") == 0)
        return builtin_a(name, ctx);
    if (scmp(name, "push") == 0 ||
        scmp(name, "pop") == 0 ||
        scmp(name, "shift") == 0 ||
        scmp(name, "unshift") == 0 ||
        scmp(name, "keys") == 0 ||
        scmp(name, "values") == 0 ||
        scmp(name, "each") == 0 ||
        scmp(name, "exists") == 0 ||
        scmp(name, "delete") == 0 ||
        scmp(name, "chomp") == 0 ||
        scmp(name, "chop") == 0)
        return builtin_b(name, ctx);
    return builtin2(name, ctx);
}

Val *builtin2(char *name, int ctx)
{
    if (scmp(name, "print") == 0 ||
        scmp(name, "say") == 0 ||
        scmp(name, "printf") == 0 ||
        scmp(name, "sprintf") == 0)
        return builtin2_a(name, ctx);
    if (scmp(name, "open") == 0 ||
        scmp(name, "close") == 0 ||
        scmp(name, "eof") == 0 ||
        scmp(name, "binmode") == 0 ||
        scmp(name, "readline") == 0 ||
        scmp(name, "getc") == 0 ||
        scmp(name, "fileno") == 0)
        return builtin2_b(name, ctx);
    if (scmp(name, "split") == 0 ||
        scmp(name, "join") == 0 ||
        scmp(name, "reverse") == 0)
        return builtin2_c(name, ctx);
    return builtin3(name, ctx);
}

Val *builtin3(char *name, int ctx)
{
    if (scmp(name, "die") == 0 ||
        scmp(name, "warn") == 0 ||
        scmp(name, "exit") == 0 ||
        scmp(name, "return") == 0 ||
        scmp(name, "last") == 0 ||
        scmp(name, "next") == 0 ||
        scmp(name, "redo") == 0 ||
        scmp(name, "eval") == 0 ||
        scmp(name, "do") == 0 ||
        scmp(name, "require") == 0)
        return builtin3_b(name, ctx);
    if (scmp(name, "scalar") == 0 ||
        scmp(name, "defined") == 0 ||
        scmp(name, "undef") == 0 ||
        scmp(name, "ref") == 0 ||
        scmp(name, "wantarray") == 0 ||
        scmp(name, "substr") == 0 ||
        scmp(name, "index") == 0 ||
        scmp(name, "rindex") == 0 ||
        scmp(name, "length") == 0 ||
        scmp(name, "uc") == 0 ||
        scmp(name, "lc") == 0 ||
        scmp(name, "ucfirst") == 0 ||
        scmp(name, "lcfirst") == 0 ||
        scmp(name, "quotemeta") == 0 ||
        scmp(name, "int") == 0 ||
        scmp(name, "abs") == 0 ||
        scmp(name, "sqrt") == 0 ||
        scmp(name, "rand") == 0 ||
        scmp(name, "srand") == 0 ||
        scmp(name, "chr") == 0 ||
        scmp(name, "ord") == 0 ||
        scmp(name, "hex") == 0 ||
        scmp(name, "oct") == 0)
        return builtin3_a(name, ctx);
    return builtin3_c(name, ctx);
}

