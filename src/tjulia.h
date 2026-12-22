/* tjulia.h - Tiny Julia shared header */
#define NULL 0
#ifdef TJ_HOST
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

/* value types */
#define V_NOTHING 0
#define V_INT 1
#define V_BOOL 2
#define V_STR 3
#define V_ARR 4
#define V_RANGE 5
#define V_FUNC 6
#define V_SYM 7
#define V_DICT 8
#define V_TUPLE 9
#define V_STRUCT 10
/* dispatch type ids: 0 Any, then V_* + 0,
   20 Integer 21 Number 22 Real 23 AbstractString
   24 AbstractArray 25 Function, 100+struct idx */
#define TY_ANY 0
#define TY_INTEGER 20
#define TY_NUMBER 21
#define TY_REAL 22
#define TY_ABSSTR 23
#define TY_ABSARR 24
#define TY_FUNCTION 25
#define TY_STRUCT0 100

#define K_CURDRV_TJ 0xE904
#define K_NAMEBUF_TJ 0xE358
#define MAXNAME 96
#define NAMEPOOL 896
#define MAXVAR 96
#define MAXMETH 36
#define MAXPAR 5
#define MAXARR 32
#define MAXELEM 10
#define MAXSTRUCT 16
#define MAXFIELD 6
#define SPOOLSZ 1024
#define SRCSZ 2048
#define MAXSTACKV 128

/* tokens */
#define T_EOF 0
#define T_SEP 1
#define T_INT 2
#define T_STR 3
#define T_ID 4
#define T_SYMLIT 5
#define T_EQEQ 300
#define T_NEQ 301
#define T_LE 302
#define T_GE 303
#define T_ANDAND 304
#define T_OROR 305
#define T_PLUSEQ 306
#define T_MINUSEQ 307
#define T_MULEQ 308
#define T_DIVEQ 309
#define T_MODEQ 310
#define T_POWEQ 311
#define T_ARROW 312
#define T_PAIR 313
#define T_DCOLON 314
#define T_ELLIPSIS 315
#define T_BPLUS 316
#define T_BMINUS 317
#define T_BMUL 318
#define T_BDIV 319
#define T_BPOW 320
#define T_BEQ 321
#define T_BNE 322
#define T_BLT 323
#define T_BGT 324
#define T_BLE 325
#define T_BGE 326
#define T_PIPE 327
#define T_SHL 328
#define T_SHR 329
#define T_IDIV 330
#define T_EGAL 331
#define T_NEGAL 332
#define T_SUBTYPE 333
#define T_SUPERTYPE 334
#define T_BMOD 335

#define FLOW_NONE 0
#define FLOW_RETURN 1
#define FLOW_BREAK 2
#define FLOW_CONTINUE 3

extern char *src;
extern int spos;
extern int tok;
extern int tokval;
extern int tokname;
extern char tokstr[32];
extern int brdepth;
extern int tokstart;
extern int nl_sep;
extern int err;
extern int pending_err;
extern char pending_msg[128];
void setpending(char *m);
void raise_pending(void);
extern char errmsg[128];
extern int flow;
extern int haltflag;
extern int exitcode;
extern int rndseed;
extern int progargc;
extern char **progargv;
extern char srcbuf[SRCSZ];
extern char incbuf[1024];
extern char linebuf[256];

/* names */
extern char namepool[NAMEPOOL];
extern int nameoff[MAXNAME];
extern int nname;
extern int namepoolused;
/* variables */
extern int varname[MAXVAR];
extern int vart[MAXVAR];
extern int vara[MAXVAR];
extern int varb[MAXVAR];
extern int varlevel[MAXVAR];
extern int nvar;
extern int curlevel;
/* value stack */
extern int vst[MAXSTACKV];
extern int vsa[MAXSTACKV];
extern int vsb[MAXSTACKV];
extern int vsname[MAXSTACKV];
extern int vsp;
/* strings */
extern char spool[SPOOLSZ];
extern int spoolused;
/* arrays / tuples / dicts / struct instances */
extern int alen[MAXARR];
extern int akind[MAXARR]; /* 0 array 1 tuple 2 dict
                             3 struct instance */
