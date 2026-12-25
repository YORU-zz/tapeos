/* toz.h - Tiny Oz (TOZ) shared header.
 * Oz subset for TapeOS: dataflow variables
 * (single assignment, unification, suspension
 * until bound) are the core, with thread,
 * ports/streams, cells, records, case pattern
 * matching, fun/proc closures and the List
 * builtin subset.  Integers are 16-bit; strings
 * are lists of character codes as in Oz.
 * See docs/lang-tinyoz.md for the symmetry
 * matrix and the empty cells (floats, functors,
 * objects, FD constraints, distribution). */
#define NULL 0
#define SRCSZ 1536
#define MAXNODE 380
#define MAXVAL 500
#define MAXENV 260
#define MAXATOM 64
#define ATOMLEN 12
#define MAXVAR 72
#define VARLEN 10
#define MAXTHREAD 6
#define MAXFRAME 40
#define MAXARG 6
#define STRPOOL 512
#define MAXSTR 48
#define K_CURDRV 0xE904
#define K_NAMEBUF 0xE358

/* AST node kinds */
enum { N_INT = 1, N_ATOM, N_VAR, N_STR, N_NIL, N_CONS, N_LIST, N_REC, N_FIELD, N_CALL, N_BIN, N_UN, N_SEQ, N_LOCAL, N_UNIFY, N_IF, N_CASE, N_CLAUSE, N_THREAD, N_FOR, N_RANGE, N_INLIST, N_WHILE, N_TRY, N_RAISE, N_FUN, N_ASSIGN, N_SKIP, N_FEAT, N_ANON, N_PIN };
/* operators */
/* value kinds */
/* frame kinds */
/* thread status */
/* builtin ids */

#ifdef TOZ_HOST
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

/* toz.c: common, values, GC, printing (resident) */
extern char srcbuf[SRCSZ];
extern char secbuf[256];
extern int err;
extern char errbuf[64];
extern char *errmsg;
extern int errline;
extern char atomname[MAXATOM][ATOMLEN];
extern int natom;
extern char varname[MAXVAR][VARLEN];
extern int nvar;
extern char strpool[STRPOOL];
extern int strtab[MAXSTR], nstr, strpool_used;
extern char ntype[MAXNODE];
extern int na[MAXNODE], nb[MAXNODE], nc[MAXNODE];
extern int nnext[MAXNODE], nnode;
extern char vtype[MAXVAL];
extern int vx[MAXVAL], vy[MAXVAL];
extern int envvar[MAXENV], envval[MAXENV];
extern int envnext[MAXENV];
extern int efree;
extern int global_env, repl_env, quit_flag;
extern int repl_mode;
extern int atom_true, atom_false, atom_unit;
extern int atom_nil, atom_failure, atom_error;
int s_len(char *s);
int s_eq(char *a, char *b);
void out_s(char *s);
void out_n(int v);
void seterr(char *m);
int intern_atom(char *s, int len);
int intern_var(char *s, int len);
int intern_str(char *s, int len);
int newnode(int type, int a, int b, int c);
void gc_collect(void);
void gc_mark_val_ext(int v);
void gc_mark_env_ext(int e);
int val_alloc(int type, int x, int y);
int mkint(int v);
int mkatom(int a);
int mknil(void);
int mkunit(void);
int mkbool(int b);
int mkcons(int h, int t);
int mkvar(void);
int mkstrval(int stridx);
int deref(int v);
int is_det(int v);
int unify(int a, int b);
int val_eq_det(int a, int b);
int env_lookup(int env, int var);
int env_extend(int var, int val, int env);
void rpush(int v);
void rpop(void);
void rootstk_update(int v);
void erpush(int e);
void erpop(void);
void print_val(int v, int depth);
void print_show(int v);
int truthy(int v);
void toz_init(void);
int load_file(char *file, char *buf, int cap);
int rec_field(int rec, int key, int isatom);
int list_len_det(int v);

/* toz2.c: lexer (overlay) */
enum { OP_ADD = 1, OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE, OP_AND, OP_OR, OP_NEG, OP_NOT, OP_AT };
enum { V_INT = 1, V_ATOM, V_NIL, V_CONS, V_REC, V_VAR, V_CELL, V_PORT, V_FUN, V_BUILTIN };
enum { F_SEQ = 1, F_BIN, F_UN, F_CONS, F_LIST, F_REC, F_CALL, F_UNIFY, F_IF, F_CASE, F_FOR, F_WHILE, F_TRY, F_RAISE, F_ASSIGN, F_FEAT, F_LISTOP };
enum { TS_FREE = 0, TS_RUN, TS_WAIT, TS_SLEEP, TS_DONE };
#define T_EOF 0
#define T_ATOM 1
#define T_VAR 2
#define T_NUM 3
#define T_STR 4
#define T_SYM 5
#define T_ANON 6
extern char *lx_sp;
extern int lx_tok, lx_tokval, lx_line;
extern char lx_tokbuf[64];
extern int lx_toksym;
void lex_init(char *src);
void lex_next(void);
int accept_sym(int s);
int accept_kw(char *s);
int is_kw(char *s);
void expect_sym(int s, char *m);
void expect_kw(char *s);

/* toz6.c: parser (overlay) */
int parse_program(char *src);
int parse_repl(char *src);

/* toz3.c: evaluator + scheduler (resident) */
extern int tstatus[MAXTHREAD];
extern int tfp[MAXTHREAD], tmode[MAXTHREAD];
extern int tnode[MAXTHREAD], tenv[MAXTHREAD];
extern int tresult[MAXTHREAD], texc[MAXTHREAD];
extern int tsleep[MAXTHREAD], tick, cur;
extern char fkind[MAXTHREAD][MAXFRAME];
extern char fstate[MAXTHREAD][MAXFRAME];
extern int fnode[MAXTHREAD][MAXFRAME];
extern int fenv[MAXTHREAD][MAXFRAME];
extern int fval[MAXTHREAD][MAXFRAME];
extern int fval2[MAXTHREAD][MAXFRAME];
extern int fidx[MAXTHREAD][MAXFRAME];
extern int farg[MAXTHREAD][MAXFRAME][MAXARG];
extern int main_error, exc_out;
int run_seq(int node, int env);
int spawn_thread(int node, int env);
void wake_all(void);
void raise_exc(int p, int v);
void start_eval(int p, int node, int env);
void start_return(int p, int v);
int push_frame(int p, int kind, int node, int env);
void apply_value(int p, int funv, int *args,
                 int arity);
void gc_mark_roots(void);
void eval_node(int p);
void frame_return(int p);
int frame_return_a(int p);
void frame_return_b(int p);
int need_int(int p, int v, int *out);
void suspend_thread(int p);
void raise_atom(int p, int atom);

/* toz4.c: builtins (overlay) */
/* returns 1 done (*out set), 0 suspend,
 * -1 exception raised, 2 start listop,
 * 3 slept (Delay; do not call again) */
int builtin_call(int p, int id, int *args,
                 int arity, int *out);
int str_to_list(char *s);

/* toz7.c: pattern match + list ops (overlay) */
/* match_case: 1 matched (clause/env out),
 * 0 no clause, -1 suspend (need binding) */
int match_case(int node, int val, int env,
               int *clause_out, int *env_out);
void listop_step(int p, int f);
void listop_init(int p, int id, int *args,
                int arity);

/* toz5.c: main (overlay) */
int toz_main(int argc, char **argv);
