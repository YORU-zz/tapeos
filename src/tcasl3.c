/* tcasl3.c - CASL II line assembly (separate TU: CC relocation cap) */
#include "tcasl.h"
void do_line(char *line)
{
    char *p, *tok[3];
    char buf[256];
    int i, j, ntok, inq;
    char ops[8][40];
    int nops, op, r, x, a;
    /* strip comment outside quotes, copy */
    inq = 0; j = 0;
    for (i = 0; line[i] && j < 255; i++) {
        if (line[i] == '\'') inq = !inq;
        if (line[i] == ';' && !inq) break;
        buf[j++] = line[i];
    }
    buf[j] = 0;
    /* tokenize: label? opcode operands(rest) */
    p = buf; ntok = 0;
    while (issp(*p & 255)) p++;
    if (!*p) return;
    tok[0] = p;
    while (*p && !issp(*p & 255)) p++;
    if (*p) { *p = 0; p++; }
    while (issp(*p & 255)) p++;
    if (findop(tok[0]) < 0 && !isdirective(tok[0])) {
        /* label, next token is opcode */
        if (pass == 1) addlab(tok[0], lc);
        if (!*p) return;
        tok[0] = p;
        while (*p && !issp(*p & 255)) p++;
        if (*p) { *p = 0; p++; }
        while (issp(*p & 255)) p++;
    }
    ntok = 1;
    /* p = operand string (may be empty) */
    {
        char name[NAMELEN];
        copyname(name, tok[0]);
        if (s_eq(name, "START")) {
            if (*p) {
                char t[40];
                for (i = 0; p[i] && !issp(p[i] & 255) && i < 39; i++)
                    t[i] = p[i];
                t[i] = 0;
                copyname(startlabel, t);
            }
            return;
        }
        if (s_eq(name, "END")) { ended = 1; return; }
        if (s_eq(name, "DS")) {
            nops = splitops(p, ops, 8);
            a = nops ? expr_val(ops[0]) : 0;
            if (a < 0) { seterr("bad DS"); a = 0; }
            for (i = 0; i < a; i++) emit(0);
            return;
        }
        if (s_eq(name, "DC")) {
            nops = splitops(p, ops, 8);
            for (i = 0; i < nops; i++) {
                if (ops[i][0] == '\'' && s_len(ops[i]) > 3) {
                    /* string: one word per char, '' = ' */
                    j = 1;
                    while (ops[i][j]) {
                        if (ops[i][j] == '\'' &&
                            ops[i][j + 1] == '\'') {
                            emit('\''); j = j + 2;
                        } else if (ops[i][j] == '\'') break;
                        else { emit(ops[i][j] & 255); j++; }
                    }
                } else if (ops[i][0] == '\'' &&
                           ops[i][1] == '\'' &&
                           ops[i][2] == '\'') {
                    emit('\'');
                } else {
                    emit(expr_val(ops[i]));
                }
            }
            return;
        }
        if (s_eq(name, "IN") || s_eq(name, "OUT")) {
            nops = splitops(p, ops, 8);
            if (nops < 2) { seterr("IN/OUT needs buf,len"); return; }
            /* PUSH len; PUSH buf; SVC 1|2; POP GR0 x2 --
               expanded via stack args for SVC handler:
               we emit: LAD GR0,buf?  Simpler: dedicated
               encoding SVC with following two words is
               nonstandard.  Use standard macro shape:
               PUSH 0,GR? no.  Emit:
                 PUSH bufaddr (adr form pushes value)
               CASL PUSH adr pushes effective address.
                 PUSH lenaddr
                 SVC 1 / 2
                 POP GR0 ; POP GR0  (discard)
               SVC handler pops len,buf. */
            emit(norm((0x70 << 8)));
            emit(addr_val(ops[0]));
            emit(norm((0x70 << 8)));
            emit(addr_val(ops[1]));
            emit(norm((0xF0 << 8)));
            emit(s_eq(name, "IN") ? 1 : 2);
            /* SVC handler pops both args */
            return;
        }
        if (s_eq(name, "RPUSH")) {
            for (i = 1; i <= 7; i++) {
                /* PUSH 0,GRi pushes GRi value */
                emit(norm((0x70 << 8) | i));
                emit(0);
            }
            return;
        }
        if (s_eq(name, "RPOP")) {
            for (i = 7; i >= 1; i--)
                emit(norm((0x71 << 8) | (i << 4)));
            return;
        }
    }
    op = findop(tok[0]);
    if (op < 0) { seterr("bad opcode"); return; }
    nops = splitops(p, ops, 8);
    if (opkind[op] == 0) {
        emit(norm(opmem[op] << 8));
        return;
    }
    if (opkind[op] == 3) { /* POP r */
        r = nops ? regno(ops[0]) : -1;
        if (r < 0) { seterr("bad register"); r = 0; }
        emit(norm((opmem[op] << 8) | (r << 4)));
        return;
    }
    if (opkind[op] == 2) { /* adr[,x] */
        x = 0;
        if (nops >= 2) {
            x = regno(ops[1]);
            if (x <= 0) { seterr("bad index register"); x = 0; }
        }
        emit(norm((opmem[op] << 8) | x));
        emit(nops ? addr_val(ops[0]) : 0);
        return;
    }
    /* kind 1: r,adr[,x] or r1,r2 */
    r = nops ? regno(ops[0]) : -1;
    if (r < 0) { seterr("bad register"); r = 0; }
    if (nops >= 2 && regno(ops[1]) >= 0 && opreg[op] >= 0) {
        emit(norm((opreg[op] << 8) | (r << 4) | regno(ops[1])));
        return;
    }
    if (nops >= 2 && regno(ops[1]) >= 0 && opreg[op] < 0) {
        seterr("register form not allowed");
        return;
    }
    x = 0;
    if (nops >= 3) {
        x = regno(ops[2]);
        if (x <= 0) { seterr("bad index register"); x = 0; }
    }
    emit(norm((opmem[op] << 8) | (r << 4) | x));
    emit(nops >= 2 ? addr_val(ops[1]) : 0);
}
int assemble(char *src)
{
    int i;
    char line[256];
    for (i = 0; i < MEMSZ; i++) mem[i] = 0;
    nlab = 0; nlit = 0; err = 0; errmsg = "";
    startlabel[0] = 0;
    for (pass = 1; pass <= 2; pass++) {
        lc = 0; lineno = 0; ended = 0;
        i = 0;
        while (src[i] && !ended) {
            int j;
            j = 0;
            while (src[i] && src[i] != '\n') {
                if (j < 255) line[j++] = src[i];
                i++;
            }
            if (src[i] == '\n') i++;
            line[j] = 0;
            lineno++;
            do_line(line);
            if (err && pass == 2) { errline = lineno; return -1; }
            if (err && pass == 1 && !s_eq(errmsg, "undefined label")) {
                /* keep going to collect labels; report at end */
            }
        }
        if (pass == 1) {
            prog_end = lc;
            /* literal pool after program */
            for (i = 0; i < nlit; i++) {
                litaddr[i] = lc;
                lc++;
            }
            if (lc > MEMSZ) { seterr("program too large"); return -1; }
            err = 0; errmsg = "";
        } else {
            for (i = 0; i < nlit; i++)
                mem[litaddr[i]] = litval[i];
        }
    }
    if (err) { errline = lineno; return -1; }
    exec_start = 0;
    if (startlabel[0]) {
        i = findlab(startlabel);
        if (i < 0) { seterr("undefined START label"); return -1; }
        exec_start = labaddr[i];
    }
    return 0;
}
