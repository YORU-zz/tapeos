/* sdbg.h - SDBG shared declarations (sdbg.c
 * symbols/stubs/run, sdbg2.c commands; one TU
 * hits CC's relocation cap). */
#ifndef SDBG_H
#define SDBG_H
#include "toolio.h"
#include "string.h"
#include "setjmp.h"
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_poke16(int addr, int val);
#define MAXSYM 128
#define MAXBP 16
struct Sym {
    char name[16];
    int addr;
};
struct Bp {
    int addr;
    int orig;
    int armed;
};
extern struct Sym syms[MAXSYM];
extern int nsym;
extern struct Bp bps[MAXBP];
extern int nbp;
extern int loadaddr;
extern int entry;
extern int hit_pc;
extern int have_hit;
extern int quitflag;
int hexval(char *s, int *out);
int load_map(char *name);
int resolve(char *s, int *out);
void print_addr(int addr);
int load_prog(char *name, int addr);
void build_stubs(void);
void install_vector(void);
void restore_vector(void);
void disarm_bps(void);
void do_run(int addr);
void do_cont(void);
void command(char *line);
#endif
