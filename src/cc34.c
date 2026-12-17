/* cc34.c - CC: write_object, load_source,
   compile_file, str_eq2, cc_main.  The input is
   preprocessed text from CPP (split out
   2026-12-17); load_source copies it into the
   RG_PP big buffer the lexer reads. */
#include "cc.h"

/* defined in other TUs (or below) */
void con_puts(char *s);
void error_id(char *msg, char *id);
int bget16(int region, int idx);
void pool_copy(int off, char *dst);
void init_types(void);
int label_off(int lab);
void next_tok(void);
int str_eq(char *a, char *b);
void finalize_strings(void);
void parse_program(void);
void out_num(int n);
void out_hex2(int v);
int sym_value(int s);
void out_sym_name(int s);
void peephole(void);
void write_asm(char *outname);

/* out_str lives in this TU, not cc31: the string
   literals it is called with sit in this overlay,
   and a cross-overlay call would load cc31's group
   over them before they are read. */
void out_str(char *s)
{
    while (*s) {
        pf_write_putc(*s & 255);
        s++;
    }
}

void write_object(char *outname)
{
    int total;
    int i;
    int off;
    total = code_len + data_len + bss_len;
    if (pf_write_open(outname) != 0) {
        error_id("cannot write ", outname);
        return;
    }
    out_str("TOSOBJ 1\n");
    out_str("MODULE ");
    out_str(mod_name);
    out_str("\nBASE REL\nSIZE ");
    out_num(total);
    out_str("\n");
    /* DATA: code, then data, then bss zeros */
    off = 0;
    while (off < total) {
        int n;
        out_str("DATA ");
        n = 0;
        while (n < 32 && off < total) {
            int b;
            if (off < code_len)
                b = big_get(RG_CODE, off);
            else if (off < code_len + data_len)
                b = big_get(RG_DATA, off - code_len);
            else
                b = 0;
            out_hex2(b);
            off++;
            n++;
        }
        out_str("\n");
    }
    /* symbols */
    i = 0;
    while (i < nsym) {
        if ((sym_kind[i] == SY_FUNC ||
            sym_kind[i] == SY_GLOBAL) &&
            (sym_flags[i] & SF_DEFINED)) {
            out_str("SYM ");
            out_sym_name(i);
            out_str(" ");
            out_num(sym_value(i));
            out_str(sym_flags[i] & SF_STATIC ?
                " LOC\n" : " PUB\n");
        }
        i++;
    }
    out_str("SYM Ldata ");
    out_num(code_len);
    out_str(" LOC\n");
    i = 0;
    while (i < nlabel) {
        if (label_off(i) != -1) {
            out_str("SYM L");
            out_num(i);
            out_str(" ");
            out_num(label_off(i));
            out_str(" LOC\n");
        }
        i++;
    }
    /* externs: only symbols a relocation actually
       references.  Emitting every declared extern
       (e.g. all of math.h) made TLINK pull every
       archive member defining one, so a program
       using fabs alone linked sin/exp/pow too and
       overflowed the program seat. */
    i = 0;
    while (i < nsym) {
        if ((sym_kind[i] == SY_FUNC ||
            sym_kind[i] == SY_GLOBAL) &&
            !(sym_flags[i] & SF_DEFINED)) {
            int j;
            int used;
            used = 0;
            j = 0;
            while (j < nreloc && !used) {
                int rsym;
                rsym = bget16(RG_RELOC, j * 8 + 2);
                if (rsym >= 32768)
                    rsym -= 65536;
                if (rsym == i)
                    used = 1;
                j++;
            }
            if (used) {
                out_str("EXT ");
                out_sym_name(i);
                out_str("\n");
            }
        }
        i++;
    }
    /* relocations */
    i = 0;
    while (i < nreloc) {
        int base;
        int roff;
        int rsym;
        int radd;
        int rkind;
        int rflags;
        base = i * 8;
        roff = bget16(RG_RELOC, base);
        if (roff >= 32768)
            roff -= 65536;
        rsym = bget16(RG_RELOC, base + 2);
        if (rsym >= 32768)
            rsym -= 65536;
        radd = bget16(RG_RELOC, base + 4);
        if (radd >= 32768)
            radd -= 65536;
        rkind = big_get(RG_RELOC, base + 6);
        rflags = big_get(RG_RELOC, base + 7);
        i++;
        if (rkind == 0 || rkind == 73)
            continue;
        out_str("REL ");
        if (rkind == 68) {
            /* data-area reloc: roff is -(data off)-1 */
            out_num(code_len + (-roff - 1));
            out_str(" A16 ");
        } else {
            out_num(roff);
            out_str(" A16 ");
        }
        if (rsym == -10000) {
            out_str("Ldata ");
            if (radd < 0)
                out_num(data_len + (-radd - 1));
            else
                out_num(radd);
        } else if (rsym < 0) {
            out_str("L");
            out_num(-rsym - 1);
            out_str(" ");
            out_num(radd);
        } else {
            /* named symbol: rsym is pool offset+10000 */
            char name[64];
            int j;
            pool_copy(rsym - 10000, name);
            if (rflags & 1) {
                out_str("S");
                out_num(rsym - 10000);
                out_str("_");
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
            out_str(" ");
            out_num(radd);
        }
        out_str("\n");
    }
    out_str("END\n");
    pf_write_close();
}


/* Copy the preprocessed input into RG_PP.
   A '#' at the start of a line means the input
   still carries directives -- raw C source fed
   to CC directly, the pre-split habit -- so
   refuse it with the remedy named instead of
   silently dropping #include/#define lines.
   Comments and macro uses are likewise CPP's
   job; they reach the lexer as ordinary tokens
   and error there. */
static int load_source(char *inname)
{
    int c;
    int bol;
    if (pf_read_open(inname) != 0) {
        con_puts("CC: cannot open ");
        con_puts(inname);
        con_puts("\r\n");
        return -1;
    }
    pp_len = 0;
    bol = 1;
    while ((c = pf_read_getc()) >= 0) {
        if (bol && c == '#') {
            con_puts("CC: ");
            con_puts(inname);
            con_puts(" has # directives; "
                     "run CPP first\r\n");
            pf_read_close();
            return -1;
        }
        if (c == 10)
            bol = 1;
        else if (c != 32 && c != 9 && c != 13)
            bol = 0;
        if (pp_len >= pp_max) {
            con_puts("CC: preprocessed text "
                     "too big\r\n");
            pf_read_close();
            return -1;
        }
        big_put(RG_PP, pp_len, c & 255);
        pp_len++;
    }
    pf_read_close();
    return 0;
}

int compile_file(char *inname, char *outname,
    int asm_out)
{
    int i;
    int j;
    nsym = 0;
    nstruct = 0;
    nfield = 0;
    nlabel = 0;
    nreloc = 0;
    pool_len = 0;
    code_len = 0;
    data_len = 0;
    bss_len = 0;
    err_count = 0;
    scope_depth = 0;
    in_func = 0;
    gen_off = 0;
    err_suppress = 0;
    e_pending = 0;
    e_impure = 0;
    e_str = -1;
    loop_depth = 0;
    switch_depth = 0;
    init_types();
    /* module name from input basename */
    i = 0;
    j = 0;
    while (inname[i]) {
        if (inname[i] == '/' || inname[i] == ':')
            j = i + 1;
        i++;
    }
    i = 0;
    while (inname[j] && inname[j] != '.' && i < 18) {
        mod_name[i] = inname[j];
        i++;
        j++;
    }
    mod_name[i] = 0;
    if (load_source(inname) != 0)
        return 1;
    pp_pos = 0;
    cur_line = 1;
    next_tok();
    parse_program();
    if (err_count > 0)
        return 1;
    finalize_strings();
    peephole();
    if (asm_out)
        write_asm(outname);
    else
        write_object(outname);
    return err_count > 0 ? 1 : 0;
}

int str_eq2(char *a, char *b)
{
    return str_eq(a, b);
}

int cc_main(int argc, char **argv)
{
    if (pf_init() != 0) {
        con_puts("CC: NO GRAM\r\n");
        return 1;
    }
    if (argc >= 1 && (str_eq(argv[0], "-V") ||
        str_eq(argv[0], "--version"))) {
        con_puts("CC - K&R C COMPILER\r\n");
        return 0;
    }
    if (argc >= 1 && str_eq(argv[0], "-S")) {
        if (argc < 3) {
            con_puts("USAGE: CC -S SRC.I OUT.Z80\r\n");
            return 1;
        }
        return compile_file(argv[1], argv[2], 1);
    }
    if (argc < 2) {
        con_puts("USAGE: CC SRC.I OUT.OBJ\r\n");
        return 1;
    }
    return compile_file(argv[0], argv[1], 0);
}

