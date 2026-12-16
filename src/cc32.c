/* cc32.c - CC: insn_len, label_at, peephole_remap */
#include "cc.h"

/* defined in other TUs (or below) */
int bget16(int region, int idx);
void bput16(int region, int idx, int v);
int label_off(int lab);

int insn_len(int p)
{
    int op;
    int op2;
    op = big_get(RG_CODE, p);
    if (op == 0xDD || op == 0xFD) {
        op2 = big_get(RG_CODE, p + 1);
        if (op2 == 0x21)
            return 4;
        if (op2 == 0x36)
            return 4;
        if (op2 == 0xE1 || op2 == 0xE5 ||
            op2 == 0xE9 || op2 == 0xF9)
            return 2;
        return 3;
    }
    if (op == 0xED) {
        op2 = big_get(RG_CODE, p + 1);
        if (op2 == 0x4B || op2 == 0x43 ||
            op2 == 0x5B || op2 == 0x53 ||
            op2 == 0x6B || op2 == 0x63 ||
            op2 == 0x7B || op2 == 0x73)
            return 4;
        return 2;
    }
    if (op == 0xCB)
        return 2;
    if (op == 0x06 || op == 0x0E || op == 0x16 ||
        op == 0x1E || op == 0x26 || op == 0x2E ||
        op == 0x36 || op == 0x3E || op == 0xC6 ||
        op == 0xCE || op == 0xD6 || op == 0xDE ||
        op == 0xE6 || op == 0xEE || op == 0xF6 ||
        op == 0xFE || op == 0x10 || op == 0x18 ||
        op == 0x20 || op == 0x28 || op == 0x30 ||
        op == 0x38)
        return 2;
    if (op == 0x01 || op == 0x11 || op == 0x21 ||
        op == 0x31 || op == 0x22 || op == 0x2A ||
        op == 0x32 || op == 0x3A || op == 0xC3 ||
        op == 0xC2 || op == 0xCA || op == 0xD2 ||
        op == 0xDA || op == 0xE2 || op == 0xEA ||
        op == 0xF2 || op == 0xFA || op == 0xCD ||
        op == 0xC4 || op == 0xCC || op == 0xD4 ||
        op == 0xDC || op == 0xE4 || op == 0xEC ||
        op == 0xF4 || op == 0xFC)
        return 3;
    return 1;
}

int label_at(int pos)
{
    int i;
    i = 0;
    while (i < nlabel) {
        if (label_off(i) == pos)
            return 1;
        i++;
    }
    return 0;
}

/* peephole second half: patch jr displacements
   and remap label/function offsets after the
   deletions recorded in the PP region. */
void peephole_remap(int w, int ndel, int njr)
{
    int i;
    int wpos;
    int target;
    int j;
    int sub;
    int pos;
    code_len = w;
    i = 0;
    while (i < njr) {
        wpos = bget16(RG_PP, 12288 + i * 4);
        target = bget16(RG_PP, 12288 + i * 4 + 2);
        sub = 0;
        j = 0;
        while (j < ndel) {
            if (bget16(RG_PP, j * 2) < target)
                sub += bget16(RG_PP, 8192 + j * 2);
            j++;
        }
        big_put(RG_CODE, wpos + 1,
            (target - sub - (wpos + 2)) & 255);
        i++;
    }
    i = 0;
    while (i < nlabel) {
        pos = label_off(i);
        if (pos != -1) {
            sub = 0;
            j = 0;
            while (j < ndel) {
                if (bget16(RG_PP, j * 2) < pos)
                    sub += bget16(RG_PP, 8192 + j * 2);
                j++;
            }
            bput16(RG_LABEL, i * 4, pos - sub);
        }
        i++;
    }
    i = 0;
    while (i < nsym) {
        if (sym_kind[i] == SY_FUNC &&
            (sym_flags[i] & SF_DEFINED)) {
            pos = sym_off[i];
            sub = 0;
            j = 0;
            while (j < ndel) {
                if (bget16(RG_PP, j * 2) < pos)
                    sub += bget16(RG_PP, 8192 + j * 2);
                j++;
            }
            sym_off[i] = pos - sub;
        }
        i++;
    }
}
