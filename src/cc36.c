/* cc36.c - CC: instruction decoder for write_asm
   (cc35, the -S path).  Own overlay group (CCE):
   string literals must be printed by a local
   a_str, never passed across an overlay switch
   (the seat reload would garble the pointer). */
#include "cc.h"

static void a_str(char *s)
{
    while (*s) {
        pf_write_putc(*s & 255);
        s++;
    }
}

/* defined in cc35 (numeric args only: safe) */
void a_num(int n);
void a_hex(int v, int digits);
void a_word(int off);
int code_byte(int off);
int label_off(int lab);
int decode_plain(int pos, int op);

/* ---- instruction decoder ---- */

void a_reg(int r)
{
    if (r == 0) { a_str("B"); return; }
    if (r == 1) { a_str("C"); return; }
    if (r == 2) { a_str("D"); return; }
    if (r == 3) { a_str("E"); return; }
    if (r == 4) { a_str("H"); return; }
    if (r == 5) { a_str("L"); return; }
    if (r == 6) { a_str("(HL)"); return; }
    a_str("A");
}

void a_rr(int r)
{
    if (r == 0) { a_str("BC"); return; }
    if (r == 1) { a_str("DE"); return; }
    if (r == 2) { a_str("HL"); return; }
    a_str("SP");
}

void a_cc(int c)
{
    if (c == 0) { a_str("NZ"); return; }
    if (c == 1) { a_str("Z"); return; }
    if (c == 2) { a_str("NC"); return; }
    if (c == 3) { a_str("C"); return; }
    if (c == 4) { a_str("PO"); return; }
    if (c == 5) { a_str("PE"); return; }
    if (c == 6) { a_str("P"); return; }
    a_str("M");
}

void a_alu(int a)
{
    if (a == 0) { a_str("ADD A,"); return; }
    if (a == 1) { a_str("ADC A,"); return; }
    if (a == 2) { a_str("SUB "); return; }
    if (a == 3) { a_str("SBC A,"); return; }
    if (a == 4) { a_str("AND "); return; }
    if (a == 5) { a_str("XOR "); return; }
    if (a == 6) { a_str("OR "); return; }
    a_str("CP ");
}

void a_ind_word(int off)
{
    pf_write_putc('(');
    a_word(off);
    pf_write_putc(')');
}

/* JR/DJNZ target: label name when a label sits
   exactly there, else $-relative */
void a_jr_target(int pos, int disp)
{
    int target;
    int i;
    target = pos + 2 + disp;
    i = 0;
    while (i < nlabel) {
        if (label_off(i) == target) {
            pf_write_putc('L');
            a_num(i);
            return;
        }
        i++;
    }
    a_str("$");
    if (disp + 1 >= 0) {
        pf_write_putc('+');
        a_num(disp + 1);
    } else
        a_num(disp + 1);
}

static int signed_byte(int v)
{
    if (v >= 128)
        return v - 256;
    return v;
}

/* decode one instruction at pos, print it (no
   trailing newline), return its length.  pfx is
   0, 0xDD or 0xFD already consumed by caller
   through the returned length accounting: this
   function handles prefixes itself. */
