/* cc04.c - CC: next_tok, accept, expect, tok_is, str_eq, str_len,
   str_copy, peephole helpers (resident; see below).
   (find_macro/pp_putc/pp_puts moved to CPP's
   cpp00.c when the preprocessor split out.) */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int pool_eq(int off, char *s);
int pp_getc(void);
int pp_peek(void);
int is_alpha(int c);
int is_digit(int c);
int is_alnum(int c);
int hex_val(int c);
int escape_val(void);
void scan_number(int dot);
int bget16(int region, int idx);
void bput16(int region, int idx, int v);
int pool_add(char *s);
int label_at(int pos);
int label_off(int lab);

void next_tok(void)
{
    int c;
    int i;
    int v;
    if (err_count >= 20) {
        tok = TK_EOF;
        return;
    }
    c = pp_peek();
    while (c == 32 || c == 9 || c == 13 || c == 10 || c == 12) {
        pp_getc();
        c = pp_peek();
    }
    tok_line = cur_line;
    tok_pos = pp_pos;
    tok_isfloat = 0;
    if (tok_limit > 0 && pp_pos >= tok_limit) {
        tok = TK_EOF;
        return;
    }
    if (c < 0) {
        tok = TK_EOF;
        return;
    }
    if (is_alpha(c)) {
        i = 0;
        while (is_alnum(pp_peek())) {
            if (i < 63)
                tok_id[i++] = pp_getc();
            else
                pp_getc();
        }
        tok_id[i] = 0;
        tok = TK_ID;
        return;
    }
    if (is_digit(c)) {
        scan_number(0);
        return;
    }
    if (c == 39) {
        pp_getc();
        if (pp_peek() == 92) {
            pp_getc();
            v = escape_val();
        } else {
            v = pp_getc();
        }
        if (pp_peek() == 39)
            pp_getc();
        else
            error("bad char literal");
        tok_val = v;
        tok_val_hi = 0;
        tok_islong = 0;
        tok_isuns = 0;
        tok = TK_NUM;
        return;
    }
    if (c == 34) {
        pp_getc();
        i = 0;
        while (pp_peek() >= 0 && pp_peek() != 34) {
            if (pp_peek() == 92) {
                pp_getc();
                v = escape_val();
            } else {
                v = pp_getc();
            }
            if (i < 255)
                tok_str[i++] = v;
        }
        if (pp_peek() == 34)
            pp_getc();
        tok_str[i] = 0;
        tok_str_len = i;
        tok = TK_STR;
        return;
    }
    pp_getc();
    if (c == '=' && pp_peek() == '=') { pp_getc(); tok = TK_EQ; return; }
    if (c == '!' && pp_peek() == '=') { pp_getc(); tok = TK_NE; return; }
    if (c == '<' && pp_peek() == '=') { pp_getc(); tok = TK_LE; return; }
    if (c == '>' && pp_peek() == '=') { pp_getc(); tok = TK_GE; return; }
    if (c == '&' && pp_peek() == '&') { pp_getc(); tok = TK_AND; return; }
    if (c == '|' && pp_peek() == '|') { pp_getc(); tok = TK_OR; return; }
    if (c == '+' && pp_peek() == '+') { pp_getc(); tok = TK_INC; return; }
    if (c == '-' && pp_peek() == '-') { pp_getc(); tok = TK_DEC; return; }
    if (c == '-' && pp_peek() == '>') { pp_getc(); tok = TK_ARROW; return; }
    if (c == '<' && pp_peek() == '<') {
        pp_getc();
        if (pp_peek() == '=') { pp_getc(); tok = TK_SHLEQ; return; }
        tok = TK_SHL; return;
    }
    if (c == '>' && pp_peek() == '>') {
        pp_getc();
        if (pp_peek() == '=') { pp_getc(); tok = TK_SHREQ; return; }
        tok = TK_SHR; return;
    }
    if (c == '+' && pp_peek() == '=') { pp_getc(); tok = TK_ADDEQ; return; }
    if (c == '-' && pp_peek() == '=') { pp_getc(); tok = TK_SUBEQ; return; }
    if (c == '*' && pp_peek() == '=') { pp_getc(); tok = TK_MULEQ; return; }
    if (c == '/' && pp_peek() == '=') { pp_getc(); tok = TK_DIVEQ; return; }
    if (c == '%' && pp_peek() == '=') { pp_getc(); tok = TK_MODEQ; return; }
    if (c == '&' && pp_peek() == '=') { pp_getc(); tok = TK_ANDEQ; return; }
    if (c == '|' && pp_peek() == '=') { pp_getc(); tok = TK_OREQ; return; }
    if (c == '^' && pp_peek() == '=') { pp_getc(); tok = TK_XOREQ; return; }
    if (c == '.') {
        if (is_digit(pp_peek())) {
            scan_number(1);
            return;
        }
        if (pp_peek() == '.') {
            pp_getc();
            if (pp_peek() == '.') {
                pp_getc();
                tok = TK_ELLIPSIS;
                return;
            }
            error("bad ..");
        }
        tok = '.';
        return;
    }
    tok = c;
}

