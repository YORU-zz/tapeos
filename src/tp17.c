#include "tperl.h"
Val *eval_assign(int ctx)
{
    Val *v = eval_assign_core(ctx);
    for (;;) {
        char op;
        int oplen, prec;
        if (flow) return v;
        prec = op_prec(&op, &oplen);
        if (prec != 1 && prec != 2) break;
        p += oplen;
        if (op == 'a') {
            if (!vtrue(v) && !list_flag) {
                skip_bin(3);
                continue;
            }
            vdec(v);
            v = eval_assign_core(ctx);
        } else {
            if (vtrue(v) && !list_flag) {
                skip_bin(3);
                continue;
            }
            vdec(v);
            v = eval_assign_core(ctx);
        }
    }
    return v;
}

Val *eval_expr(int ctx)
{
    return eval_assign(ctx);
}

int eval_list(Val **out, int max)
{
    int n = 0, i;
    skip();
    if (*p == ')' || *p == ']' || *p == '}' ||
        *p == ';' || *p == 0)
        return 0;
    for (;;) {
        Val *v;
        list_flag = 0;
        v = eval_assign(1);
        if (list_flag) {
            for (i = 0; i < list_n && n < max; i++)
                out[n++] = list_res[i];
            for (; i < list_n; i++)
                vdec(list_res[i]);
            list_flag = 0;
            list_n = 0;
        } else if (n < max) {
            out[n++] = v;
        } else vdec(v);
        skip();
        if (*p == ',') {
            p++;
            skip();
            if (*p == ')' || *p == ']' ||
                *p == '}')
                break;
            continue;
        }
        if (p[0] == '=' && p[1] == '>') {
            p += 2;
            continue;
        }
        break;
    }
    return n;
}

int fh_by_name(char *name)
{
    int i;
    if (scmp(name, "STDIN") == 0) return 0;
    if (scmp(name, "STDOUT") == 0) return 1;
    if (scmp(name, "STDERR") == 0) return 2;
    for (i = 0; i < nfhnames; i++)
        if (scmp(fhnames[i].name, name) == 0)
            return fhnames[i].fh;
    return -1;
}

void fh_register(char *name, int fh)
{
    int i;
    for (i = 0; i < nfhnames; i++)
        if (scmp(fhnames[i].name, name) == 0) {
            fhnames[i].fh = fh;
            return;
        }
    if (nfhnames < 16) {
        sncpy(fhnames[nfhnames].name, name, 15);
        fhnames[nfhnames].fh = fh;
        nfhnames++;
    }
}

Val *fh_marker(int fh)
{
    Val *v = val_alloc(2);
    v->s[0] = 1;
    v->s[1] = fh;
    v->len = 2;
    return v;
}

int fh_of_val(Val *v)
{
    if (v && v->len == 2 && v->s[0] == 1)
        return (unsigned char)v->s[1];
    if (v) return fh_by_name(v->s);
    return -1;
}

int parse_args(Val **out, int max)
{
    skip();
    if (*p == '(') {
        int n;
        p++;
        skip();
        if (*p == ')') { p++; return 0; }
        n = eval_list(out, max);
        expect_ch(')');
        return n;
    }
    /* bare list: only if next token can start
     * an expression and is not a modifier */
    if (*p == ';' || *p == '}' || *p == ')' ||
        *p == 0 || *p == ',')
        return 0;
    if (peek_word("if") || peek_word("unless") ||
        peek_word("while") || peek_word("until") ||
        peek_word("for") || peek_word("foreach"))
        return 0;
    return eval_list(out, max);
}

void free_args(Val **vals, int n)
{
    int i;
    for (i = 0; i < n; i++) vdec(vals[i]);
}

Val *arg_or_us(Val **vals, int n, int i)
{
    if (i < n) return vals[i];
    return sym_get("_")->sv;
}

