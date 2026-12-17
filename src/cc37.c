/* cc37.c - CC: unprefixed-instruction decoder
   for write_asm (cc35/cc36, the -S path).  Own
   overlay group (CCF): local a_str, as in cc36. */
#include "cc.h"

static void a_str(char *s)
{
    while (*s) {
        pf_write_putc(*s & 255);
        s++;
    }
}

/* defined in cc35/cc36 (numeric args only) */
void a_num(int n);
void a_hex(int v, int digits);
void a_word(int off);
int code_byte(int off);
void a_reg(int r);
void a_rr(int r);
void a_cc(int c);
void a_alu(int a);
void a_ind_word(int off);
void a_jr_target(int pos, int disp);
static int signed_byte2(int v)
{
    if (v >= 128)
        return v - 256;
    return v;
}

int decode_plain(int pos, int op)
{
    /* unprefixed */
    if (op >= 0x40 && op <= 0x7F) {
        if (op == 0x76) {
            a_str("HALT");
            return 1;
        }
        a_str("LD ");
        a_reg((op >> 3) & 7);
        pf_write_putc(',');
        a_reg(op & 7);
        return 1;
    }
    if (op >= 0x80 && op <= 0xBF) {
        a_alu((op >> 3) & 7);
        a_reg(op & 7);
        return 1;
    }
    if ((op & 0xC7) == 0x04) {
        a_str("INC ");
        a_reg((op >> 3) & 7);
        return 1;
    }
    if ((op & 0xC7) == 0x05) {
        a_str("DEC ");
        a_reg((op >> 3) & 7);
        return 1;
    }
    if ((op & 0xC7) == 0x06) {
        a_str("LD ");
        a_reg((op >> 3) & 7);
        pf_write_putc(',');
        a_hex(code_byte(pos + 1), 2);
        return 2;
    }
    if ((op & 0xCF) == 0x01) {
        a_str("LD ");
        a_rr((op >> 4) & 3);
        pf_write_putc(',');
        a_word(pos + 1);
        return 3;
    }
    if ((op & 0xCF) == 0x03) {
        a_str("INC ");
        a_rr((op >> 4) & 3);
        return 1;
    }
    if ((op & 0xCF) == 0x0B) {
        a_str("DEC ");
        a_rr((op >> 4) & 3);
        return 1;
    }
    if ((op & 0xCF) == 0x09) {
        a_str("ADD HL,");
        a_rr((op >> 4) & 3);
        return 1;
    }
    if ((op & 0xC7) == 0xC0) {
        a_str("RET ");
        a_cc((op >> 3) & 7);
        return 1;
    }
    if ((op & 0xCF) == 0xC1) {
        a_str("POP ");
        if (((op >> 4) & 3) == 3)
            a_str("AF");
        else
            a_rr((op >> 4) & 3);
        return 1;
    }
    if ((op & 0xCF) == 0xC5) {
        a_str("PUSH ");
        if (((op >> 4) & 3) == 3)
            a_str("AF");
        else
            a_rr((op >> 4) & 3);
        return 1;
    }
    if ((op & 0xC7) == 0xC2) {
        a_str("JP ");
        a_cc((op >> 3) & 7);
        pf_write_putc(',');
        a_word(pos + 1);
        return 3;
    }
    if ((op & 0xC7) == 0xC4) {
        a_str("CALL ");
        a_cc((op >> 3) & 7);
        pf_write_putc(',');
        a_word(pos + 1);
        return 3;
    }
    if ((op & 0xC7) == 0xC6) {
        a_alu((op >> 3) & 7);
        a_hex(code_byte(pos + 1), 2);
        return 2;
    }
    if ((op & 0xC7) == 0xC7) {
        a_str("RST ");
        a_hex(op & 0x38, 2);
        return 1;
    }
    if (op == 0x00) { a_str("NOP"); return 1; }
    if (op == 0x02) { a_str("LD (BC),A"); return 1; }
    if (op == 0x12) { a_str("LD (DE),A"); return 1; }
    if (op == 0x0A) { a_str("LD A,(BC)"); return 1; }
    if (op == 0x1A) { a_str("LD A,(DE)"); return 1; }
    if (op == 0x07) { a_str("RLCA"); return 1; }
    if (op == 0x0F) { a_str("RRCA"); return 1; }
    if (op == 0x17) { a_str("RLA"); return 1; }
    if (op == 0x1F) { a_str("RRA"); return 1; }
    if (op == 0x27) { a_str("DAA"); return 1; }
    if (op == 0x2F) { a_str("CPL"); return 1; }
    if (op == 0x37) { a_str("SCF"); return 1; }
    if (op == 0x3F) { a_str("CCF"); return 1; }
    if (op == 0x08) { a_str("EX AF,AF'"); return 1; }
    if (op == 0xD9) { a_str("EXX"); return 1; }
    if (op == 0xEB) { a_str("EX DE,HL"); return 1; }
    if (op == 0xE3) { a_str("EX (SP),HL"); return 1; }
    if (op == 0xF3) { a_str("DI"); return 1; }
    if (op == 0xFB) { a_str("EI"); return 1; }
    if (op == 0xC9) { a_str("RET"); return 1; }
    if (op == 0xE9) { a_str("JP (HL)"); return 1; }
    if (op == 0xF9) { a_str("LD SP,HL"); return 1; }
    if (op == 0x10) {
        a_str("DJNZ ");
        a_jr_target(pos, signed_byte2(code_byte(pos + 1)));
        return 2;
    }
    if (op == 0x18) {
        a_str("JR ");
        a_jr_target(pos, signed_byte2(code_byte(pos + 1)));
        return 2;
    }
    if (op == 0x20 || op == 0x28 || op == 0x30 ||
        op == 0x38) {
        a_str("JR ");
        a_cc((op >> 3) & 3);
        pf_write_putc(',');
        a_jr_target(pos, signed_byte2(code_byte(pos + 1)));
        return 2;
    }
    if (op == 0x22) {
        a_str("LD ");
        a_ind_word(pos + 1);
        a_str(",HL");
        return 3;
    }
    if (op == 0x2A) {
        a_str("LD HL,");
        a_ind_word(pos + 1);
        return 3;
    }
    if (op == 0x32) {
        a_str("LD ");
        a_ind_word(pos + 1);
        a_str(",A");
        return 3;
    }
    if (op == 0x3A) {
        a_str("LD A,");
        a_ind_word(pos + 1);
        return 3;
    }
    if (op == 0xC3) {
        a_str("JP ");
        a_word(pos + 1);
        return 3;
    }
    if (op == 0xCD) {
        a_str("CALL ");
        a_word(pos + 1);
        return 3;
    }
    if (op == 0xD3) {
        a_str("OUT (");
        a_hex(code_byte(pos + 1), 2);
        a_str("),A");
        return 2;
    }
    if (op == 0xDB) {
        a_str("IN A,(");
        a_hex(code_byte(pos + 1), 2);
        pf_write_putc(')');
        return 2;
    }
    a_str("DB ");
    a_hex(op, 2);
    return 1;
}
