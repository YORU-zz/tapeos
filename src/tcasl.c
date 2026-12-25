/* tcasl.c - CASL II assembler + COMET II emulator
 * for TapeOS, written in C for CC.
 * Reproduction-side flavour (language shelf),
 * not a novel mechanism.
 *
 * Full CASL II instruction set (LD/ST/LAD,
 * ADDA/SUBA/ADDL/SUBL, AND/OR/XOR, CPA/CPL,
 * SLA/SRA/SLL/SRL, jumps, PUSH/POP, CALL/RET,
 * SVC, NOP), assembler directives START/END/
 * DS/DC, macros IN/OUT/RPUSH/RPOP, labels,
 * index registers GR1-GR7, literals =n / =#hhhh
 * / ='c', label+offset expressions, comments.
 * COMET II: GR0-GR7, SP, PR, FR (OF/SF/ZF).
 * Memory is 4096 words (documented subset of
 * the 65536-word COMET II space; the program
 * seat cannot hold 128KB).  IN reads one console
 * line, OUT writes one line (SVC 1 / SVC 2).
 *
 * Usage (82 argument convention; argument form
 * runs to completion, stdout is the program's
 * own OUT only):
 *   TCASL FILE.CASL
 *   TCASL -t FILE.CASL   (trace to stdout)
 *   TCASL -r FILE.CASL   (register dump after)
 *   TCASL -V
 */
#include "tcasl.h"
#ifdef TC_HOST
int __cc_conout(int c) { putchar(c); return c; }
int __cc_getlin(char *buf, int max)
{
    int n;
    if (!fgets(buf, max, stdin)) return -1;
    n = (int)strlen(buf);
    while (n > 0 && (buf[n-1] == '\n' || buf[n-1] == '\r'))
        buf[--n] = 0;
    return n;
}
int __cc_peek(int a) { (void)a; return 0; }
int __cc_poke(int a, int v) { (void)a; return v; }
int __cc_peek16(int a) { (void)a; return 0; }
int __cc_fs_begin(void) { return -1; }
int __cc_fs_find(void) { return 0; }
int __cc_blk_read(int d, int r, char *b)
{ (void)d; (void)r; (void)b; return -1; }
#endif
int mem[MEMSZ];
int gr[8];
int sp, pr, of, sf, zf;
int err;
char *errmsg;
int errline;
char srcbuf[SRCSZ];
int prog_end, exec_start, traceflag;

int norm(int v)
{
    v = v & 0xFFFF;
    if (v > 32767) v = v - 65536;
    return v;
}
int s_len(char *s) { int n; n = 0; while (s[n]) n++; return n; }
int s_eq(char *a, char *b)
{
    int i; i = 0;
    while (a[i] && a[i] == b[i]) i++;
    return a[i] == b[i];
}
void out_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++) __cc_conout(s[i] & 255);
}
void out_n(int v)
{
    char b[12]; int i;
    i = 11; b[i] = 0;
    if (v == 0) { i--; b[i] = '0'; }
    if (v == -32768) { out_s("-32768"); return; }
    if (v < 0) {
        v = -v;
        while (v > 0) { i--; b[i] = '0' + v % 10; v = v / 10; }
        i--; b[i] = '-';
    } else {
        while (v > 0) { i--; b[i] = '0' + v % 10; v = v / 10; }
    }
    out_s(&b[i]);
}
void out_hex(int v)
{
    char *h; int i;
    h = "0123456789ABCDEF";
    for (i = 12; i >= 0; i = i - 4)
        __cc_conout(h[(v >> i) & 15]);
}
void seterr(char *m) { if (!err) { err = 1; errmsg = m; } }

/* ---- assembler ---- */
char labname[MAXLAB][NAMELEN];
int labaddr[MAXLAB];
int nlab;
int litval[MAXLIT];
int litaddr[MAXLIT];
int nlit;
int pass, lc, lineno, ended;
char startlabel[NAMELEN];

