/* cc33.c - CC: peephole_pair, peephole */
#include "cc.h"

/* defined in other TUs (or below) */
int bget16(int region, int idx);
void bput16(int region, int idx, int v);
int label_off(int lab);
int insn_len(int p);
int label_at(int pos);
void peephole_remap(int w, int ndel, int njr);

/* peephole push/pop and ex de,hl pair test:
   returns 2 when the pair at r cancels. */
int peephole_pair(int r, int op)
{
    int op2;
    if (r + 1 >= code_len || label_at(r + 1))
        return 0;
    op2 = big_get(RG_CODE, r + 1);
    if ((op == 0xE5 && op2 == 0xE1) ||
        (op == 0xD5 && op2 == 0xD1) ||
        (op == 0xC5 && op2 == 0xC1) ||
        (op == 0xEB && op2 == 0xEB) ||
        (op == 0x23 && op2 == 0x2B) ||
        (op == 0x2B && op2 == 0x23)) {
        return 2;

    }
    return 0;
}

/* Final peephole over the whole code image:
   forward jp/jp-cc to a label within jr range
   becomes jr (one byte shorter), a jump to the
   next instruction is deleted, and push/pop,
   ex de,hl pairs cancel. Deletion points are
   recorded in the (now dead) PP region so label
   and function offsets can be remapped. */
void peephole(void)
{
    int r;
    int w;
    int ri;
    int ndel;
    int shift;
    int njr;
    r = 0;
    w = 0;
    ri = 0;
    ndel = 0;
    shift = 0;
    njr = 0;
    while (r < code_len) {
        int len;
        int op;
        int del;
        int jr_op;
        int disp;
        int jr_target;
        len = insn_len(r);
        op = big_get(RG_CODE, r);
        del = 0;
        jr_op = 0;
        disp = 0;
        /* advance reloc pointer to this instruction */
        while (ri < nreloc) {
            int roff;
            roff = bget16(RG_RELOC, ri * 8);
            if (roff >= 32768)
                roff -= 65536;
            if ((big_get(RG_RELOC, ri * 8 + 6) == 65 ||
                big_get(RG_RELOC, ri * 8 + 6) == 73) &&
                roff >= r)
                break;
            ri++;
        }
        if (op == 0xCD) {
            int k;
            k = ri + 1;
            while (k < nreloc &&
                bget16(RG_RELOC, k * 8) == r + len &&
                (big_get(RG_RELOC, k * 8 + 6) == 73 ||
                big_get(RG_RELOC, k * 8 + 6) == 65)) {
                if (big_get(RG_RELOC, k * 8 + 6) == 73)
                    len++;
                else
                    len += 2;
                k++;
            }
        }
        if (len == 3 && ri < nreloc &&
            bget16(RG_RELOC, ri * 8) == r + 1) {
            int rsym;
            rsym = bget16(RG_RELOC, ri * 8 + 2);
            if (rsym >= 32768)
                rsym -= 65536;
            if (rsym < 0 && rsym > -10000) {
                int target;
                target = label_off(-rsym - 1);
                if (target == r + 3 &&
                    (op == 0xC3 || op == 0xC2 ||
                    op == 0xCA || op == 0xD2 ||
                    op == 0xDA)) {
                    del = 3;
                } else if (target > r) {
                    disp = target - shift - (w + 2);
                    if (op == 0xC3)
                        jr_op = 0x18;
                    else if (op == 0xC2)
                        jr_op = 0x20;
                    else if (op == 0xCA)
                        jr_op = 0x28;
                    else if (op == 0xD2)
                        jr_op = 0x30;
                    else if (op == 0xDA)
                        jr_op = 0x38;
                    if (jr_op && disp >= -100 &&
                        disp <= 127) {
                        del = 1;
                        jr_target = target;
                    }
                    else
                        jr_op = 0;
                }
            }
        }
        if (!del && peephole_pair(r, op)) {
            del = 2;
            len = 2;
        }
        if (del) {
            bput16(RG_PP, ndel * 2, r);
            bput16(RG_PP, 8192 + ndel * 2, del);
            ndel++;
            shift += del;
            if (jr_op) {
                /* displacement patched after the pass:
                   deletions between here and the target
                   shrink it further */
                big_put(RG_CODE, w, jr_op);
                big_put(RG_CODE, w + 1, 0);
                bput16(RG_PP, 12288 + njr * 4, w);
                bput16(RG_PP, 12288 + njr * 4 + 2,
                    jr_target);
                njr++;
                w += 2;
            }
            /* kill relocs inside the deleted span;
               shift relocs inside a kept jr span */
            while (ri < nreloc) {
                int roff;
                roff = bget16(RG_RELOC, ri * 8);
                if (roff >= 32768)
                    roff -= 65536;
                if ((big_get(RG_RELOC, ri * 8 + 6) != 65 &&
                    big_get(RG_RELOC, ri * 8 + 6) != 73) ||
                    roff >= r + len)
                    break;
                big_put(RG_RELOC, ri * 8 + 6, 0);
                ri++;
            }
            r += len;
            continue;
        }
        if (len == 2 && (op == 0x18 || op == 0x20 ||
            op == 0x28 || op == 0x30 || op == 0x38 ||
            op == 0x10)) {
            /* existing jr: deletions between here and
               its target change the displacement */
            int disp2;
            disp2 = big_get(RG_CODE, r + 1);
            if (disp2 >= 128)
                disp2 -= 256;
            bput16(RG_PP, 12288 + njr * 4, w);
            bput16(RG_PP, 12288 + njr * 4 + 2,
                r + 2 + disp2);
            njr++;
        }
        {
            int i;
            i = 0;
            while (i < len) {
                big_put(RG_CODE, w + i,
                    big_get(RG_CODE, r + i));
                i++;
            }
            while (ri < nreloc) {
                int roff;
                roff = bget16(RG_RELOC, ri * 8);
                if (roff >= 32768)
                    roff -= 65536;
                if ((big_get(RG_RELOC, ri * 8 + 6) != 65 &&
                    big_get(RG_RELOC, ri * 8 + 6) != 73) ||
                    roff >= r + len)
                    break;
                bput16(RG_RELOC, ri * 8, roff - shift);
                ri++;
            }
            w += len;
            r += len;
        }
    }
    if (!ndel)
        return;
    peephole_remap(w, ndel, njr);
}

