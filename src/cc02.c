/* cc02.c - CC: find_sym, find_sym_scope, add_sym, pop_scope, ,
   pop_scope_to, find_struct, add_struct, find_field, new_label, ,
   def_label, label_off, add_reloc, emit, emit16 */
#include "cc.h"

/* defined in other TUs (or below) */
void error(char *msg);
int bget16(int region, int idx);
void bput16(int region, int idx, int v);
int pool_add(char *s);
int pool_eq(int off, char *s);
int label_off(int lab);

int find_sym(char *name)
{
    int i;
    int best;
    int bestscope;
    best = -1;
    bestscope = -1;
    i = 0;
    while (i < nsym) {
        if (!(sym_flags[i] & SF_DEAD) &&
            sym_kind[i] != SY_LABEL &&
            pool_eq(sym_name[i], name)) {
            if (sym_scope[i] >= bestscope) {
                bestscope = sym_scope[i];
                best = i;
            }
        }
        i++;
    }
    return best;
}

int find_sym_scope(char *name, int scope)
{
    int i;
    i = 0;
    while (i < nsym) {
        if (sym_scope[i] == scope &&
            !(sym_flags[i] & SF_DEAD) &&
            pool_eq(sym_name[i], name))
            return i;
        i++;
    }
    return -1;
}

int add_sym(char *name, int type, int kind, int scope)
{
    int i;
    if (nsym >= MAXSYM) {
        error("symbol table full");
        return 0;
    }
    i = nsym;
    nsym++;
    sym_name[i] = pool_add(name);
    sym_type[i] = type;
    sym_kind[i] = kind;
    sym_scope[i] = scope;
    sym_off[i] = 0;
    sym_val[i] = 0;
    sym_flags[i] = 0;
    return i;
}

void pop_scope(int scope)
{
    while (nsym > 0 && sym_scope[nsym - 1] >= scope &&
        sym_scope[nsym - 1] > 0)
        nsym--;
}

/* Roll the symbol table back to save, but keep
   symbols that must outlive the scope: implicit /
   extern declarations made inside a function (scope
   0), static locals (their SYM must still be
   emitted), enum constants, and (within a function)
   goto labels. Kept statics and enum constants are
   marked dead so later lookups do not find them.
   Relocations name symbols by pool offset (see
   add_reloc), so compacting indices here cannot
   rewrite an already-emitted REL. */
void pop_scope_to(int save, int keep_labels)
{
    int i;
    int j;
    j = save;
    i = save;
    while (i < nsym) {
        if (sym_scope[i] == 0 ||
            (sym_kind[i] == SY_GLOBAL &&
            (sym_flags[i] & SF_STATIC)) ||
            (keep_labels && sym_kind[i] == SY_LABEL)) {
            if (j < i) {
                sym_name[j] = sym_name[i];
                sym_type[j] = sym_type[i];
                sym_off[j] = sym_off[i];
                sym_val[j] = sym_val[i];
                sym_kind[j] = sym_kind[i];
                sym_scope[j] = sym_scope[i];
                sym_flags[j] = sym_flags[i];
            }
            if ((sym_kind[j] == SY_GLOBAL &&
                (sym_flags[j] & SF_STATIC)) ||
                sym_kind[j] == SY_ENUMC)
                sym_flags[j] = sym_flags[j] | SF_DEAD;
            j++;
        }
        i++;
    }
    nsym = j;
}

int find_struct(char *name, int isunion)
{
    int i;
    i = 0;
    while (i < nstruct) {
        if (st_union[i] == isunion && pool_eq(st_name[i], name))
            return i;
        i++;
    }
    return -1;
}

int add_struct(char *name, int isunion)
{
    int i;
    if (nstruct >= MAXSTRUCT) {
        error("too many structs");
        return 0;
    }
    i = nstruct;
    nstruct++;
    st_name[i] = pool_add(name);
    st_size[i] = 0;
    st_fstart[i] = nfield;
    st_fcount[i] = 0;
    st_union[i] = isunion;
    return i;
}

int find_field(int sid, char *name)
{
    int i;
    int end;
    i = st_fstart[sid];
    end = i + st_fcount[sid];
    while (i < end) {
        if (pool_eq(fld_name[i], name))
            return i;
        i++;
    }
    return -1;
}

int new_label(void)
{
    if (gen_off)
        return 0;
    int lab;
    if (nlabel >= label_max) {
        error("too many labels");
        return 0;
    }
    lab = nlabel;
    nlabel++;
    bput16(RG_LABEL, lab * 4, 65535);
    return lab;
}

void def_label(int lab)
{
    if (gen_off)
        return;
    /* A jump to the immediately following instruction
       is a no-op: retract it. The reloc at code_len-2
       naming this label proves the tail bytes really
       are a jp/jp-cc operand, not immediate data. */
    if (code_len >= 3 && nreloc > 0 &&
        label_off(lab) == -1) {
        int base;
        int rsym;
        int op;
        base = (nreloc - 1) * 8;
        rsym = bget16(RG_RELOC, base + 2);
        if (rsym >= 32768)
            rsym -= 65536;
        op = big_get(RG_CODE, code_len - 3);
        if (bget16(RG_RELOC, base) == code_len - 2 &&
            rsym == -lab - 1 &&
            big_get(RG_RELOC, base + 6) == 65 &&
            (op == 0xC3 || op == 0xCA || op == 0xC2)) {
            int old_len;
            int i;
            old_len = code_len;
            code_len -= 3;
            big_put(RG_RELOC, base + 6, 0);
            i = 0;
            while (i < nlabel) {
                if (i != lab &&
                    bget16(RG_LABEL, i * 4) == old_len)
                    bput16(RG_LABEL, i * 4, code_len);
                i++;
            }
        }
    }
    bput16(RG_LABEL, lab * 4, code_len);
}

int label_off(int lab)
{
    int v;
    v = bget16(RG_LABEL, lab * 4);
    /* undefined sentinel is 0xFFFF in the table:
       -1 on the 16-bit target, 65535 on the host */
    if (v == 65535)
        return -1;
    return v;
}

/* Relocation record: off, sym, add, kind, flags.
   A named symbol is stored as pool offset + 10000
   (flags bit 0 = static), never as a symbol-table
   index: scope rollback compacts the table, and an
   index recorded earlier would silently point at a
   different symbol. Negative sym values keep their
   meaning: -10000 = Ldata, -lab-1 = label lab. */
void add_reloc(int off, int sym, int add, int kind)
{
    if (gen_off)
        return;
    int base;
    int flags;
    flags = 0;
    if (sym >= 0) {
        if (sym_flags[sym] & SF_STATIC)
            flags = 1;
        sym = sym_name[sym] + 10000;
    }
    if (nreloc >= reloc_max) {
        error("too many relocations");
        return;
    }
    base = nreloc * 8;
    nreloc++;
    bput16(RG_RELOC, base, off);
    bput16(RG_RELOC, base + 2, sym);
    bput16(RG_RELOC, base + 4, add);
    big_put(RG_RELOC, base + 6, kind);
    big_put(RG_RELOC, base + 7, flags);
}

void emit(int b)
{
    if (gen_off)
        return;
    if (code_len >= code_max) {
        error("code too big");
        return;
    }
    big_put(RG_CODE, code_len, b & 255);
    code_len++;
}

void emit16(int v)
{
    emit(v & 255);
    emit((v >> 8) & 255);
}

