/* tgo.h - Tiny Go (TGO) shared header.
 * Go subset for TapeOS: goroutines and channels
 * are the core (cooperative scheduler, no
 * preemption), plus func/var/:=, if/for/switch,
 * slices, strings, fmt.Println/Print/Printf.
 * Values are 16-bit ints, strings, bools, slices
 * and channels.  See docs/lang-tinygo.md for the
 * symmetry matrix and empty cells. */
#define NULL 0
enum { VT_INT = 0, VT_STR = 1, VT_BOOL = 2, VT_SLICE = 3, VT_CHAN = 4, VT_NIL = 5, VT_FUNC = 6 };
#define OP_PUSH 1
#define OP_PUSHS 2
#define OP_PUSHB 3
#define OP_PUSHNIL 4
#define OP_LOADG 5
#define OP_STOREG 6
#define OP_LOADL 7
#define OP_STOREL 8
#define OP_ADD 9
#define OP_SUB 10
#define OP_MUL 11
#define OP_DIV 12
#define OP_MOD 13
#define OP_NEG 14
#define OP_NOT 15
#define OP_EQ 16
#define OP_NE 17
#define OP_LT 18
#define OP_LE 19
#define OP_GT 20
#define OP_GE 21
#define OP_AND 22
#define OP_OR 23
#define OP_XOR 24
#define OP_SHL 25
#define OP_SHR 26
#define OP_JMP 27
#define OP_JZ 28
#define OP_CALL 29
#define OP_GO 30
#define OP_RET 31
#define OP_POP 32
#define OP_DUP 33
#define OP_PRINTLN 34
#define OP_PRINT 35
#define OP_PRINTF 36
#define OP_LEN 37
#define OP_APPEND 38
#define OP_INDEX 39
#define OP_STOREIDX 40
#define OP_MKSLICE 41
#define OP_MKCHAN 42
#define OP_SEND 43
#define OP_RECV 44
#define OP_RECVOK 45
#define OP_CLOSE 46
#define OP_CAP 47
#define OP_GOSCHED 48
#define OP_PANIC 49
#define OP_HALT 50
#define OP_MKSLICEN 51
#define OP_SWAP 52
#define OP_CALLIND 53
#define OP_PUSHF 54
#define OP_TRYRECV 55
#define OP_TRYSEND 56
#define OP_DEFER 57
#define OP_GOIND 58
#define OP_SLICE 59
#define OP_DUP2 60
#define OP_PKG 61
#define OP_EXIT 62
#define OP_RANGENEXT 66
#define OP_CLOSURE 67
enum { T_EOF = 0, T_ID = 1, T_NUM = 2, T_STR = 3, T_SYM = 4 };
enum { TS_FREE = 0, TS_RUN = 1, TS_BLOCK = 2, TS_DONE = 3 };
#ifdef TG_HOST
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

#define SRCSZ 2048
#define MAXCODE 1024
#define MAXFUNC 32
#define MAXGLOB 32
#define MAXLOC 32
#define MAXTASK 4
#define MAXFRAME 12
#define MAXSTACK 48
#define MAXCHAN 8
#define CHANCAP 8
#define MAXSLICE 16
#define SLICECAP 32
#define MAXSTR 64
#define STRPOOL 768
#define NAMELEN 16

/* value types */

/* opcodes (prog[] holds op,arg pairs) */

extern char srcbuf[SRCSZ];
extern int prog[2048];
extern int ncode;
extern char funcname[MAXFUNC][NAMELEN];
extern int funcpc[MAXFUNC], funcnarg[MAXFUNC], nfunc;
extern char globname[MAXGLOB][NAMELEN];
extern int nglob;
extern int err, errline;
extern char *errmsg;
extern char strpool[STRPOOL];
extern int strpool_used;
extern int strtab[MAXSTR], nstr;