extern int atype[MAXARR]; /* struct type idx */
extern int aet[MAXARR][MAXELEM];
extern int aea[MAXARR][MAXELEM];
extern int aeb[MAXARR][MAXELEM];
extern int narr;
/* struct types */
extern int stname[MAXSTRUCT];
extern int stnfield[MAXSTRUCT];
extern int stfield[MAXSTRUCT][MAXFIELD];
extern int stmutable[MAXSTRUCT];
extern int nstruct;
/* methods */
extern int mname[MAXMETH];
extern int mnpar[MAXMETH];
extern int mparname[MAXMETH][MAXPAR];
extern int mpartype[MAXMETH][MAXPAR];
extern int mdefpos[MAXMETH][MAXPAR];
extern char *mdefsrc[MAXMETH][MAXPAR];
extern int mvararg[MAXMETH];
extern int mbodypos[MAXMETH];
extern int mbodyend[MAXMETH];
extern char *mbodysrc[MAXMETH];
extern int mexpr[MAXMETH];
extern int mcapn[MAXMETH];
extern int mcapname[MAXMETH][3];
extern int mcapt[MAXMETH][3];
extern int mcapa[MAXMETH][3];
extern int mcapb[MAXMETH][3];
extern int nmeth;
extern int anonseq;
/* output redirection */
extern int outmode; /* 0 console 1 buffer */
extern char *outbuf;
extern int outcap;
extern int outlen;
/* lvalue descriptor */
extern int lvkind; /* 0 none 1 var 2 index 3 field */
extern int lvname;
extern int lvt, lva, lvb;
extern int lvit, livia, livib;
extern int assignmode; /* 0 normal 1 local 2 global
                          3 const */
extern int calldepth;

int s_len(char *s);
int s_eq(char *a, char *b);
void s_copy(char *d, char *s, int cap);
void out_c(int c);
void out_s(char *s);
void out_n(int v);
void seterr(char *m);
void seterr2(char *a, char *b);
int intern(char *s);
char *name_str(int id);
int find_name(char *s);
void lex_init(char *s);
void next_tok(void);
int is_kw(char *kw);
int accept_kw(char *kw);
void expect_tok(int t, char *what);
void skip_sep(void);
void push_val(int t, int a, int b);
void push_int(int v);
void push_bool(int v);
void push_nothing(void);
void push_str(char *s);
int spool_add(char *s, int len);
int new_array(int kind);
void arr_push(int arr, int t, int a, int b);
int truthy(int t, int a, int b);
int to_int(int t, int a, int b);
void print_val(int t, int a, int b, int repr);
void val_to_str(int t, int a, int b, char *buf, int cap,
                int repr);
char *type_name_of(int t, int a, int b);
int type_id_of(int t, int a, int b);
int type_id_by_name(int nameid);
int find_var(int nameid);
void set_var(int nameid, int t, int a, int b);
void bind_var(int nameid, int t, int a, int b);
void push_scope(void);
void pop_scope(void);
int find_struct(int nameid);
int load_file(char *file, char *buf, int cap);

/* parser / evaluator (tjulia2.c, tjulia3.c) */
void parse_block(int eval);
void parse_statement(int eval);
void parse_expr(int eval);
void parse_assign(int eval, int allow_tuple);
int call_dispatch(int nameid, int base, int nargs,
                  int eval);
int call_value(int ft, int fa, int fb, int base,
               int nargs, int eval);
int builtin_call(int nameid, int base, int nargs);
void state_save(int *st, char *ss);
void state_restore(char *srcp, int *st, char *ss);
int coll_len(int t, int a, int b);
void index_value(int ct, int ca, int cb, int it, int ia, int ib, int eval);
void set_index(int ct, int ca, int cb, int it, int ia, int ib, int vt, int va, int vb);
void field_value(int ct, int ca, int cb, int fname, int eval);
int val_equal(int t1, int a1, int b1, int t2, int a2, int b2);
void scalar_binop(int op, int t1, int a1, int b1, int t2, int a2, int b2);
void apply_binop(int op, int eval);
void make_range(int start, int step, int stop);
int method_exists(int nameid);
int builtin_exists(int nameid);
int is_reserved(void);
int is_block_kw(void);
void parse_primary(int eval);
int register_method(int nameid, int *params, int *ptypes, int npar, int vararg, int bodypos, int bodyend, char *bodysrc, int isexpr);
void exec_method(int mid, int base, int nargs);
void tj_init(void);
void run_source(char *s);
