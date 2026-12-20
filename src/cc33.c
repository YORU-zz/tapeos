/* cc33.c - CC: peephole (helpers resident) */
#include "cc.h"

/* defined in other TUs (or below) */
int bget16(int region, int idx);
void bput16(int region, int idx, int v);
int label_off(int lab);
int insn_len(int p);
int label_at(int pos);
void peephole_remap(int w, int ndel, int njr);
int peephole_pair(int r, int op);
int thread_target(int target);
int ret_op_for(int op);
int label_index_at(int pos);
int func_at(int pos);
int peephole_invert(int r, int op, int ri,
    int shift, int w);
int peephole_enter0(int r, int op, int len,
    int ri);
int enter_reloc_at(int r, int ri);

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
    int ext;
    int dead;
    int was_dead;
    r = 0;
    w = 0;
    ri = 0;
    ndel = 0;
    shift = 0;
    njr = 0;
    /* extended peephole: -O2 and -Os share the
       size-reducing transforms; -Os adds no
       inlining on top */
    ext = opt_level >= 2 || opt_size;
    dead = 0;
    while (r < code_len) {
        int len;
        int op;
        int del;
        int jr_op;
        int disp;
        int jr_target;
        int ret_op;
        len = insn_len(r);
        op = big_get(RG_CODE, r);
        del = 0;
        jr_op = 0;
        disp = 0;
        ret_op = 0;
        pp_nsubst = 0;
        was_dead = dead && !label_at(r) &&
            !func_at(r);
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
        if (op == 0xCD && enter_reloc_at(r, ri)) {
            len = 5;
        } else if (op == 0xCD) {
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
                if (ext &&
                    ret_op_for(op) && target >= 0) {
                    int fin;
                    fin = thread_target(target);
                    if (fin >= 0 && fin < code_len &&
                        fin != r + 3 &&
                        big_get(RG_CODE, fin) ==
                        0xC9) {
                        ret_op = ret_op_for(op);
                        del = 2;
                    } else if (fin != target) {
                        /* thread, then let the
                           jr conversion below see
                           the final target; if it
                           stays a jp, retarget the
                           reloc to a label there */
                        int li;
                        li = label_index_at(fin);
                        disp = fin - shift -
                            (w + 2);
                        if (li >= 0 ||
                            (fin > r &&
                            disp >= -100 &&
                            disp <= 127)) {
                            target = fin;
                            if (li >= 0)
                                bput16(RG_RELOC,
                                    ri * 8 + 2,
                                    -li - 1);
                        }
                    }
                }
                if (!del && target == r + 3 &&
                    (op == 0xC3 || op == 0xC2 ||
                    op == 0xCA || op == 0xD2 ||
                    op == 0xDA ||
                    (ext &&
                    ret_op_for(op)))) {
                    del = 3;
                } else if (!del && target > r) {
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
        if (!del && ext && len == 2 &&
            ret_op_for(op) && op < 0x40) {
            /* jr/jr-cc: to next, to ret, threaded */
            int d2;
            int tgt;
            int fin;
            d2 = big_get(RG_CODE, r + 1);
            if (d2 >= 128)
                d2 -= 256;
            tgt = r + 2 + d2;
            fin = thread_target(tgt);
            if (fin == r + 2)
                del = 2;
            else if (fin >= 0 && fin < code_len &&
                big_get(RG_CODE, fin) == 0xC9) {
                ret_op = ret_op_for(op);
                del = 1;
            } else if (fin != tgt &&
                fin - shift - (w + 2) >= -100 &&
                fin - shift - (w + 2) <= 127) {
                /* keep the jr, patch its target
                   through the njr table below by
                   rewriting the displacement to
                   the threaded target first */
                big_put(RG_CODE, r + 1,
                    (fin - (r + 2)) & 255);
            }
        }
        if (!del && ext && dead &&
            !label_at(r) && !func_at(r)) {
            /* unreachable after an unconditional
               jump/return, up to the next label
               or function entry */
            del = len;
        }
        if (!del && ext) {
            int inv;
            inv = peephole_invert(r, op, ri,
                shift, w);
            if (inv) {
                jr_op = inv;
                jr_target = pp_jr_target;
                len = pp_span;
                del = len - 2;
            } else {
                del = peephole_enter0(r, op, len,
                    ri);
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
            if (ret_op) {
                big_put(RG_CODE, w, ret_op);
                w++;
            }
            if (pp_nsubst) {
                int i2;
                i2 = 0;
                while (i2 < pp_nsubst) {
                    big_put(RG_CODE, w + i2,
                        pp_subst[i2]);
                    i2++;
                }
                w += pp_nsubst;
            }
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
                if (pp_nsubst && roff == r + 1) {
                    /* substitution keeps its call
                       reloc, shifted */
                    bput16(RG_RELOC, ri * 8,
                        roff - shift + del);
                } else
                    big_put(RG_RELOC, ri * 8 + 6, 0);
                ri++;
            }
            /* unreachable stays unreachable; a
               converted unconditional jr/ret makes
               the fallthrough dead too */
            dead = was_dead || jr_op == 0x18 ||
                ret_op == 0xC9;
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
        /* jp (ix) check reads the copied bytes at
           w: the in-place compaction has already
           overwritten the original position */
        dead = op == 0xC9 || op == 0xC3 ||
            op == 0x18 || op == 0xE9 ||
            (op == 0xDD &&
            big_get(RG_CODE, w - len + 1) == 0xE9);
    }
    if (!ndel && !ext)
        return;
    peephole_remap(w, ndel, njr);
}

