#include "tperl.h"
Val *exec_block_value(char *body)
{
    char *save_p = p;
    Val *save_last = lastv;
    int save_flow = flow;
    Val *r;
    lastv = 0;
    flow = 0;
    p = body;
    exec_block();
    if (flow == 3) {
        r = vinc(retv);
    } else {
        r = vinc(lastv);
    }
    if (flow == 1 || flow == 2 || flow == 3 ||
        flow == 6)
        flow = save_flow;
    /* die/exit propagate */
    p = save_p;
    vdec(lastv);
    lastv = save_last;
    return r;
}

Sub *sub_find(char *name)
{
    int i;
    char q[40];
    /* current package first, then main, then raw */
    if (scmp(curpkg, "main") != 0) {
        sncpy(q, curpkg, 20);
        scpy(q + slen(q), "::");
        scpy(q + slen(q), name);
        for (i = 0; i < nsub; i++)
            if (scmp(subpool[i].name, q) == 0)
                return &subpool[i];
    }
    for (i = 0; i < nsub; i++)
        if (scmp(subpool[i].name, name) == 0)
            return &subpool[i];
    if (scmp(curpkg, "main") != 0) {
        sncpy(q, "main::", 20);
        scpy(q + slen(q), name);
        for (i = 0; i < nsub; i++)
            if (scmp(subpool[i].name, q) == 0)
                return &subpool[i];
    }
    return 0;
}

Val *call_sub_ctx(Sub *sub, Val **args,
                         int n, int ctx)
{
    Sym *us = sym_get("_");
    Arr *old_av;
    if (sub->body == (char *)1) {
        char q[40];
        Sym *s;
        scpy(q, "__c_");
        scpy(q + slen(q), sub->name);
        s = sym_find(q);
        return vinc(s ? s->sv : 0);
    }
    old_av = us->av;
    Arr *new_av = arr_new();
    char *save_p = p;
    char save_pkg[24];
    int save_want = want_list;
    int save_flow = flow;
    int mark = nscope;
    int i;
    Val *save_retv = retv;
    Val *save_last = lastv;
    int save_cap_s[10], save_cap_e[10];
    char *save_cap_base = cap_base;
    int save_cap_n = cap_n, save_cap_len = cap_len;
    for (i = 0; i < n; i++)
        arr_push(new_av, args[i]);
    us->av = new_av;
    sncpy(save_pkg, curpkg, 23);
    sncpy(curpkg, sub->pkg, 23);
    want_list = ctx;
    retv = 0;
    retlist_n = 0;
    lastv = 0;
    flow = 0;
    for (i = 0; i < 10; i++) {
        save_cap_s[i] = cap_s[i];
        save_cap_e[i] = cap_e[i];
    }
    p = sub->body;
    exec_block();
    scope_restore(mark);
    /* capture result */
    {
        Val *r = 0;
        if (ctx && retlist_n > 0) {
            Val *last = vinc(
                retlist[retlist_n - 1]);
            set_list(retlist, retlist_n);
            vdec(list_scalar);
            list_scalar = last;
            retlist_n = 0;
            r = 0;
        } else if (flow == 3) {
            r = vinc(retv);
        } else {
            r = vinc(lastv);
        }
        if (flow == 1 || flow == 2 ||
            flow == 3 || flow == 6)
            flow = save_flow;
        vdec(retv);
        vdec(lastv);
        retv = save_retv;
        lastv = save_last;
        want_list = save_want;
        sncpy(curpkg, save_pkg, 23);
        p = save_p;
        arr_dec(us->av);
        us->av = old_av;
        cap_base = save_cap_base;
        cap_n = save_cap_n;
        cap_len = save_cap_len;
        for (i = 0; i < 10; i++) {
            cap_s[i] = save_cap_s[i];
            cap_e[i] = save_cap_e[i];
        }
        return r;
    }
}

Val *call_sub(char *name, Val **args, int n)
{
    Sub *s = sub_find(name);
    if (!s) {
        char buf[64];
        scpy(buf, "Undefined subroutine ");
        scpy(buf + slen(buf), name);
        die_msg(buf);
        return 0;
    }
    return call_sub_ctx(s, args, n, 0);
}

int is_builtin(char *name)
{
    static char *names[] = {
        "print", "printf", "say", "sprintf",
        "chomp", "chop", "length", "substr",
        "index", "rindex", "uc", "lc",
        "ucfirst", "lcfirst", "int", "abs",
        "sqrt", "rand", "srand", "chr", "ord",
        "hex", "oct", "split", "join", "sort",
        "reverse", "grep", "map", "keys",
        "values", "each", "exists", "delete",
        "push", "pop", "shift", "unshift",
        "splice", "scalar", "defined", "undef",
        "ref", "open", "close", "eof",
        "readline", "getc", "binmode", "die",
        "warn", "exit", "return", "last",
        "next", "redo", "eval", "do",
        "require", "wantarray", "bless",
        "sleep", "time", "localtime", "gmtime",
        "system", "exec", "caller", "pos",
        "quotemeta", "study", "tie", "untie",
        "tied", "prototype", "vec", "pack",
        "unpack", "select", "tell", "seek",
        "truncate", "fileno", "stat", "lstat",
        "unlink", "rename", "mkdir", "rmdir",
        "chdir", "opendir", "readdir",
        "closedir", "glob", "read", "write",
        "sysread", "syswrite", "alarm", "kill",
        "fork", "wait", "getpid", "getppid",
        "exp", "log", "sin", "cos", "atan2",
        "crypt", "formline", "reset", "dump",
        "goto", "continue", "given", "when",
        "state", "feature", "bytes", "utf8",
        0
    };
    int i;
    for (i = 0; names[i]; i++)
        if (scmp(name, names[i]) == 0) return 1;
    return 0;
}

char *parse_block_body(void)
{
    char *body;
    skip();
    if (*p != '{') return 0;
    p++;
    body = p;
    p = block_end(body);
    return body;
}

