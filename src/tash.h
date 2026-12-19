/* tash.h - TASH (Tiny ash) shared header.
 * POSIX sh compatible subset shell.  See
 * docs/lang-tash.md for the enumerated matrix. */
#define NULL 0
int __cc_conout(int c);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_blk_read(int drv, int rec, char *buf);
int __cc_getlin(char *buf, int max);
int __cc_fs_alloc(int flags, int *out);
int __cc_fs_commit(void);
int __cc_blk_write(int drv, int rec, char *buf);
int __cc_poke16(int addr, int val);

#define SRCSZ 1024
#define MAXTOK 128
#define TOKPOOL 768
#define MAXVAR 12
#define MAXFUNC 16
#define MAXFIELD 10
#define FIELDSZ 36
#define CAPSZ 128
#define INSZ 128

/* token types */
#define TK_WORD 1
#define TK_SEMI 2
#define TK_NL 3
#define TK_AND 4
#define TK_OR 5
#define TK_PIPE 6
#define TK_LP 7
#define TK_RP 8
#define TK_LB 9
#define TK_RB 10
#define TK_GT 11
#define TK_APP 12
#define TK_LT 13
#define TK_AMP 14
#define TK_DSEMI 15
#define TK_HEREDOC 16

#ifdef __CC__
#define srcbuf ((char *)0xD200)
#define cleanbuf ((char *)0xD600)
#define dot_buf ((char *)0xD200)
#define local_src ((char *)0xDA00)
#define cat_buf ((char *)0xDA00)
#define exp_inner ((char *)0xDC00)
#define exp_seg ((char *)0xDCC0)
#define dollar_buf ((char *)0xDD80)
#define dollar_word ((char *)0xDDE0)
#define dollar_expanded ((char *)0xDE40)
#define dollar_saveexp ((char *)0xDEA0)
#define line_buf ((char *)0xDF00)
#define save_args_buf ((char *)0xDF80)
#else
extern char srcbuf[SRCSZ];
extern char cleanbuf[SRCSZ];
extern char dot_buf[SRCSZ];
extern char local_src[512];
extern char cat_buf[512];
extern char exp_inner[192];
extern char exp_seg[192];
extern char dollar_buf[96];
extern char dollar_word[96];
extern char dollar_expanded[96];
extern char dollar_saveexp[96];
extern char line_buf[128];
extern char save_args_buf[360];
#endif
extern char tokpool[TOKPOOL];
extern int tokp;
extern int toktype[MAXTOK];
extern char *toktext[MAXTOK];
extern int ntok;

extern char vname[MAXVAR][16];
extern char vval[MAXVAR][FIELDSZ];
extern int vexp[MAXVAR];
extern int vframe[MAXVAR];
extern int nvar;
extern int curframe;
extern int nextframe;

extern char fname[MAXFUNC][16];
extern int fstart[MAXFUNC];
extern int fend[MAXFUNC];
extern int nfunc;

extern char fields[MAXFIELD][FIELDSZ];
extern int nfields;
extern int last_status;
extern int flow;
extern int flow_n;
extern int ret_status;
extern int exit_status;
extern int loop_depth;
extern int func_depth;
extern int errexit;
extern int nounset;
extern int xtrace;
extern int errflag;
extern char errmsg[64];
extern char posname[16];
extern char posargs[6][FIELDSZ];
extern int npos;

extern char capbuf[CAPSZ];
extern int caplen;
extern int capon;
extern char inbuf[INSZ];
extern char heredoc_body[4][128];
extern char *ap;
extern char test_buf[64];
extern char *exp_names[24];
extern char save_pool[TOKPOOL];
extern int save_type[MAXTOK];
extern char *save_text[MAXTOK];
extern int save_func_s[MAXFUNC];
extern int save_func_e[MAXFUNC];
extern char save_fields[MAXFIELD][FIELDSZ];
extern char save_exp[128];
extern int heredoc_quoted[4];
extern int nheredoc;
extern int heredoc_idx;
void expand_heredoc(int idx, char *out, int cap);
extern int inpos;
extern int inlen;
extern int inon;

int s_len(char *s);
int s_eq(char *a, char *b);
void s_cpy(char *d, char *s);
void s_ncpy(char *d, char *s, int n);
int s_cmp(char *a, char *b);
void out_s(char *s);
void out_c(int c);
void out_i(int v);
int is_name_start(int c);
int is_name_char(int c);
int is_digit(int c);
int atoi_(char *s);
void itoa_(int v, char *buf);

int tokenize(char *src);
char *get_var(char *name);
void set_var(char *name, char *val);
void set_var_exp(char *name, char *val, int exp);
int unset_var(char *name);
void expand_word(char *raw, int split);
int arith_eval(char *expr);
void exp_save(char *buf, int *len);
void exp_restore(char *buf, int len);
int exec_list(int s, int e);
int exec_list_str(char *src);
int call_function(int fi, int argc, char **argv);
int run_builtin(int argc, char **argv, int *handled);
int exec_command_dispatch(int argc, char **argv,
                          int has_out, char *redir_out,
                          int redir_append, int has_in,
                          char *redir_in);
int test_eval(int argc, char **argv);
int pattern_match(char *pat, char *str);
int load_file(char *file, char *buf, int cap);
int __cc_host_open(char *name, int mode);
int __cc_host_getc(int h);
int __cc_host_putc(int h, int c);
int __cc_host_close(int h);
int write_file(char *file, char *data, int append);

extern char expbuf[128];
extern int exp_depth;
extern int call_depth;
extern int simple_depth;
extern char val_buf[96];
extern char save_val_buf[144];
extern char save_name_buf[64];
extern char pipebuf[CAPSZ];
extern char outdata_buf[CAPSZ];
extern char disp_savebuf[2][CAPSZ];
extern char disp_savein[2][INSZ];
extern int disp_depth;
extern char pipe_savebuf[2][CAPSZ];
extern char pipe_savein[2][INSZ];
extern int pipe_depth;
extern int explen;
char *preprocess_heredoc(char *src);
void expand_into(char *raw, int in_dq);
void expand_dollar(char **pp);
void exp_putc(int c);
void exp_puts(char *s);
void flush_field(int split, int quoted);
int find_close(char *p, int open, int close);
int is_word(int i, char *w);
int skip_sep(int i, int e);
int find_kw(int s, int e, char *kw);
int compound_end(int s, int e, char *open1,
                 char *open2, char *close);
int brace_end(int s, int e, int open_t, int close_t);
int exec_pipeline(int s, int e);
int exec_andor(int s, int e);
int exec_command(int s, int e);
int exec_compound(int s, int e, int *consumed);
int assign_split(char *w, char *name, char *val,
                 int *append);
int read_line_stdin(char *buf, int cap);
void print_escaped(char *s);
int run_builtin2(int argc, char **argv, int *handled);
int run_builtin3(int argc, char **argv, int *handled);
/* external execution (tash20.c): resident state
   set by ovl_init; ta_exec_base is the 24-bit
   EMM byte address of the snapshot area (12
   pages after the overlay cache in the one
   "TAOV" extent), ta_exec_ok = area held.  Without
   EMM external commands are refused with 126. */
extern int ta_exec_ok;
extern char ta_exec_base[3];
int exec_external(int argc, char **argv);
void add_tok(int type, char *start, int len);