int accept(int t)
{
    if (tok == t) {
        next_tok();
        return 1;
    }
    return 0;
}

void expect(int t, char *msg)
{
    if (tok != t)
        error(msg);
    else
        next_tok();
}

int tok_is(char *s)
{
    int i;
    if (tok != TK_ID)
        return 0;
    i = 0;
    while (s[i]) {
        if (tok_id[i] != s[i])
            return 0;
        i++;
    }
    return tok_id[i] == 0;
}

int str_eq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i])
            return 0;
        i++;
    }
    return a[i] == b[i];
}

int str_len(char *s)
{
    int i;
    i = 0;
    while (s[i])
        i++;
    return i;
}

void str_copy(char *dst, char *src)
{
    int i;
    i = 0;
    while (src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

/* Peephole helpers live in this resident TU:
   the cc33+cc34+cc32 overlay group had no
   seat room for the -O2/-Os threading code,
   and cc13 hit the relocation limit with
   them.  peephole() itself stays in cc33. */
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
        (op == 0xF5 && op2 == 0xF1) ||
        (op == 0xEB && op2 == 0xEB) ||
        (op == 0x23 && op2 == 0x2B) ||
        (op == 0x2B && op2 == 0x23)) {
        return 2;

    }
    /* extended (-O2/-Os): inc/dec rr pairs
       (no flags) */
    if ((opt_level >= 2 || opt_size) &&
        ((op == 0x03 && op2 == 0x0B) ||
        (op == 0x0B && op2 == 0x03) ||
        (op == 0x13 && op2 == 0x1B) ||
        (op == 0x1B && op2 == 0x13) ||
        (op == 0x33 && op2 == 0x3B) ||
        (op == 0x3B && op2 == 0x33)))
        return 2;
    return 0;
}

/* -O2 jump threading: follow unconditional
   jp/jr at target to the final destination.
   The chain is capped; a cycle keeps the
   intermediate target, which preserves the
   (non-terminating) semantics. */
int thread_target(int target)
{
    int n;
    int op;
    int disp;
    int i;
    n = 0;
    while (n < 8 && target >= 0 &&
        target < code_len) {
        op = big_get(RG_CODE, target);
        if (op == 0x18) {
            disp = big_get(RG_CODE, target + 1);
            if (disp >= 128)
                disp -= 256;
            if (target + 2 + disp == target)
                break;
            target = target + 2 + disp;
        } else if (op == 0xC3) {
            int nt;
            nt = -1;
            i = 0;
            while (i < nreloc) {
                int roff;
                int rsym;
                roff = bget16(RG_RELOC, i * 8);
                if (roff >= 32768)
                    roff -= 65536;
                rsym = bget16(RG_RELOC,
                    i * 8 + 2);
                if (rsym >= 32768)
                    rsym -= 65536;
                if (roff == target + 1 &&
                    rsym < 0 && rsym > -10000) {
                    nt = label_off(-rsym - 1);
                    break;
                }
                i++;
            }
            if (nt < 0 || nt == target)
                break;
            target = nt;
        } else
            break;
        n++;
    }
    return target;
}

/* ret opcode matching a jp/jr opcode, 0 if
   the opcode is not a jump */
int ret_op_for(int op)
{
    if (op == 0xC3 || op == 0x18)
        return 0xC9;
    if (op == 0xC2 || op == 0xCA ||
        op == 0xD2 || op == 0xDA ||
        op == 0xE2 || op == 0xEA ||
        op == 0xF2 || op == 0xFA)
        return op - 2;
    if (op == 0x20 || op == 0x28 ||
        op == 0x30 || op == 0x38)
        return op + 0xA0;
    return 0;
}

