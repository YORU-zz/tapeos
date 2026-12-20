/* tforth3.c - Tiny Forth execution engine */
#include "tforth.h"
int exec_code(int start, int len)
{
    int ip;
    int end;
    ip = start;
    end = start + len;
    while (ip < end && !err && !byeflag) {
        int cell;
        cell = code[ip];
        ip++;
        if (cell >= 0) {
            if (execute_word(cell)) return 1;
        } else if (cell == C_LIT) {
            push(code[ip]); ip++;
        } else if (cell == C_JZ) {
            int target;
            target = code[ip]; ip++;
            if (pop() == 0) ip = target;
        } else if (cell == C_JMP) {
            ip = code[ip];
        } else if (cell == C_DO) {
            int limit, index;
            ip++; /* skip ?DO-style target slot */
            index = pop(); limit = pop();
            rpush(limit); rpush(index);
        } else if (cell == C_QDO) {
            int limit, index, target;
            target = code[ip]; ip++;
            index = pop(); limit = pop();
            if (index == limit) ip = target;
            else { rpush(limit); rpush(index); }
        } else if (cell == C_LOOP) {
            int target, index, limit;
            target = code[ip]; ip++;
            index = rpop() + 1; limit = rpop();
            if (index != limit) {
                rpush(limit); rpush(index);
                ip = target;
            }
        } else if (cell == C_PLOOP) {
            int target, index, limit, step;
            target = code[ip]; ip++;
            step = pop();
            index = rpop() + step; limit = rpop();
            if ((step > 0 && index < limit) ||
                (step < 0 && index > limit)) {
                rpush(limit); rpush(index);
                ip = target;
            }
        } else if (cell == C_STR) {
            int addr, n, i;
            addr = code[ip]; n = code[ip + 1]; ip += 2;
            for (i = 0; i < n; i++)
                __cc_conout(cfetch(addr + i));
        } else if (cell == C_STRLIT) {
            push(code[ip]); push(code[ip + 1]); ip += 2;
        } else if (cell == C_TO) {
            int idx;
            idx = code[ip]; ip++;
            if (dkind[idx] == 4) darg[idx] = pop();
            else seterr("TO needs VALUE");
        } else if (cell == C_TICKLIT) {
            push(code[ip]); ip++;
        } else {
            seterr("bad compiled cell");
        }
    }
    return 0;
}
int execute_word(int idx)
{
    int r;
    if (depth > 200) { seterr("recursion too deep"); return 0; }
    depth++;
    r = 0;
    if (dkind[idx] == 0) r = prim_exec(darg[idx]);
    else if (dkind[idx] == 1)
        exec_code(darg[idx], dlen[idx]);
    else if (dkind[idx] == 2) push(darg[idx]);
    else push(darg[idx]); /* const / value */
    depth--;
    return r;
}
/* ---- input parsing ---- */
int next_token(char *tok, int cap)
{
    int n;
    while (inpos < inlen &&
           (inp[inpos] == ' ' || inp[inpos] == '\t' ||
            inp[inpos] == '\r' || inp[inpos] == '\n'))
        inpos++;
    if (inpos >= inlen) return 0;
    n = 0;
    while (inpos < inlen && inp[inpos] != ' ' &&
           inp[inpos] != '\t' && inp[inpos] != '\r' &&
           inp[inpos] != '\n') {
        if (n < cap - 1) { tok[n] = inp[inpos]; n++; }
        inpos++;
    }
    tok[n] = 0;
    return n;
}
void upper(char *s)
{
    int i;
    for (i = 0; s[i]; i++)
        if (s[i] >= 'a' && s[i] <= 'z') s[i] = s[i] - 32;
}
int parse_number(char *tok, int *out)
{
    int i, neg, b, v, any, c, d;
    i = 0; neg = 0; b = base; v = 0; any = 0;
    if (tok[0] == '$') { b = 16; i = 1; }
    else if (tok[0] == '%') { b = 2; i = 1; }
    else if (tok[0] == '#') { b = 10; i = 1; }
    if (tok[i] == '-') { neg = 1; i++; }
    else if (tok[i] == '+') i++;
    if (tok[i] == 0) return 0;
    for (; tok[i]; i++) {
        c = tok[i];
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else return 0;
        if (d >= b) return 0;
        v = v * b + d;
        any = 1;
    }
    if (!any) return 0;
    *out = neg ? -v : v;
    return 1;
}
void ctl_push(int type, int addr)
{
    if (nctl >= MAXCTL) { seterr("control nesting"); return; }
    ctltype[nctl] = type;
    ctladdr[nctl] = addr;
    nctl++;
}
int ctl_pop(int *type, int *addr)
{
    if (nctl <= 0) { seterr("unbalanced control"); return 0; }
    nctl--;
    *type = ctltype[nctl];
    *addr = ctladdr[nctl];
    return 1;
}
void need_compile(void)
{
    if (!state) seterr("compile only");
}
void do_see(char *name)
{
    int idx, i;
    idx = find_word(name);
    if (idx < 0) { seterr("unknown word"); return; }
    out_s(": "); out_s(dname[idx]); __cc_conout(' ');
    if (dkind[idx] == 1) {
        for (i = 0; i < dlen[idx]; i++) {
            int cell;
            cell = code[darg[idx] + i];
            if (cell >= 0) {
                out_s(dname[cell]); __cc_conout(' ');
            } else if (cell == C_LIT) {
                i++; out_n(code[darg[idx] + i], 0);
                __cc_conout(' ');
            } else {
                out_s("<ctl> ");
                if (cell == C_STR || cell == C_STRLIT) i += 2;
                else i++;
            }
        }
    } else if (dkind[idx] == 0) out_s("<primitive> ");
    else { out_n(darg[idx], 0); __cc_conout(' '); }
    out_s(";\r\n");
}
