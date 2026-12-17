/* cc35.c - CC: write_asm (the -S path).
   Disassembles the generated code image back to
   NEWASM source text (.z80) with labels and
   EXT/PUB declarations, so the output can be
   hand-edited and re-assembled by NEWASM into a
   TOSOBJ module for TLINK.  The byte image,
   symbols and relocations are exactly the ones
   write_object (cc34) would emit; only the
   presentation differs.  Inline argument bytes
   after CALLs to runtime helpers (kind-73 reloc
   marks, plus the DW frame size after __enter)
   are emitted as DB/DW, never decoded as code. */
#include "cc.h"

/* defined in other TUs (resident ones only, plus
   pf_write_* from the platform layer) */
void error_id(char *msg, char *id);
int bget16(int region, int idx);
void bput16(int region, int idx, int v);
void pool_copy(int off, char *dst);
int label_off(int lab);
int str_eq(char *a, char *b);

/* sorted label/symbol id lists live in the dead
   PP region: labels at byte 0 (2 bytes each,
   <= 1024), symbols at byte 4096 (<= 320) */
/* Walk state lives in the dead PP region, not in
   overlay globals: an overlay reload reinitialises
   this TU's data segment, so globals would reset
   at the first decode() switch.  Slots: 8192
   nlab_sorted, 8194 nsym_sorted, 8196 lab_ptr,
   8198 sym_ptr, 8200 rel_hint. */
#define NLAB_S bget16(RG_PP, 8192)
#define NSYM_S bget16(RG_PP, 8194)
#define LAB_PTR bget16(RG_PP, 8196)
#define SYM_PTR bget16(RG_PP, 8198)

void a_str(char *s)
{
    while (*s) {
        pf_write_putc(*s & 255);
        s++;
    }
}

void a_num(int n)
{
    char buf[8];
    int i;
    int neg;
    neg = 0;
    if (n < 0) {
        neg = 1;
        n = -n;
    }
    i = 0;
    if (n == 0)
        buf[i++] = '0';
    while (n > 0) {
        buf[i++] = '0' + n % 10;
        n = n / 10;
    }
    if (neg)
        pf_write_putc('-');
    while (i > 0) {
        i--;
        pf_write_putc(buf[i]);
    }
}

void a_hex(int v, int digits)
{
    char *d;
    int i;
    d = "0123456789ABCDEF";
    a_str("0x");
    i = digits - 1;
    while (i >= 0) {
        pf_write_putc(d[(v >> (i * 4)) & 15]);
        i--;
    }
}

static int sym_val2(int s)
{
    if (sym_kind[s] == SY_FUNC)
        return sym_off[s];
    if (sym_flags[s] & SF_BSS)
        return code_len + data_len + (-sym_off[s] - 1);
    return code_len + sym_off[s];
}

static int sym_defined(int s)
{
    return (sym_kind[s] == SY_FUNC ||
        sym_kind[s] == SY_GLOBAL) &&
        (sym_flags[s] & SF_DEFINED);
}

/* symbol name exactly as write_object spells it */
static void a_sym_name(int s)
{
    char name[64];
    int i;
    pool_copy(sym_name[s], name);
    if (sym_flags[s] & SF_STATIC) {
        pf_write_putc('S');
        a_num(sym_name[s]);
        pf_write_putc('_');
        i = 0;
        while (name[i] && i < 12) {
            pf_write_putc(name[i]);
            i++;
        }
    } else {
        i = 0;
        while (name[i] && i < 18) {
            pf_write_putc(name[i]);
            i++;
        }
    }
}

/* one reloc record field, sign-extended */
int rel_field(int idx, int off)
{
    int v;
    v = bget16(RG_RELOC, idx * 8 + off);
    if (v >= 32768)
        v -= 65536;
    return v;
}

/* find a kind-65 (code A16) reloc at code offset
   off; returns its index or -1.  Searches from a
   hint because callers walk offsets in order. */
int rel_at(int off)
{
    int i;
    int n;
    i = bget16(RG_PP, 8200);
    n = 0;
    while (n < nreloc) {
        if (big_get(RG_RELOC, i * 8 + 6) == 65 &&
            rel_field(i, 0) == off) {
            bput16(RG_PP, 8200, i);
            return i;
        }
        i++;
        if (i >= nreloc)
            i = 0;
        n++;
    }
    return -1;
}

static int rel73_at(int off)
{
    int i;
    i = 0;
    while (i < nreloc) {
        if (big_get(RG_RELOC, i * 8 + 6) == 73 &&
            rel_field(i, 0) == off)
            return 1;
        i++;
    }
    return 0;
}

/* print "sym", "sym+add" or "sym-add" for reloc
   record idx (kind 65 or 68) */
