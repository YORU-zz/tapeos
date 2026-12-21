/* lint.h - LINT shared declarations (lint.c
 * tables/checks, lint2.c scanner; one TU hits
 * CC's relocation cap, the M4 precedent). */
#ifndef LINT_H
#define LINT_H
#include "toolio.h"
#include "string.h"
/* 72: the image must end below the 0x9000
 * CFIO pool seat (0x4000 + 0x5000); 96 put
 * the tail past it once -s tables landed */
#define MAXFUNC 64
#define MAXFRAME 12
#define MAXBRACK 128
struct Func {
    char name[16];
    char file[16];
    int defline;
    int callline;
    int defined;
    int declared;
    int called;
    int isvoid;
    int hasret;
};
struct Frame {
    char name[16];
    char type[16];
    int line;
    int depth;
    int cond;
    int oldstyle;
    int assignline;
    int compared;
};
extern struct Func funcs[MAXFUNC];
extern int nfunc;
extern struct Frame frames[MAXFRAME];
extern int nframe;
extern char brk_ch[MAXBRACK];
extern int brk_line[MAXBRACK];
extern int nbrk;
extern char *fname;
extern int ndiag;
extern int curfunc;
extern int curdepth;
extern int bracedepth;
extern struct Frame await;
extern int have_await;
extern char *keywords[];
extern char *known[];
extern int smallc;
int in_list(char **list, char *name);
void diag(int line, char *code, char *msg,
          char *name);
struct Func *func_get(char *name);
int is_name1(int c);
int is_name(int c);
void resolve_await(int kind);
void bracket_push(int c, int line);
void bracket_pop(int c, int line);
void finish_func(void);
void lint_buf(void);
void lint_finish(void);
int lint_file(char *name);
#endif
