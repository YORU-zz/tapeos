/* tlucid.h - Tiny Lucid (TLUCID) shared header.
 * Lucid subset for TapeOS: every variable is
 * an infinite stream of 16-bit integers and
 * evaluation is demand-driven (eduction): a
 * demand is (expression, time t).  Core
 * operators fby / first / next / current /
 * asa / upon / wvr (whenever), where clauses,
 * function definitions, if-then-else-fi.
 * See docs/lang-tinylucid.md for the symmetry
 * matrix and the empty cells (floats, lists,
 * eod/eof finite streams, multidimensional
 * Lucid, input other than the args stream). */
#define NULL 0
#define SRCSZ 1536
#define MAXNODE 384
#define MAXNAME 64
#define NAMELEN 12
#define MAXBIND 768
#define MAXENV 1024
#define MAXMEMO 512
#define STRPOOL 384
#define MAXSTR 32
#define MAXARGS 16
#define SCANMAX 512
#define SHOWMAX 128
#define K_CURDRV 0xE904
#define K_NAMEBUF 0xE358

/* AST node kinds */
enum { N_NUM = 1, N_VAR, N_STR, N_BIN, N_UN,
       N_IF, N_CALL, N_ARG, N_WHERE, N_DEF,
       N_PARAM, N_SHOW, N_PRINT, N_QUIT };
/* binary operators */
enum { OP_ADD = 1, OP_SUB, OP_MUL, OP_DIV,
       OP_MOD, OP_EQ, OP_NE, OP_LT, OP_LE,
       OP_GT, OP_GE, OP_AND, OP_OR, OP_FBY,
       OP_ASA, OP_UPON, OP_WVR };
/* unary operators */
enum { U_NEG = 1, U_NOT, U_FIRST, U_NEXT,
       U_CURRENT };
/* binding kinds */
enum { B_VAR = 0, B_FUN, B_PARAM, B_ARGS };

#ifdef TLUCID_HOST
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif
int __cc_conout(int c);
int __cc_getlin(char *buf, int max);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_blk_read(int drv, int rec, char *buf);

/* tlucid.c: common, bindings, evaluator */
extern char srcbuf[SRCSZ];
extern char secbuf[256];
extern int err, errline;
extern char errbuf[64];
extern char *errmsg;
extern char namebuf[MAXNAME][NAMELEN];
extern int nname;
extern char strpool[STRPOOL];
extern int strtab[MAXSTR], nstr, strpool_used;
extern char ntype[MAXNODE];
extern int na[MAXNODE], nb[MAXNODE], nc[MAXNODE];
extern int nnext[MAXNODE], nnode;
extern int quit_flag;
extern int argvals[MAXARGS], nargvals;
int s_len(char *s);
int s_eq(char *a, char *b);
void out_s(char *s);
void out_n(int v);
void seterr(char *m);
int intern_name(char *s, int len);
int intern_str(char *s, int len);
int newnode(int type, int a, int b, int c);
void tlucid_init(void);
int eval(int node, int env, int t);
int run_program(int stmts);
void memo_clear(void);

/* tlucid2.c: lexer + parser */
int parse_program(char *src);

/* tlucid3.c: main + script load */
int tlucid_main(int argc, char **argv);
int load_file(char *file, char *buf, int cap);