void a_rel_expr(int idx)
{
    int rsym;
    int radd;
    int rflags;
    rsym = rel_field(idx, 2);
    radd = rel_field(idx, 4);
    rflags = big_get(RG_RELOC, idx * 8 + 7);
    if (rsym == -10000) {
        a_str("Ldata");
        if (radd < 0)
            radd = data_len + (-radd - 1);
    } else if (rsym < 0) {
        pf_write_putc('L');
        a_num(-rsym - 1);
    } else {
        char name[64];
        int j;
        pool_copy(rsym - 10000, name);
        if (rflags & 1) {
            pf_write_putc('S');
            a_num(rsym - 10000);
            pf_write_putc('_');
            j = 0;
            while (name[j] && j < 12) {
                pf_write_putc(name[j]);
                j++;
            }
        } else {
            j = 0;
            while (name[j] && j < 18) {
                pf_write_putc(name[j]);
                j++;
            }
        }
    }
    if (radd > 0) {
        pf_write_putc('+');
        a_num(radd);
    } else if (radd < 0) {
        a_num(radd);
    }
}

/* word operand at code offset off: reloc symbol
   expression when one is recorded there, else the
   literal word */
void a_word(int off)
{
    int idx;
    idx = rel_at(off);
    if (idx >= 0)
        a_rel_expr(idx);
    else
        a_hex(big_get(RG_CODE, off) |
            (big_get(RG_CODE, off + 1) << 8), 4);
}

int code_byte(int off)
{
    return big_get(RG_CODE, off);
}

/* ---- sorted label/symbol walks ---- */

static void sort_lists(void)
{
    int i;
    int j;
    int nlab_sorted;
    int nsym_sorted;
    nlab_sorted = 0;
    i = 0;
    while (i < nlabel) {
        if (label_off(i) != -1) {
            j = nlab_sorted;
            while (j > 0 &&
                label_off(bget16(RG_PP, (j - 1) * 2)) >
                label_off(i)) {
                bput16(RG_PP, j * 2,
                    bget16(RG_PP, (j - 1) * 2));
                j--;
            }
            bput16(RG_PP, j * 2, i);
            nlab_sorted++;
        }
        i++;
    }
    nsym_sorted = 0;
    i = 0;
    while (i < nsym) {
        if (sym_defined(i)) {
            j = nsym_sorted;
            while (j > 0 &&
                sym_val2(bget16(RG_PP,
                    4096 + (j - 1) * 2)) > sym_val2(i)) {
                bput16(RG_PP, 4096 + j * 2,
                    bget16(RG_PP, 4096 + (j - 1) * 2));
                j--;
            }
            bput16(RG_PP, 4096 + j * 2, i);
            nsym_sorted++;
        }
        i++;
    }
    bput16(RG_PP, 8192, nlab_sorted);
    bput16(RG_PP, 8194, nsym_sorted);
    bput16(RG_PP, 8196, 0);
    bput16(RG_PP, 8198, 0);
    bput16(RG_PP, 8200, 0);
}

/* next offset that carries a label or symbol,
   or -1; used to split DB/DS runs */
static int next_mark(int pos)
{
    int best;
    int v;
    best = -1;
    if (LAB_PTR < NLAB_S) {
        v = label_off(bget16(RG_PP, LAB_PTR * 2));
        if (v > pos)
            best = v;
    }
    if (SYM_PTR < NSYM_S) {
        v = sym_val2(bget16(RG_PP, 4096 + SYM_PTR * 2));
        if (v > pos && (best < 0 || v < best))
            best = v;
    }
    return best;
}

/* emit label definitions for everything defined
   exactly at pos (labels first, then symbols) */
static void emit_marks(int pos)
{
    int id;
    while (LAB_PTR < NLAB_S &&
        label_off(bget16(RG_PP, LAB_PTR * 2)) == pos) {
        id = bget16(RG_PP, LAB_PTR * 2);
        pf_write_putc('L');
        a_num(id);
        a_str(":\n");
        bput16(RG_PP, 8196, LAB_PTR + 1);
    }
    while (SYM_PTR < NSYM_S &&
        sym_val2(bget16(RG_PP, 4096 + SYM_PTR * 2)) ==
        pos) {
        id = bget16(RG_PP, 4096 + SYM_PTR * 2);
        a_sym_name(id);
        a_str(":\n");
        bput16(RG_PP, 8198, SYM_PTR + 1);
    }
}


/* is the CALL at pos a call to __enter (whose DW
   frame size follows unmarked)? */