int s_len(char *s);
int s_eq(char *a, char *b);
void out_s(char *s);
void out_n(int v);
void seterr(char *m);
int intern_str(char *s, int len);
int compile_src(char *src);
int run_vm(void);
int load_file(char *file, char *buf, int cap);
extern int entrypc;
/* compiler shared state (tgo2.c/tgo3.c) */
extern int tok, toknum, tokline, toknl;
extern char toktext[64];
void lex_init(char *src);
void next_tok(void);
int is_sym(char *s);
int accept_sym(char *s);
void expect_sym(char *s);
int is_id(char *s);
int accept_id(char *s);
void expect_id(void);
int emit(int op, int arg);
void patch(int idx, int arg);
int find_func(char *name);
void copyname(char *d, char *s);
int find_glob(char *name);
int find_local(char *name);
int alloc_local(char *name);
void parse_expr(void);
void parse_block(void);
void parse_stmt(void);
void parse_call_args(int *argc);
int parse_type_zero(void);
extern int nloc, curdepth, in_init, iota_val;
extern int break_patches[64], nbreak;
extern int cont_patches[64], ncont;
extern int loop_depth;
void push_scope(void);
void pop_scope(void);

int cur_pc(void);
void emit_zero(int z);
void save_locals(void);
void restore_locals(void);
int finish_compile(void);
void reset_compiler(void);
int parse_func_literal(void);
void lex_mark(void);
void lex_rewind(void);

extern char capname[4][NAMELEN];
extern int capslot[4], ncap, in_anon;

extern int initprog[512];
extern int ninit;

/* resident state (tgo11.c) */
extern char *lp;
extern int lline;
extern char *save_lp;
extern int save_line, save_tok, save_num, save_tokline;
extern char save_text[64];
extern char locname[32][16];
extern int locdepth[32];
extern int scope_wm[16];
extern char saveloc[32][16];
extern int savenloc;
extern int savedepth[32], savecur;
extern int anon_counter, temp_counter;
extern char errbuf[64];
extern char glob_t[32];
extern int glob_v[32];
extern int sl_len[16], sl_used[16];
extern char sl_t[16][32];
extern int sl_v[16][32];
extern int nsl;
extern int ch_cap[8], ch_len[8];
extern int ch_head[8], ch_closed[8];
extern int ch_used[8];
extern char ch_t[8][8];
extern int ch_v[8][8];
extern int nch;
extern int task_state[4];
extern int task_wait[4];
extern int task_waitch[4];
extern int fr_func[4][12];
extern int fr_pc[4][12];
extern int fr_discard[4][12];
extern int fr_cl[4][12];
extern int cl_func[16], cl_ncap[16], cl_used[16];
extern char cl_at[16][4];
extern int cl_av[16][4];
extern int task_nfr[4];
extern char loc_t[4][12][32];
extern int loc_v[4][12][32];
extern char stk_t[4][48];
extern int stk_v[4][48];
extern int task_sp[4];
extern int def_f[4][12][2];
extern int def_n[4][12];
extern int def_argc[4][12][2];
extern char def_at[4][12][2][3];
extern int def_av[4][12][2][3];
extern int halted, exit_code;
extern int cur_task;
/* cross-TU compiler helpers */
void copy_tok(char *d);
int scan_stmt_form(void);
int scan_has_semi(void);
void store_name(char *name, int declare, int global);
void load_name(char *name);
void parse_var_decl(int global, int isconst);
void parse_assign_stmt(void);
void parse_go_defer(int isdefer);
void parse_if(void);
/* cross-TU VM helpers */
int wrap16(int v);
void push(int t, int v);
void popv(int *t, int *v);
int truthy(int t, int v);
char *str_of(int v);
int new_slice(void);
int new_chan(int cap);
void print_val(int t, int v);
int val_eq(int at, int av, int bt, int bv);
int str_cmp(char *a, char *b);
int concat_str(int a, int b);
int spawn_task(int fi, int argc, int *at, int *av, int cl);
char *str_find(char *a, char *b);
void parse_func_decl(void);
void skip_balanced(char *open, char *close);
void do_print(int argc, int newline, int isfmt);
void do_pkg(int arg);
int exec_call(int op, int arg, int t, int fr);
int exec_chan(int op, int arg, int t, int fr);
int try_send(int cht, int chv, int vt, int vv, int pop);
int try_recv(int cht, int chv, int okform);
int exec_slice(int op, int arg, int t, int fr);
