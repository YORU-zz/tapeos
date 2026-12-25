/* trust.h - Tiny Rust (TRUST) shared header.
 * Rust subset for TapeOS whose purpose is to
 * teach the feel of real Rust before ROS:
 * ownership and borrowing, let / let mut,
 * fn, match, Option / Result, println! macros.
 * String and Vec are move types; integers and
 * bool are Copy.  Borrow checking is dynamic
 * (lexical, at run time) with Rust-style error
 * codes and explanations.  See
 * docs/lang-tinyrust.md for the symmetry matrix
 * and empty cells (lifetimes, traits, cargo,
 * async, unsafe, full generics). */
#define NULL 0
#define SRCSZ 1664
#define MAXNODE 384
#define MAXNAME 64
#define NAMELEN 16
#define STRPOOL 512
#define MAXSTR 32
#define MAXVAL 192
#define MAXOBJ 48
#define MAXELEM 16
#define CHARPOOL 768
#define MAXBIND 96
#define MAXFN 32
#define MAXSTRUCT 8
#define MAXARGS 16
#define K_CURDRV 0xE904
#define K_NAMEBUF 0xE358

/* AST node kinds */
enum { N_NUM = 1, N_BOOL, N_STR, N_VAR, N_BIN,
       N_UN, N_CALL, N_METHOD, N_FIELD, N_INDEX,
       N_BLOCK, N_LET, N_ASSIGN, N_IF, N_WHILE,
       N_LOOP, N_FOR, N_MATCH, N_ARM, N_FNDEF,
       N_PARAM, N_RETURN, N_BREAK, N_CONTINUE,
       N_EXPR, N_MACRO, N_VEC, N_STRUCTLIT,
       N_FIELDINIT, N_CLOSURE, N_RANGE,
       N_WHILELET, N_IFLET, N_PAT };
/* binary operators */
enum { OP_ADD = 1, OP_SUB, OP_MUL, OP_DIV,
       OP_MOD, OP_EQ, OP_NE, OP_LT, OP_LE,
       OP_GT, OP_GE, OP_AND, OP_OR, OP_BITAND,
       OP_BITOR, OP_BITXOR, OP_SHL, OP_SHR };
/* unary operators */
enum { U_NEG = 1, U_NOT, U_REF, U_REFMUT,
       U_DEREF, U_TRY };
/* pattern kinds (N_PAT, a = kind) */
enum { P_WILD = 1, P_BIND, P_LIT, P_SOME,
       P_NONE, P_OK, P_ERR, P_RANGE, P_OR,
       P_PATH, P_TUPLE };
/* value kinds */
enum { V_UNIT = 0, V_INT, V_BOOL, V_STRLIT,
       V_STRING, V_REF, V_OPTION, V_RESULT,
       V_VEC, V_STRUCT, V_CLOSURE, V_RANGE };
/* object kinds */
enum { O_STRING = 1, O_VEC, O_STRUCT, O_BOX };
/* control flow */
enum { F_NORMAL = 0, F_BREAK, F_CONTINUE,
       F_RETURN };

#ifdef TRUST_HOST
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

extern char srcbuf[SRCSZ];
extern char secbuf[256];
extern int err, errline;
extern char errbuf[192];
extern char *errmsg;
extern char namebuf[MAXNAME][NAMELEN];
extern int nname;
extern char strpool[STRPOOL];
extern int strtab[MAXSTR], nstr, strpool_used;
extern char ntype[MAXNODE];
extern int na[MAXNODE], nb[MAXNODE], nc[MAXNODE];
extern int nnext[MAXNODE], nnode, nline[MAXNODE];
extern int argvals[MAXARGS], nargvals;
extern char *argstrs[MAXARGS];

int s_len(char *s);
int s_eq(char *a, char *b);
void out_s(char *s);
void out_n(int v);
void seterr(char *m);
void err_name(char *pre, int name, char *post);
int intern_name(char *s, int len);
int intern_str(char *s, int len);
int newnode(int type, int a, int b, int c);
void trust_init(void);
int run_program(int stmts, int repl);
int eval_top(int node);

