/* cpphost.c - host (stage 0) platform for CPP.
   Not compiled by CC itself.  gcc builds a host
   CPP from src/cpp00.c..cpp05.c + this file;
   tools/ccbuild.py then runs it over every TU
   before the host CC (which no longer carries a
   preprocessor) compiles the result. */
#include <stdio.h>
#include <string.h>
#include "cpp.h"

static FILE *rd_fp;
static FILE *rd_stack[4];
static FILE *wr_fp;

int pf_read_open(char *name)
{
    if (strcmp(name, "-") == 0) {
        rd_fp = stdin;
        return 0;
    }
    rd_fp = fopen(name, "rb");
    return rd_fp ? 0 : -1;
}

int pf_read_getc(void)
{
    return rd_fp ? fgetc(rd_fp) : -1;
}

void pf_read_close(void)
{
    if (rd_fp && rd_fp != stdin)
        fclose(rd_fp);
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
    if (wr_fp)
        fputc(c, wr_fp);
}

int pf_write_close(void)
{
    int r;
    r = 0;
    if (wr_fp && fclose(wr_fp) != 0)
        r = -1;
    wr_fp = 0;
    return r;
}

void pf_con_putc(int c) { putchar(c); }

int main(int argc, char **argv)
{
    return cpp_main(argc - 1, argv + 1);
}