int label_index_at(int pos)
{
    int i;
    i = 0;
    while (i < nlabel) {
        if (label_off(i) == pos)
            return i;
        i++;
    }
    return -1;
}


/* Extended-peephole helpers for -Os/-O2, resident
   for the same seat reason as above. */

/* is a defined function entry at pos?  Dead-code
   deletion must stop there: function entries are
   symbol offsets, not labels. */
int func_at(int pos)
{
    int i;
    i = 0;
    while (i < nsym) {
        if (sym_kind[i] == SY_FUNC &&
            (sym_flags[i] & SF_DEFINED) &&
            sym_off[i] == pos)
            return 1;
        i++;
    }
    return 0;
}

/* Branch inversion: jr cc,+2 / jr L2 / L1: and
   jr cc,+2 / jp L2 / L1: become jr !cc,L2, saving
   the unconditional jump (2 or 3 bytes).  The
   label after the unconditional jump is the first
   one's target; a label on the unconditional jump
   itself bars the transform (other paths land
   there expecting it).  Returns the inverted jr
   opcode, or 0; pp_span is the original span,
   pp_jr_target the final target in original
   coordinates (the caller's njr table patches the
   displacement after deletions, under the same
   -100 margin as the jp->jr conversion).  ri is
   the caller's reloc pointer at r. */
int peephole_invert(int r, int op, int ri,
    int shift, int w)
{
    int op2;
    int target;
    int disp;
    if (op != 0x20 && op != 0x28 &&
        op != 0x30 && op != 0x38)
        return 0;
    if (big_get(RG_CODE, r + 1) != 2)
        return 0;
    if (label_at(r + 2))
        return 0;
    op2 = big_get(RG_CODE, r + 2);
    if (op2 == 0x18) {
        if (!label_at(r + 4))
            return 0;
        disp = big_get(RG_CODE, r + 3);
        if (disp >= 128)
            disp -= 256;
        target = r + 4 + disp;
        pp_span = 4;
    } else if (op2 == 0xC3) {
        int rsym;
        if (!label_at(r + 5))
            return 0;
        if (ri >= nreloc ||
            bget16(RG_RELOC, ri * 8) != r + 3)
            return 0;
        rsym = bget16(RG_RELOC, ri * 8 + 2);
        if (rsym >= 32768)
            rsym -= 65536;
        if (rsym >= 0 || rsym <= -10000)
            return 0;
        target = label_off(-rsym - 1);
        if (target < 0)
            return 0;
        pp_span = 5;
    } else
        return 0;
    disp = target - shift - (w + 2);
    if (disp < -100 || disp > 127)
        return 0;
    pp_jr_target = target;
    return op ^ 8;
}

/* call __enter / dw 0 becomes call __enter0:
   frameless functions save the 2 frame bytes.
   The frame size is only known after the body,
   so this is a peephole rewrite: the reloc name
   is swapped and pp_subst holds the 3-byte call.
   Returns the deletion count (2), or 0. */
int peephole_enter0(int r, int op, int len, int ri)
{
    int rsym;
    if (op != 0xCD || len != 5)
        return 0;
    if (big_get(RG_CODE, r + 3) != 0 ||
        big_get(RG_CODE, r + 4) != 0)
        return 0;
    if (ri >= nreloc ||
        bget16(RG_RELOC, ri * 8) != r + 1)
        return 0;
    rsym = bget16(RG_RELOC, ri * 8 + 2);
    if (rsym < 10000 ||
        !pool_eq(rsym - 10000, "__enter"))
        return 0;
    bput16(RG_RELOC, ri * 8 + 2,
        pool_add("__enter0") + 10000);
    pp_subst[0] = 0xCD;
    pp_subst[1] = 0;
    pp_subst[2] = 0;
    pp_nsubst = 3;
    return 2;
}

/* is the CALL at r (reloc pointer ri) a call to
   __enter, whose DW frame size follows?  The
   peephole pass treats the span as 5 bytes. */
int enter_reloc_at(int r, int ri)
{
    int rsym;
    if (ri >= nreloc ||
        bget16(RG_RELOC, ri * 8) != r + 1)
        return 0;
    rsym = bget16(RG_RELOC, ri * 8 + 2);
    return rsym >= 10000 &&
        pool_eq(rsym - 10000, "__enter");
}
