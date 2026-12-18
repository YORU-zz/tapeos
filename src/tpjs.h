/* tpjs.h - Tiny PocketJS shared header */
#define NULL 0
int __cc_conout(int c);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_blk_read(int drv, int rec, char *buf);
#define SRCSZ 2560
#define MAXVAR 48
#define MAXFUNC 16
#define MAXARR 12
#define MAXITEM 32
#define NAMELEN 16
#define STRPOOL 768
#define T_UNDEF 0
#define T_INT 1
#define T_STR 2
#define T_ARR 3
#define T_BOOL 4
#define T_NULL 5
typedef struct Val { int t; int n; char *s; } Val;
extern char srcbuf[SRCSZ];
extern char strpool[STRPOOL];
extern int strp;
extern char vname[MAXVAR][NAMELEN];
extern Val vval[MAXVAR];
extern int vframe[MAXVAR];
extern int nvar;
extern int curframe;
extern int nextframe;
extern int depth;
extern char fname[MAXFUNC][NAMELEN];
extern char fparams[MAXFUNC][64];
extern char *fbody[MAXFUNC];
extern int nfunc;
extern Val aitems[MAXARR][MAXITEM];
extern int alen[MAXARR];
extern int aused[MAXARR];
extern char *ep;
extern int eerr;
extern char *emsg;
extern int flow;
extern Val retval;
extern int exitcode;
extern int progargc;
extern char **progargv;
extern Val vstack[32];
extern int vsp;
extern Val argstack[128];
extern int argsp;
int s_len(char *s);
int s_eq(char *a, char *b);
void s_cpy(char *d, char *s);
void s_ncpy(char *d, char *s, int n);
void out_s(char *s);
void out_i(int v);
int is_name_start(int c);
int is_name_char(int c);
Val *mk(int t, int n, char *s);
Val *mkint(int n);
Val *mkundef(void);
void seterr(char *m);
char *pool_str(char *s, int len);
int new_arr(void);
int truthy(Val *v);
int to_int(Val *v);
void val_str(Val *v, char *buf, int cap);
void print_val(Val *v);
int find_var(char *name, int frame);
Val *get_var(char *name);
void set_var(char *name, Val *v);
int find_func(char *name);
void skip_ws(void);
int eat(char *tok);
int peek_tok(char *tok);
void read_name(char *name);
Val *parse_expr(void);
Val *parse_assign(void);
void exec_stmt(void);
void exec_block(void);
void skip_stmt(void);
void skip_block(void);
Val *call_user(int fi, Val *args, int nargs);
int parse_args(Val *args, int maxa);
Val *builtin(char *name, Val *args, int n, int *handled);
Val *member_call(Val *obj, char *name, Val *args, int n, int *handled);
int strcmp_(char *a, char *b);
Val *arith(Val *a, Val *b, int op);
Val *parse_add(void);
int val_eq(Val *a, Val *b, int strict);
