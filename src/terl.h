/* terl.h - Tiny Erlang (TERL) shared header.
 * Erlang subset for TapeOS: processes are the
 * core (spawn / ! / receive, selective receive,
 * links, cooperative scheduler), plus pattern
 * matching function clauses, guards, case/if,
 * lists/tuples/atoms, fun closures and the
 * io/lists BIF subset.  Integers are 16-bit;
 * strings are lists of integers as in Erlang.
 * See docs/lang-tinyerlang.md for the symmetry
 * matrix and the empty cells (floats, maps,
 * binaries, records, distribution, OTP). */
#define NULL 0
#define SRCSZ 1536
#define MAXNODE 450
#define MAXVAL 600
#define MAXENV 300
#define MAXATOM 80
#define ATOMLEN 12
#define MAXVAR 80
#define VARLEN 10
#define MAXFUNC 48
#define MAXPROC 4
#define MAXFRAME 32
#define MAXARG 6
#define MAXMSG 16
#define STRPOOL 512
#define MAXSTR 48
#define K_CURDRV 0xE904
#define K_NAMEBUF 0xE358

/* AST node kinds */
enum { N_INT = 1, N_ATOM, N_VAR, N_STR, N_NIL,
       N_CONS, N_TUPLE, N_CALL, N_BINOP, N_UNOP,
       N_MATCH, N_CASE, N_IF, N_RECV, N_FUN,
       N_SEND, N_CLAUSE, N_ALIAS, N_ANON };
/* operators */
enum { OP_ADD = 1, OP_SUB, OP_MUL, OP_DIV,
       OP_REM, OP_EQ, OP_NE, OP_LT, OP_LE,
       OP_GT, OP_GE, OP_APPEND, OP_SUBTRACT,
       OP_BAND, OP_BOR, OP_BXOR, OP_BSL, OP_BSR,
       OP_AND, OP_OR, OP_XOR, OP_ANDALSO,
       OP_ORELSE, OP_NEG, OP_NOT, OP_BNOT };
/* value kinds */
enum { V_INT = 1, V_ATOM, V_NIL, V_CONS,
       V_TUPLE, V_PID, V_FUN };
/* frame kinds */
enum { F_SEQ = 1, F_BIN, F_UN, F_CALL, F_CONS,
       F_TUPLE, F_CASE, F_GUARD, F_RECV, F_SEND,
       F_CLAUSE, F_LISTOP, F_MATCH };
/* process status */
enum { PS_FREE = 0, PS_RUN, PS_WAIT, PS_DONE };
/* clause-trial continuation kinds (F_GUARD idx) */
enum { CK_CASE = 1, CK_IF, CK_RECV, CK_CALL };

#ifdef TE_HOST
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

/* terl.c: common, values, printing */
extern char srcbuf[SRCSZ];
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
extern int repl_env, quit_flag;
extern int atom_true, atom_false, atom_ok;
extern int atom_error, atom_normal, atom_eof;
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
int val_alloc(int type, int x, int y);
int mkint(int v);
int mkatom(int a);
int mknil(void);
int mkcons(int h, int t);
int mkstrval(int stridx);
int mklist2(int a, int b);
int list_len(int v);
int list_nth(int v, int i);
int list_reverse_into(int v, int acc);
int env_lookup(int env, int var);
int env_extend(int var, int val, int env);
void rpush(int v);
void rpop(void);
void erpush(int e);
void erpop(void);
int val_eq(int a, int b);
void print_val(int v, int depth);
int truthy(int v);
void terl_init(void);
int load_file(char *file, char *buf, int cap);

/* terl2.c: lexer + parser */
extern int funcatom[MAXFUNC], funcarity[MAXFUNC];
extern int funcclauses[MAXFUNC], nfunc;
int parse_module(char *src);
int parse_repl_expr(char *src, int *node_out);
int find_func(int atom, int arity);

/* terl3.c: evaluator + scheduler */
extern int pstatus[MAXPROC];
extern int main_done;
int run_program(int entry_atom, int entry_arity,
                int args_val);
int eval_repl(int node);
int spawn_proc(int clauses, int env);
int send_msg(int pid, int msg);
int proc_alive(int pid);
void kill_proc(int pid, int reason, int linked_only);
int cur_pid(void);

/* terl4.c: BIFs + main */
int bif_call(int mod, int atom, int arity,
             int *args, int *out, int *special);
int terl_main(int argc, char **argv);

enum { T_EOF = 0, T_ATOM, T_VAR, T_NUM, T_STR,
       T_SYM, T_ANON };
int parse_primary(void);
/* internal cross-TU (split for CC relocation
 * cap; not a public interface) */
extern char *lx_sp;
extern int lx_tok, lx_tokval, lx_tokline, lx_line;
extern char lx_tokbuf[64];
extern int lx_toksym, lx_anon;
void lex_next(void);
int is_atom_kw(char *s);
int accept_sym(int s);
void expect_sym(int s, char *m);
int parse_pattern(void);
int parse_args(void);
int parse_expr(void);
int parse_body(void);
int parse_guard(void);
int parse_clauses(int with_patterns);
extern int pfp[MAXPROC], pmode[MAXPROC];
extern int pnode[MAXPROC], penv[MAXPROC];
extern int presult[MAXPROC], plink[MAXPROC];
extern int pexit[MAXPROC];
extern int mailbox[MAXPROC][MAXMSG];
extern int mboxn[MAXPROC], tick, cur;
extern char fkind[MAXPROC][MAXFRAME];
extern char fstate[MAXPROC][MAXFRAME];
extern int fnode[MAXPROC][MAXFRAME];
extern int fenv[MAXPROC][MAXFRAME];
extern int fval[MAXPROC][MAXFRAME];
extern int fval2[MAXPROC][MAXFRAME];
extern int fidx[MAXPROC][MAXFRAME];
extern int farg[MAXPROC][MAXFRAME][MAXARG];
int push_frame(int p, int kind, int node, int env);
void start_eval(int p, int node, int env);
void start_return(int p, int v);
int match_pat(int pat, int v, int env);
int check_dups(int env, int base);
int try_clause(int p, int clause, int kind);
int begin_trial(int p, int clauses, int kind,
                int base_env, int value, int *args,
                int arity);
void apply_named(int p, int mod, int atom,
                 int *args, int arity);
void apply_value(int p, int funv, int *args,
                 int arity);
void remove_msg(int p, int idx);
void step(int p);
int binop_eval(int op, int a, int b);
void listop_step(int p, int f);
void rootstk_update(int v);
void rootstk_update2(int v);
int atom_is(int a, char *s);
int need_int(int v);
void print_string_val(int v);
int str_to_list(char *s);
int list_to_cstr(int v, char *buf, int cap);
int bif_call2(int mod, int atom, int arity,
              int *args, int *out, int *special);
extern int listop_op, listop_fun;
extern int listop_list, listop_acc;
int term_cmp_pub(int a, int b);
int list_append_pub(int a, int b);
void link_procs(int a, int b);
void unlink_procs(int a, int b);
int spawn_named(int mod, int fun, int args, int link);
void gc_mark_val_ext(int v);
void gc_mark_env_ext(int e);
int term_cmp(int a, int b);
int list_append(int a, int b);
