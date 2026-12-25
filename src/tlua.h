/* tlua.h - Tiny Lua shared header */
#define NULL 0
#ifdef TL_HOST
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
#define SRCSZ 2560
#define MAXVAR 64
#define MAXFUNC 16
#define MAXTAB 16
#define MAXITEM 16
#define NAMELEN 16
#define STRPOOL 1536
#define MAXDEPTH 24
#define MAXARGS 8
#define T_NIL 0
#define T_INT 1
#define T_STR 2
#define T_BOOL 3
#define T_TABLE 4
#define T_FUNC 5
#define T_BUILTIN 6
typedef struct Val { int t; int n; char *s; } Val;
typedef struct Lv {
    int kind; /* 0 none/call 1 var 2 index */
    char name[NAMELEN];
    Val tab;
    Val key;
} Lv;
extern char srcbuf[SRCSZ];
extern char strpool[STRPOOL];
extern int strp;
extern char vname[MAXVAR][NAMELEN];
extern Val vval[MAXVAR];
extern int vframe[MAXVAR];
extern int vlocal[MAXVAR];
extern int nvar;
extern int curframe;
extern int nextframe;
extern int depth;
extern char fparams[MAXFUNC][48];
extern char *fbody[MAXFUNC];
extern int fvararg[MAXFUNC];
extern char fcapname[MAXFUNC][NAMELEN];
extern Val fcapval[MAXFUNC];
extern int nfunc;
extern Val tkeys[MAXTAB][MAXITEM];
extern Val tvals[MAXTAB][MAXITEM];
extern int tlen[MAXTAB];
extern int tused[MAXTAB];
extern char *ep;
extern int eerr;
extern char *emsg;
extern int flow; /* 0 normal 1 break 3 return 4 exit */
extern int exitcode;
extern Val mvals[MAXARGS];
extern int mn;
extern Val vastack[32];
extern int vabase;
extern int van;
extern int expr_call;
extern Lv lv;
extern int progargc;
extern char **progargv;
extern Val vstack[64];
extern int vsp;
extern int rndseed;
int s_len(char *s);
int s_eq(char *a, char *b);
void s_cpy(char *d, char *s);
void s_ncpy(char *d, char *s, int n);
void out_s(char *s);
void out_i(int v);
int is_name_start(int c);
int is_name_char(int c);
void seterr(char *m);
void tl_set_error(char *m);
Val *mk(int t, int n, char *s);
Val *mknil(void);
Val *mkint(int n);
Val *mkbool(int n);
char *pool_str(char *s, int len);
char *pool_cstr(char *s);
int truthy(Val *v);
int parse_num_str(char *s, int *ok);
int to_int(Val *v, int *ok);
void int_str(int v, char *buf);
void val_str(Val *v, char *buf, int cap);
char *type_name(int t);
int val_eq(Val *a, Val *b);
int new_table(void);
int table_find(int ti, Val *key);
Val *table_get(Val *tab, Val *key);
void table_set(Val *tab, Val *key, Val *v);
int table_border(int ti);
int find_var(char *name, int frame);
Val *get_var(char *name);
void set_var(char *name, Val *v);
void push_local(char *name, Val *v);
void skip_ws(void);
int eat_kw(char *w);
int peek_kw(char *w);
int eat_ch(int c);
void read_name(char *name);
int is_keyword(char *name);
void skip_string_raw(void);
void skip_expr(void);
Val *parse_function_tail(void);
Val *parse_expr(void);
Val *parse_suffixed(void);
int parse_exprlist(Val *out, int max);
int parse_args(Val *args, int max);
Val *call_value(Val *f, Val *args, int nargs);
void exec_stmt(void);
void exec_block(void);
void skip_block(void);
int make_func(char *params, char *body, int vararg);
void skip_to_end(void);
Val *builtin_call(int code, Val *args, int nargs);
void register_builtins(void);
int load_script(char *file);
char *tl_parse_string(void);
int tl_parse_number(void);
Val *tl_arith(Val *a, Val *b, int op);
Val *tl_concat(Val *a, Val *b);
Val *tl_ret1(Val *v);
int tl_arg_int(Val *args, int nargs, int i, int def);
void tl_arg_str(Val *args, int nargs, int i, char *buf, int cap);
Val *tl_mkstr(char *s);
int tl_norm_index(int i, int len, int def);
Val *tl_str_format(Val *args, int nargs);
int tl_find_sub(char *s, char *pat, int start);
Val *tl_table_ctor(void);
Val *tl_do_print(Val *args, int nargs, int newline);
Val *tl_core2_builtin(int code, Val *args, int nargs);
void tl_truncate_locals(int snapshot);
void tl_exec_scoped_block(void);
void tl_set_capture(Val *v, char *name);
void tl_assign_lv(Lv *t, Val *v);
Val *tl_table_builtin(int code, Val *args, int nargs);
Val *tl_lib_builtin(int code, Val *args, int nargs);
