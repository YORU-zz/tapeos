/* tforth.h - Tiny Forth shared header */
#define NULL 0
#ifdef TF_HOST
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif
int __cc_conout(int c);
int __cc_keyin(void);
int __cc_getlin(char *buf, int max);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_poke16(int addr, int val);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_blk_read(int drv, int rec, char *buf);
#define MAXSTACK 128
#define MAXDICT 192
#define MAXCODE 2048
#define DSPACESZ 4096
#define SRCSZ 2048
#define NAMELEN 16
#define K_CURDRV 0xE904
#define K_NAMEBUF 0xE358

/* compiled cell specials (negative) */
#define C_LIT (-1)
#define C_JZ (-2)
#define C_JMP (-3)
#define C_DO (-4)
#define C_LOOP (-5)
#define C_PLOOP (-6)
#define C_QDO (-7)
#define C_STR (-8)     /* addr len: print */
#define C_STRLIT (-9)  /* addr len: push */
#define C_TO (-10)     /* dict index */
#define C_TICKLIT (-11)

extern int dstack[MAXSTACK];
extern int dsp;
extern int rstack[MAXSTACK];
extern int rsp;
extern char dname[MAXDICT][NAMELEN];
extern int dkind[MAXDICT]; /* 0 prim 1 user 2 var/create
                       3 const 4 value */
extern int darg[MAXDICT];  /* prim id / code start /
                       data addr / value */
extern int dlen[MAXDICT];  /* user body length */
extern int ndict;
extern int code[MAXCODE];
extern int ncode;
extern char dspace[DSPACESZ];
extern int here;
extern int base;
extern int state;          /* 0 interpret 1 compile */
extern int curdef;         /* dict index being defined */
extern int err;
extern char *errmsg;
extern int byeflag;
extern int exitcode;
extern int progargc;
extern char **progargv;
extern char srcbuf[SRCSZ];
extern char incbuf[1024];
extern char linebuf[256];
extern char *inp;
extern int inlen;
extern int inpos;
extern int depth;          /* execute recursion guard */

/* compiler control stack */
#define MAXCTL 64
extern int ctltype[MAXCTL];
extern int ctladdr[MAXCTL];
extern int nctl;
extern int leaveaddr[32];
extern int leaveid[32];
extern int nleave;
extern int loopseq;
extern int curloop;
/* ctl types: 1 IF 2 ELSE 3 BEGIN 4 WHILE
   5 DO 6 CASE 7 OF 8 ENDOF-marker */

extern char *prim_names[];
extern char *prim_names2[];
#define NPRIM 125
extern int rndseed;
int s_len(char *s);
int s_eq(char *a, char *b);
void out_s(char *s);
void out_n(int v, int unsig);
void seterr(char *m);
void push(int v);
int pop(void);
int peekn(int n);
void rpush(int v);
int rpop(void);
int fetch(int addr);
void store(int addr, int v);
int cfetch(int addr);
void cstore(int addr, int v);
int align2(int n);
int allot(int n);
int find_word(char *name);
int add_word(char *name, int kind, int arg);
void emit(int cell);
int prim_exec(int id);
void sync_base(void);
int exec_code(int start, int len);
int execute_word(int idx);
void interpret(char *text, int len);
int load_file(char *file, char *buf, int cap);