/* trust2.c: lexer + parser helpers */
int parse_program(char *src);
extern char *pp;
extern int pline, no_struct;
void p_skip(void);
int p_starts(char *s);
int p_eat(char *s);
void p_expect(char *s);
int p_keyword(char *kw);
int p_eat_keyword(char *kw);
int p_ident(void);
int p_peek_ident(char *buf);
void p_type(void);
int p_pattern(void);
int p_pattern_or(int node);
int p_list_append(int head, int node);
/* trust6.c: expression + statement parser */
int p_expr(void);
int p_block(void);
int p_stmt(void);
int p_fn(int owner);
int p_struct_def(void);
/* trust3.c registries used by parser */
void reg_fn(int node);
void reg_struct(int name, int fields);
int is_struct_name(int name);
void reg_enum_variant(int name, int val);

/* trust3.c evaluator internals shared with
 * trust5.c builtins.  A value slot is
 * (kind, x, y, z): x = int / object / binding,
 * y = tag / mut flag / tuple flag, z = borrow
 * counted flag or element index + 1. */
extern char vk[MAXVAL];
extern int vx[MAXVAL], vy[MAXVAL];
extern int vz[MAXVAL], vtop;
extern char okind[MAXOBJ], olen[MAXOBJ];
extern char otype[MAXOBJ];
extern char ekind[MAXOBJ][MAXELEM];
extern int ex[MAXOBJ][MAXELEM];
extern int ey[MAXOBJ][MAXELEM];
extern char charpool[CHARPOOL];
extern int char_used;
extern int flow, flow_val, frame_base;
int newval(int kind, int x, int y);
int unitval(void);
int intval(int v);
int boolval(int v);
int copyval(int v);
int is_owned_kind(int kind);
int deref_val(int v);
char *str_chars(int v, int *len);
int make_string(char *s, int len);
int make_box(int inner);
int clone_val(int v);
void print_val(int v, int debug);
int val_truthy(int v);
int val_eq(int a, int b);
int eval(int node, int move_it);
int call_fn(int fidx, int argvals_list, int nargs,
            int self_val, int vmark);
int find_fn(int name);
int find_binding(int name);
void bind_pattern(int pat, int val, int move_it);
int match_pattern(int pat, int val, int bind_it);
void scope_pop(int mark);
int binding_count(void);
int eval_receiver(int node, int *bind_out,
                  int *mutref_out);
void check_mutable_receiver(int node, int bind,
                            int mutref);
int builtin_call(int name, int args);
int builtin_method(int recv_node, int recv,
                   int name, int args);
int macro_call(int name, int args);
void release_temps(int mark);
int call_closure_value(int clos, int arg);
void swap_bindings(int a, int b);
int eval_binop(int op, int a, int b, int node);
extern int arg_link[MAXVAL];
extern int argchain[16];
extern char capbuf[256];
extern int caplen;

extern int nobj;
extern int capture_obj;
extern int bname[MAXBIND], bkind[MAXBIND];
extern int bx[MAXBIND], by[MAXBIND], bz[MAXBIND];
extern char bmut[MAXBIND], bstate[MAXBIND];
extern char bshared[MAXBIND], bmutb[MAXBIND];
extern char bscope[MAXBIND], bactive[MAXBIND];
extern char brefcounted[MAXBIND];
extern int nbinding, scope_depth;
extern int fname[MAXFN], fparams[MAXFN];
extern int fbody[MAXFN], nfn;
extern int sname[MAXSTRUCT], sfields[MAXSTRUCT];
extern int nstruct;
extern int ename[64], eval_[64], nenum;
int find_struct(int name);
int newobj(int kind, int type);
int elem_val(int o, int idx);
void set_elem(int o, int idx, int v);
void release_ref_binding(int b);
int bind_new(int name, int val, int ismut);
void store_binding(int b, int val);
int read_var(int name, int move_it, int node);
int make_ref(int node, int mut);
int pattern_binds(int pat);
int exec_block(int node);
int exec_stmt(int node);
int do_assign(int node);
int call_closure(int clos, int args);
int eval_args(int args, int params, int self_val);
int eval_rest(int node, int move_it);
int eval_rest2(int node, int move_it);
/* trust4.c: main + script load */
int trust_main(int argc, char **argv);
int load_file(char *file, char *buf, int cap);
