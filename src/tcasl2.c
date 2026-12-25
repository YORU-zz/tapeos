/* tcasl2.c - COMET II execution + load + main */
#include "tcasl.h"
static void setflags(int v)
{
    sf = v < 0;
    zf = v == 0;
}
static int ucmp(int a, int b)
{
    /* unsigned compare via sign flip */
    a = a ^ (-32768);
    b = b ^ (-32768);
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}
static int effaddr(int adr, int x)
{
    int a;
    a = adr;
    if (x) a = a + gr[x];
    return a;
}
static int memget(int a)
{
    if (a < 0 || a >= MEMSZ) { seterr("address out of range"); return 0; }
    return mem[a];
}
static void memset_(int a, int v)
{
    if (a < 0 || a >= MEMSZ) { seterr("address out of range"); return; }
    mem[a] = norm(v);
}
static void pushv(int v)
{
    sp--;
    if (sp < 0) { seterr("stack overflow"); sp = 0; return; }
    mem[sp] = norm(v);
}
static int popv(void)
{
    int v;
    if (sp >= MEMSZ) { seterr("stack underflow"); return 0; }
    v = mem[sp];
    sp++;
    return v;
}
static char iobuf[256];
static void do_in(int buf, int lenaddr)
{
    int n, i;
    n = __cc_getlin(iobuf, 200);
    if (n < 0) n = 0;
    for (i = 0; i < n; i++) memset_(buf + i, iobuf[i] & 255);
    memset_(lenaddr, n);
}
static void do_out(int buf, int lenaddr)
{
    int n, i;
    n = memget(lenaddr);
    if (n < 0) n = 0;
    if (n > 1024) n = 1024;
    for (i = 0; i < n; i++)
        __cc_conout(memget(buf + i) & 255);
    out_s("\r\n");
}
int execute(void)
{
    int i, steps, w, op, r, x, adr, ea, v, a, b;
    for (i = 0; i < 8; i++) gr[i] = 0;
    sp = MEMSZ;
    pr = exec_start;
    of = 0; sf = 0; zf = 0;
    err = 0; errmsg = "";
    steps = 0;
    while (1) {
        if (pr < 0 || pr >= MEMSZ) {
            seterr("PR out of range"); return -1;
        }
        w = mem[pr];
        op = (w >> 8) & 255;
        r = (w >> 4) & 15;
        x = w & 15;
        if (traceflag) {
            out_s("PR="); out_hex(pr);
            out_s(" OP="); out_hex(w);
            out_s(" GR0="); out_hex(gr[0]);
            out_s(" GR1="); out_hex(gr[1]);
            out_s(" SP="); out_hex(sp);
            out_s("\r\n");
        }
        steps++;
        if (steps > 1000000) { seterr("step limit"); return -1; }
        /* two-word forms */
        adr = 0; ea = 0;
        if ((op >= 0x10 && op <= 0x12) ||
            (op >= 0x20 && op <= 0x23) ||
            (op >= 0x30 && op <= 0x32) ||
            op == 0x40 || op == 0x41 ||
            (op >= 0x50 && op <= 0x53) ||
            (op >= 0x61 && op <= 0x66) ||
            op == 0x70 || op == 0x80 || op == 0xF0) {
            adr = memget(pr + 1);
            ea = effaddr(adr, x);
            pr = pr + 2;
        } else {
            pr = pr + 1;
        }
        if (op == 0x00) { /* NOP */ }
        else if (op == 0x10) { gr[r] = memget(ea); of = 0; setflags(gr[r]); }
        else if (op == 0x14) { gr[r] = gr[x]; of = 0; setflags(gr[r]); }
        else if (op == 0x11) { memset_(ea, gr[r]); }
        else if (op == 0x12) { gr[r] = norm(ea); }
        else if (op == 0x20 || op == 0x24) {
            b = op == 0x20 ? memget(ea) : gr[x];
            a = gr[r];
            v = norm(a + b);
            of = ((a ^ v) & (b ^ v)) < 0;
            gr[r] = v; setflags(v);
        }
        else if (op == 0x21 || op == 0x25) {
            b = op == 0x21 ? memget(ea) : gr[x];
            a = gr[r];
            v = norm(a - b);
            of = ((a ^ b) & (a ^ v)) < 0;
            gr[r] = v; setflags(v);
        }
        else if (op == 0x22 || op == 0x26) {
            b = op == 0x22 ? memget(ea) : gr[x];
            a = gr[r];
            v = norm(a + b);
            of = ucmp(v, a) < 0;
            gr[r] = v; setflags(v);
        }
        else if (op == 0x23 || op == 0x27) {
            b = op == 0x23 ? memget(ea) : gr[x];
            a = gr[r];
            v = norm(a - b);
            of = ucmp(a, b) < 0;
            gr[r] = v; setflags(v);
        }
        else if (op == 0x30 || op == 0x34) {
            b = op == 0x30 ? memget(ea) : gr[x];
            gr[r] = gr[r] & b; of = 0; setflags(gr[r]);
        }
        else if (op == 0x31 || op == 0x35) {
            b = op == 0x31 ? memget(ea) : gr[x];
            gr[r] = gr[r] | b; of = 0; setflags(gr[r]);
        }
        else if (op == 0x32 || op == 0x36) {
            b = op == 0x32 ? memget(ea) : gr[x];
            gr[r] = gr[r] ^ b; of = 0; setflags(gr[r]);
        }
        else if (op == 0x40 || op == 0x44) {
            b = op == 0x40 ? memget(ea) : gr[x];
            a = gr[r];
            of = 0; sf = a < b; zf = a == b;
        }
        else if (op == 0x41 || op == 0x45) {
            b = op == 0x41 ? memget(ea) : gr[x];
            a = gr[r];
            of = 0; sf = ucmp(a, b) < 0; zf = a == b;
        }
        else if (op >= 0x50 && op <= 0x53) {
            int n, last;
            n = ea;
            if (n < 0) n = 0;
            v = gr[r]; last = 0;
            for (i = 0; i < n && i < 32; i++) {
                if (op == 0x50) { /* SLA keep sign */
                    last = ((v >> 14) & 1) != ((v >> 15) & 1);
                    v = norm((v & (-32768)) | ((v << 1) & 0x7FFF));
                } else if (op == 0x51) { /* SRA */
                    last = v & 1;
                    v = v >> 1;
                } else if (op == 0x52) { /* SLL */
                    last = (v >> 15) & 1;
                    v = norm(v << 1);
                } else { /* SRL */
                    last = v & 1;
                    v = (v >> 1) & 0x7FFF;
                }
            }
            if (n >= 32) {
                if (op == 0x51) v = gr[r] < 0 ? -1 : 0;
                else if (op == 0x50) v = gr[r] & (-32768);
                else v = 0;
            }
            of = n ? last : 0;
            gr[r] = norm(v); setflags(gr[r]);
        }
        else if (op == 0x61) { if (sf) pr = ea; }
        else if (op == 0x62) { if (!zf) pr = ea; }
        else if (op == 0x63) { if (zf) pr = ea; }
        else if (op == 0x64) { pr = ea; }
        else if (op == 0x65) { if (!sf && !zf) pr = ea; }
        else if (op == 0x66) { if (of) pr = ea; }
        else if (op == 0x70) { pushv(ea); }
        else if (op == 0x71) { gr[r] = popv(); }
        else if (op == 0x80) { pushv(pr); pr = ea; }
        else if (op == 0x81) {
            if (sp >= MEMSZ) return 0; /* RET at top: end */
            pr = popv();
        }
        else if (op == 0xF0) {
            if (ea == 1 || ea == 2) {
                int lenaddr, buf;
                lenaddr = popv();
                buf = popv();
                if (ea == 1) do_in(buf, lenaddr);
                else do_out(buf, lenaddr);
            } else if (ea == 0) {
                return 0;
            } else {
                seterr("unknown SVC"); return -1;
            }
        }
        else { seterr("bad opcode"); return -1; }
        if (err) return -1;
    }
}