int decode(int pos)
{
    int op;
    int op2;
    int pfx;
    int base;
    op = code_byte(pos);
    pfx = 0;
    base = pos;
    if (op == 0xDD || op == 0xFD) {
        pfx = op;
        pos++;
        op = code_byte(pos);
    }
    /* CB-prefixed */
    if (op == 0xCB) {
        int x;
        int y;
        int z;
        if (pfx) {
            /* DD CB d op */
            op2 = code_byte(pos + 2);
            x = op2 >> 6;
            y = (op2 >> 3) & 7;
            a_str(x == 1 ? "BIT " :
                x == 2 ? "RES " : x == 3 ? "SET " :
                "RLC ");
            if (x == 0) {
                if (y == 1) a_str("RRC ");
                if (y == 2) a_str("RL ");
                if (y == 3) a_str("RR ");
                if (y == 4) a_str("SLA ");
                if (y == 5) a_str("SRA ");
                if (y == 7) a_str("SRL ");
            } else {
                a_num(y);
                pf_write_putc(',');
            }
            a_str(pfx == 0xDD ? "(IX" : "(IY");
            if (signed_byte(code_byte(pos + 1)) >= 0)
                pf_write_putc('+');
            a_num(signed_byte(code_byte(pos + 1)));
            pf_write_putc(')');
            return 4;
        }
        op2 = code_byte(pos + 1);
        x = op2 >> 6;
        y = (op2 >> 3) & 7;
        z = op2 & 7;
        if (x == 0) {
            if (y == 0) a_str("RLC ");
            if (y == 1) a_str("RRC ");
            if (y == 2) a_str("RL ");
            if (y == 3) a_str("RR ");
            if (y == 4) a_str("SLA ");
            if (y == 5) a_str("SRA ");
            if (y == 6) {
                /* SLL: no NEWASM mnemonic */
                a_str("DB ");
                a_hex(0xCB, 2);
                pf_write_putc(',');
                a_hex(op2, 2);
                return 2;
            }
            if (y == 7) a_str("SRL ");
        } else {
            a_str(x == 1 ? "BIT " :
                x == 2 ? "RES " : "SET ");
            a_num(y);
            pf_write_putc(',');
        }
        a_reg(z);
        return 2;
    }
    /* ED-prefixed */
    if (op == 0xED && !pfx) {
        op2 = code_byte(pos + 1);
        if ((op2 & 0xCF) == 0x4B) {
            a_str("LD ");
            a_rr((op2 >> 4) & 3);
            pf_write_putc(',');
            a_ind_word(pos + 2);
            return 4;
        }
        if ((op2 & 0xCF) == 0x43) {
            a_str("LD ");
            a_ind_word(pos + 2);
            pf_write_putc(',');
            a_rr((op2 >> 4) & 3);
            return 4;
        }
        if ((op2 & 0xCF) == 0x42) {
            a_str("SBC HL,");
            a_rr((op2 >> 4) & 3);
            return 2;
        }
        if ((op2 & 0xCF) == 0x4A) {
            a_str("ADC HL,");
            a_rr((op2 >> 4) & 3);
            return 2;
        }
        if ((op2 & 0xC7) == 0x40) {
            a_str("IN ");
            a_reg((op2 >> 3) & 7);
            a_str(",(C)");
            return 2;
        }
        if ((op2 & 0xC7) == 0x41) {
            a_str("OUT (C),");
            a_reg((op2 >> 3) & 7);
            return 2;
        }
        if (op2 == 0x44) { a_str("NEG"); return 2; }
        if (op2 == 0x45) { a_str("RETN"); return 2; }
        if (op2 == 0x4D) { a_str("RETI"); return 2; }
        if (op2 == 0x46) { a_str("IM 0"); return 2; }
        if (op2 == 0x56) { a_str("IM 1"); return 2; }
        if (op2 == 0x5E) { a_str("IM 2"); return 2; }
        if (op2 == 0x47) { a_str("LD I,A"); return 2; }
        if (op2 == 0x4F) { a_str("LD R,A"); return 2; }
        if (op2 == 0x57) { a_str("LD A,I"); return 2; }
        if (op2 == 0x5F) { a_str("LD A,R"); return 2; }
        if (op2 == 0x67) { a_str("RRD"); return 2; }
        if (op2 == 0x6F) { a_str("RLD"); return 2; }
        if (op2 >= 0xA0 && op2 <= 0xBB) {
            if (op2 == 0xA0) a_str("LDI");
            if (op2 == 0xA1) a_str("CPI");
            if (op2 == 0xA2) a_str("INI");
            if (op2 == 0xA3) a_str("OUTI");
            if (op2 == 0xA8) a_str("LDD");
            if (op2 == 0xA9) a_str("CPD");
            if (op2 == 0xAA) a_str("IND");
            if (op2 == 0xAB) a_str("OUTD");
            if (op2 == 0xB0) a_str("LDIR");
            if (op2 == 0xB1) a_str("CPIR");
            if (op2 == 0xB2) a_str("INIR");
            if (op2 == 0xB3) a_str("OTIR");
            if (op2 == 0xB8) a_str("LDDR");
            if (op2 == 0xB9) a_str("CPDR");
            if (op2 == 0xBA) a_str("INDR");
            if (op2 == 0xBB) a_str("OTDR");
            return 2;
        }
        a_str("DB ");
        a_hex(0xED, 2);
        pf_write_putc(',');
        a_hex(op2, 2);
        return 2;
    }
    if (pfx) {
        char *ix;
        ix = pfx == 0xDD ? "IX" : "IY";
        if (op == 0x21) {
            a_str("LD ");
            a_str(ix);
            pf_write_putc(',');
            a_word(pos + 1);
            return 4;
        }
        if (op == 0x2A) {
            a_str("LD ");
            a_str(ix);
            pf_write_putc(',');
            a_ind_word(pos + 1);
            return 4;
        }
        if (op == 0x22) {
            a_str("LD ");
            a_ind_word(pos + 1);
            pf_write_putc(',');
            a_str(ix);
            return 4;
        }
        if (op == 0xE1 || op == 0xE5) {
            a_str(op == 0xE1 ? "POP " : "PUSH ");
            a_str(ix);
            return 2;
        }
        if (op == 0xE3) {
            a_str("EX (SP),");
            a_str(ix);
            return 2;
        }
        if (op == 0xE9) {
            a_str("JP (");
            a_str(ix);
            pf_write_putc(')');
            return 2;
        }
        if (op == 0xF9) {
            a_str("LD SP,");
            a_str(ix);
            return 2;
        }
        if (op == 0x23 || op == 0x2B) {
            a_str(op == 0x23 ? "INC " : "DEC ");
            a_str(ix);
            return 2;
        }
        if ((op & 0xCF) == 0x09) {
            a_str("ADD ");
            a_str(ix);
            pf_write_putc(',');
            if (((op >> 4) & 3) == 2)
                a_str(ix);
            else
                a_rr((op >> 4) & 3);
            return 2;
        }
        if (op == 0x34 || op == 0x35) {
            a_str(op == 0x34 ? "INC (" : "DEC (");
            a_str(ix);
            if (signed_byte(code_byte(pos + 1)) >= 0)
                pf_write_putc('+');
            a_num(signed_byte(code_byte(pos + 1)));
            pf_write_putc(')');
            return 3;
        }
        if (op == 0x36) {
            a_str("LD (");
            a_str(ix);
            if (signed_byte(code_byte(pos + 1)) >= 0)
                pf_write_putc('+');
            a_num(signed_byte(code_byte(pos + 1)));
            a_str("),");
            a_hex(code_byte(pos + 2), 2);
            return 4;
        }
        if (op >= 0x40 && op <= 0x7F && op != 0x76) {
            int dst;
            int src;
            dst = (op >> 3) & 7;
            src = op & 7;
            a_str("LD ");
            if (dst == 6) {
                pf_write_putc('(');
                a_str(ix);
                if (signed_byte(code_byte(pos + 1)) >= 0)
                    pf_write_putc('+');
                a_num(signed_byte(code_byte(pos + 1)));
                a_str("),");
                a_reg(src);
            } else {
                a_reg(dst);
                a_str(",(");
                a_str(ix);
                if (signed_byte(code_byte(pos + 1)) >= 0)
                    pf_write_putc('+');
                a_num(signed_byte(code_byte(pos + 1)));
                pf_write_putc(')');
            }
            return 3;
        }
        if (op >= 0x80 && op <= 0xBF && (op & 7) == 6) {
            a_alu((op >> 3) & 7);
            pf_write_putc('(');
            a_str(ix);
            if (signed_byte(code_byte(pos + 1)) >= 0)
                pf_write_putc('+');
            a_num(signed_byte(code_byte(pos + 1)));
            pf_write_putc(')');
            return 3;
        }
        /* undocumented IXH/IXL form: keep the bytes */
        a_str("DB ");
        a_hex(pfx, 2);
        pf_write_putc(',');
        a_hex(op, 2);
        return 2;
    }
    return decode_plain(pos, op);
}
