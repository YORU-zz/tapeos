/* hostplat.c - host (stage 0) platform for CC.
   Not compiled by CC itself.  Big buffers use
   the EMM-mode layout and limits (cc.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cc.h"

int sym_name[MAXSYM];
int sym_type[MAXSYM];
int sym_off[MAXSYM];
int sym_val[MAXSYM];
char sym_kind[MAXSYM];
char sym_scope[MAXSYM];
char sym_flags[MAXSYM];
char ty_kind[MAXTYPE];
int ty_base[MAXTYPE];
int ty_size[MAXTYPE];
int ty_count[MAXTYPE];
int st_name[MAXSTRUCT];
int st_size[MAXSTRUCT];
int st_fstart[MAXSTRUCT];
int st_fcount[MAXSTRUCT];
char st_union[MAXSTRUCT];
int fld_name[MAXFIELD];
int fld_type[MAXFIELD];
int fld_off[MAXFIELD];
int fld_bit[MAXFIELD];

static unsigned char bigbuf[89088];
static int region_base[6] =
    {0, 31744, 56320, 64512, 76800, 80896};
static FILE *rd_fp;
static FILE *rd_stack[4];
static FILE *wr_fp;

int pf_init(void)
{
    /* host always runs at the EMM-mode limits so
       it is never the bottleneck */
    pp_max = PP_MAX_EMM;
    code_max = CODE_MAX_EMM;
    data_max = DATA_MAX_EMM;
    pool_max = POOL_MAX_EMM;
    label_max = MAXLABEL_EMM;
    reloc_max = MAXRELOC_EMM;
    return 0;
}

int pf_read_open(char *name)
{
    rd_fp = fopen(name, "rb");
    return rd_fp ? 0 : -1;
}

int pf_read_getc(void)
{
    return rd_fp ? fgetc(rd_fp) : -1;
}

void pf_read_close(void)
{
    if (rd_fp) fclose(rd_fp);
    rd_fp = 0;
}

void pf_read_save(int slot) { rd_stack[slot] = rd_fp; }
void pf_read_restore(int slot) { rd_fp = rd_stack[slot]; }

int pf_write_open(char *name)
{
    wr_fp = fopen(name, "wb");
    return wr_fp ? 0 : -1;
}

void pf_write_putc(int c)
{
    if (wr_fp) fputc(c, wr_fp);
}

int pf_write_close(void)
{
    if (wr_fp) fclose(wr_fp);
    wr_fp = 0;
    return 0;
}

void pf_con_putc(int c) { putchar(c); }

int big_get(int region, int idx)
{
    return bigbuf[region_base[region] + idx];
}

void big_put(int region, int idx, int v)
{
    bigbuf[region_base[region] + idx] = v & 255;
}

int main(int argc, char **argv)
{
    return cc_main(argc - 1, argv + 1);
}