static int is_enter_call(int pos)
{
    int idx;
    char name[64];
    if (code_byte(pos) != 0xCD)
        return 0;
    idx = rel_at(pos + 1);
    if (idx < 0)
        return 0;
    if (rel_field(idx, 2) < 10000)
        return 0;
    pool_copy(rel_field(idx, 2) - 10000, name);
    return str_eq(name, "__enter");
}

int decode(int pos);

void write_asm(char *outname)
{
    int pos;
    int i;
    int total;
    total = code_len + data_len + bss_len;
    if (pf_write_open(outname) != 0) {
        error_id("cannot write ", outname);
        return;
    }
    sort_lists();
    bput16(RG_PP, 8200, 0);
    a_str("; ");
    a_str(mod_name);
    a_str(" - CC -S output; assemble with NEWASM\n");
    a_str("        TOSOBJ\n");
    /* EXT: named reloc symbols not defined here */
    i = 0;
    while (i < nreloc) {
        int kind;
        int rsym;
        kind = big_get(RG_RELOC, i * 8 + 6);
        rsym = rel_field(i, 2);
        if ((kind == 65 || kind == 68) &&
            rsym >= 10000 &&
            !(big_get(RG_RELOC, i * 8 + 7) & 1)) {
            int j;
            int seen;
            int defined;
            seen = 0;
            j = 0;
            while (j < i && !seen) {
                if (rel_field(j, 2) == rsym &&
                    (big_get(RG_RELOC, j * 8 + 6) == 65 ||
                    big_get(RG_RELOC, j * 8 + 6) == 68))
                    seen = 1;
                j++;
            }
            defined = 0;
            j = 0;
            while (j < nsym && !defined) {
                if (sym_defined(j) &&
                    sym_name[j] == rsym - 10000)
                    defined = 1;
                j++;
            }
            if (!seen && !defined) {
                char name[64];
                int k;
                pool_copy(rsym - 10000, name);
                a_str("        EXT     ");
                k = 0;
                while (name[k] && k < 18) {
                    pf_write_putc(name[k]);
                    k++;
                }
                a_str("\n");
            }
        }
        i++;
    }
    /* PUB: defined non-static functions/globals */
    i = 0;
    while (i < nsym) {
        if (sym_defined(i) &&
            !(sym_flags[i] & SF_STATIC)) {
            a_str("        PUB     ");
            a_sym_name(i);
            a_str("\n");
        }
        i++;
    }
    /* code */
    pos = 0;
    while (pos < code_len) {
        int len;
        emit_marks(pos);
        if (rel73_at(pos)) {
            /* inline helper argument bytes */
            a_str("        DB      ");
            len = 0;
            while (pos < code_len && rel73_at(pos) &&
                len < 8) {
                if (len > 0)
                    pf_write_putc(',');
                a_hex(code_byte(pos), 2);
                pos++;
                len++;
                if (next_mark(pos) == pos)
                    break;
            }
            a_str("\n");
            continue;
        }
        a_str("        ");
        len = decode(pos);
        a_str("\n");
        if (is_enter_call(pos)) {
            pos += len;
            emit_marks(pos);
            a_str("        DW      ");
            a_num(code_byte(pos) |
                (code_byte(pos + 1) << 8));
            a_str("\n");
            pos += 2;
        } else
            pos += len;
    }
    emit_marks(code_len);
    a_str("Ldata:\n");
    /* data */
    pos = code_len;
    while (pos < code_len + data_len) {
        int idx;
        emit_marks(pos);
        idx = -1;
        i = 0;
        while (i < nreloc && idx < 0) {
            if (big_get(RG_RELOC, i * 8 + 6) == 68 &&
                code_len + (-rel_field(i, 0) - 1) == pos)
                idx = i;
            i++;
        }
        if (idx >= 0) {
            a_str("        DW      ");
            a_rel_expr(idx);
            a_str("\n");
            pos += 2;
        } else {
            int n;
            int mark;
            a_str("        DB      ");
            n = 0;
            while (pos < code_len + data_len && n < 8) {
                if (n > 0) {
                    mark = next_mark(pos);
                    if (mark == pos)
                        break;
                    pf_write_putc(',');
                }
                a_hex(big_get(RG_DATA, pos - code_len), 2);
                pos++;
                n++;
            }
            a_str("\n");
        }
    }
    /* bss: DS runs between symbol marks */
    pos = code_len + data_len;
    while (pos < total) {
        int mark;
        int run;
        emit_marks(pos);
        mark = next_mark(pos);
        if (mark < 0 || mark > total)
            mark = total;
        run = mark - pos;
        if (run > 0) {
            a_str("        DS      ");
            a_num(run);
            a_str("\n");
            pos = mark;
        }
    }
    emit_marks(total);
    a_str("        END\n");
    pf_write_close();
}
