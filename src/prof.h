/* prof.h - PROF shared declarations (prof.c
 * sample profile, prof2.c static profile; one
 * TU hits CC's relocation cap). */
#ifndef PROF_H
#define PROF_H
#include "toolio.h"
#include "string.h"
#define MAXSYM 128
#define MAXFUNC 96
struct Sym {
    char name[16];
    int addr;
    int count;
};
struct Func {
    char name[16];
    int lines;
    int branches;
    int calls;
};
extern struct Sym syms[MAXSYM];
extern int nsym;
extern long total;
extern long unknown;
extern struct Func funcs[MAXFUNC];
extern int nfunc;
int hexval(char *s, int *out);
int load_map(char *name);
void sort_syms(int byaddr);
void charge(int pc);
int read_samples(char *name);
void report(int byaddr);
void static_file(char *name);
void static_report(void);
#endif
