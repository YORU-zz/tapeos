/* tpython.h - Tiny Python shared header */
#define NULL 0
int __cc_conout(int c);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_blk_read(int drv, int rec, char *buf);
#define MAXLINE 80
#define SRCSZ 1536
#define MAXVAR 32
#define MAXFUNC 10
#define MAXLIST 8
#define MAXITEM 16
#define NAMELEN 13
#define STRPOOL 384
#define T_NONE 0
#define T_INT 1
#define T_STR 2
#define T_LIST 3
#define T_BOOL 4
#define T_MOD 5
#define T_FILE 6
#define PYFILE_CAP 512
#define PYFILE_MAX 1
typedef struct Val { int t; int n; char *s; } Val;
extern char srcbuf[SRCSZ];
extern char *ltext[MAXLINE];
extern int lindent[MAXLINE];
extern int nlines;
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
extern char fparams[MAXFUNC][48];
extern int fstart[MAXFUNC];
extern int fend[MAXFUNC];
extern int findent[MAXFUNC];
extern int nfunc;
extern Val litems[MAXLIST][MAXITEM];
extern int llen[MAXLIST];
extern int lused[MAXLIST];
extern char gname[16][NAMELEN];
extern int gframe[16];
extern int ngname;
extern char *ep;
extern int eerr;
extern char *emsg;
extern int curline;
extern int flow;
extern Val retval;
extern int exitcode;
extern int progargc;
extern char **progargv;
int s_len(char *s);
int s_eq(char *a, char *b);
void s_cpy(char *d, char *s);
void s_ncpy(char *d, char *s, int n);
void out_s(char *s);
void out_i(int v);
int is_name_start(int c);
int is_name_char(int c);
Val *mk(int t, int n, char *s);
Val *vcopy(Val *v);
extern Val vstack[16];
extern Val argstack[96];
extern int argsp;
extern int vsp;
Val *mkint(int n);
Val *mknone(void);
void seterr(char *m);
char *pool_str(char *s, int len);
int new_list(void);
int truthy(Val *v);
int to_int(Val *v);
void val_str(Val *v, char *buf, int cap, int repr);
void print_val(Val *v);
int find_var(char *name, int frame);
Val *get_var(char *name);
void set_var(char *name, Val *v);
int find_func(char *name);
void skip_ws(void);
int match(char *kw);
int starts_kw(char *p, char *kw);
char *strip_comment(char *p);
int peek_kw(char *kw);
void read_name(char *name);
Val *parse_expr(void);
int exec_range(int start, int end, int indent);
Val *call_user(int fi, Val *args, int nargs);
int parse_args(Val *args, int maxa);
Val *builtin(char *name, Val *args, int n, int *handled);
Val *parse_atom(void);
Val *slice_val(Val *v, int a, int b, int hasa, int hasb);
Val *parse_postfix(void);
Val *parse_power(void);
Val *parse_unary(void);
Val *arith(Val *a, Val *b, int op);
int val_eq(Val *a, Val *b);
int strcmp_(char *a, char *b);
int contains(Val *cont, Val *item);
int next_indent(int start, int end);
void do_assign(char *lhs, char *op);
void exec_simple(char *text);
/* B37 file objects (tpython7.c) */
extern char pyf_buf[PYFILE_MAX][PYFILE_CAP];
extern int pyf_len[PYFILE_MAX];
extern int pyf_pos[PYFILE_MAX];
extern int pyf_mode[PYFILE_MAX];
int pyf_flush(int idx);
int pyf_open(char *name, char *mode);
int pyf_read(int idx, char *buf, int cap,
             int count);
int pyf_readline(int idx, char *buf, int cap);
int pyf_write(int idx, char *data);
int pyf_close(int idx);
int pyf_closed(int idx);
int pyf_tell(int idx);
int pyf_seek(int idx, int pos);