int upc(int c)
{ return (c >= 'a' && c <= 'z') ? c - 32 : c; }
int issp(int c)
{ return c == ' ' || c == '\t' || c == '\r'; }
void copyname(char *d, char *s)
{
    int i;
    for (i = 0; i < NAMELEN - 1 && s[i]; i++)
        d[i] = upc(s[i] & 255);
    d[i] = 0;
}
int findlab(char *name)
{
    int i;
    for (i = 0; i < nlab; i++)
        if (s_eq(labname[i], name)) return i;
    return -1;
}
void addlab(char *name, int addr)
{
    int i;
    i = findlab(name);
    if (i >= 0) {
        if (pass == 1) seterr("duplicate label");
        return;
    }
    if (nlab >= MAXLAB) { seterr("too many labels"); return; }
    copyname(labname[nlab], name);
    labaddr[nlab] = addr;
    nlab++;
}
static int parse_num(char *s, int *ok)
{
    int i, v, neg, d;
    i = 0; v = 0; neg = 0; *ok = 1;
    if (s[i] == '-') { neg = 1; i++; }
    else if (s[i] == '+') i++;
    if (s[i] == '#') {
        i++;
        if (!s[i]) { *ok = 0; return 0; }
        while (s[i]) {
            d = upc(s[i] & 255);
            if (d >= '0' && d <= '9') d = d - '0';
            else if (d >= 'A' && d <= 'F') d = d - 'A' + 10;
            else { *ok = 0; return 0; }
            v = norm(v * 16 + d);
            i++;
        }
        return neg ? norm(-v) : v;
    }
    if (s[i] < '0' || s[i] > '9') { *ok = 0; return 0; }
    while (s[i] >= '0' && s[i] <= '9') {
        v = norm(v * 10 + (s[i] - '0'));
        i++;
    }
    if (s[i]) { *ok = 0; return 0; }
    return neg ? norm(-v) : v;
}
/* one term: number, #hex, 'c', label */
static int term_val(char *s)
{
    int ok, v, i;
    char name[NAMELEN];
    if (s[0] == '\'') {
        if (s[1] == '\'' && s[2] == '\'')
            return '\'';
        return s[1] & 255;
    }
    v = parse_num(s, &ok);
    if (ok) return v;
    copyname(name, s);
    i = findlab(name);
    if (i < 0) {
        if (pass == 2) seterr("undefined label");
        return 0;
    }
    return labaddr[i];
}
/* expr: term [ (+|-) term ] ; =literal handled by caller */
int expr_val(char *s)
{
    int i, inq;
    char left[32], right[32];
    inq = 0;
    for (i = 1; s[i]; i++) {
        if (s[i] == '\'') inq = !inq;
        if (!inq && (s[i] == '+' || s[i] == '-')) {
            int j;
            for (j = 0; j < i && j < 31; j++) left[j] = s[j];
            left[j] = 0;
            for (j = 0; s[i + 1 + j] && j < 31; j++)
                right[j] = s[i + 1 + j];
            right[j] = 0;
            if (s[i] == '+')
                return norm(term_val(left) + term_val(right));
            return norm(term_val(left) - term_val(right));
        }
    }
    return term_val(s);
}
static int literal_addr(char *s)
{
    /* s starts with '=' */
    int v, i;
    v = expr_val(s + 1);
    for (i = 0; i < nlit; i++)
        if (litval[i] == v) return litaddr[i];
    if (nlit >= MAXLIT) { seterr("too many literals"); return 0; }
    litval[nlit] = v;
    litaddr[nlit] = -1;
    nlit++;
    return -1;
}
int addr_val(char *s)
{
    int a;
    if (s[0] == '=') {
        a = literal_addr(s);
        return a < 0 ? 0 : a;
    }
    return expr_val(s);
}
int regno(char *s)
{
    if ((s[0] == 'G' || s[0] == 'g') &&
        (s[1] == 'R' || s[1] == 'r') &&
        s[2] >= '0' && s[2] <= '7' && s[3] == 0)
        return s[2] - '0';
    return -1;
}
void emit(int v)
{
    if (lc >= MEMSZ) { seterr("program too large"); return; }
    if (pass == 2) mem[lc] = norm(v);
    lc++;
}
/* opcode table: name, mem-form op, reg-form op (-1 none),
   kind: 0 none 1 r,adr[,x] 2 adr[,x] 3 r */
char *opnames[] = {
    "NOP", "LD", "ST", "LAD", "ADDA", "SUBA", "ADDL",
    "SUBL", "AND", "OR", "XOR", "CPA", "CPL", "SLA",
    "SRA", "SLL", "SRL", "JMI", "JNZ", "JZE", "JUMP",
    "JPL", "JOV", "PUSH", "POP", "CALL", "RET", "SVC", 0
};
int opmem[] = {
    0x00, 0x10, 0x11, 0x12, 0x20, 0x21, 0x22,
    0x23, 0x30, 0x31, 0x32, 0x40, 0x41, 0x50,
    0x51, 0x52, 0x53, 0x61, 0x62, 0x63, 0x64,
    0x65, 0x66, 0x70, 0x71, 0x80, 0x81, 0xF0
};
int opreg[] = {
    -1, 0x14, -1, -1, 0x24, 0x25, 0x26,
    0x27, 0x34, 0x35, 0x36, 0x44, 0x45, -1,
    -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1
};
int opkind[] = {
    0, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 2, 2, 2, 2,
    2, 2, 2, 3, 2, 0, 2
};
int findop(char *s)
{
    int i;
    char name[NAMELEN];
    copyname(name, s);
    for (i = 0; opnames[i]; i++)
        if (s_eq(opnames[i], name)) return i;
    return -1;
}
int isdirective(char *s)
{
    char name[NAMELEN];
    copyname(name, s);
    return s_eq(name, "START") || s_eq(name, "END") ||
           s_eq(name, "DS") || s_eq(name, "DC") ||
           s_eq(name, "IN") || s_eq(name, "OUT") ||
           s_eq(name, "RPUSH") || s_eq(name, "RPOP");
}
/* split operands by commas outside quotes; returns count */
int splitops(char *s, char ops[][40], int maxops)
{
    int n, i, j, inq;
    n = 0; i = 0;
    while (s[i] && n < maxops) {
        while (issp(s[i] & 255)) i++;
        if (!s[i]) break;
        j = 0; inq = 0;
        while (s[i] && (inq || s[i] != ',')) {
            if (s[i] == '\'') {
                if (inq && s[i + 1] == '\'') {
                    if (j < 39) ops[n][j++] = s[i];
                    i++;
                } else inq = !inq;
            }
            if (j < 39) ops[n][j++] = s[i];
            i++;
        }
        while (j > 0 && issp(ops[n][j - 1] & 255)) j--;
        ops[n][j] = 0;
        n++;
        if (s[i] == ',') i++;
    }
    return n;
}
