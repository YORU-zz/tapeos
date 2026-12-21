/* thsp.h - Tiny HSP shared header */
#define NULL 0
#ifdef TH_HOST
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

#define SRCSZ 1280
#define SCRSZ 768
#define MAXVAR 32
#define VARNAMELEN 16
#define MAXINTPOOL 128
#define MAXSTRSLOT 10
#define STRSLOTSZ 40
#define MAXLABEL 16
#define MAXFUNC 6
#define MAXPARAM 4
#define MAXDEFINE 6
#define MAXVAL 8
#define VALSTRSZ 48
#define K_CURDRV 0xE904
#define K_NAMEBUF 0xE358

/* token types */
#define T_EOF 0
#define T_EOL 1
#define T_ID 2
#define T_NUM 3
#define T_STR 4
#define T_LABEL 5
#define T_SYM 6
/* multi-char symbols (tokval) */
#define SY_EQ 256
#define SY_NE 257
#define SY_LE 258
#define SY_GE 259
#define SY_SHL 260
#define SY_SHR 261
#define SY_AND 262
#define SY_OR 263
#define SY_INC 264
#define SY_DEC 265
#define SY_AADD 266
#define SY_ASUB 267
#define SY_AMUL 268
#define SY_ADIV 269
#define SY_AMOD 270

/* flow codes */
#define FL_NORMAL 0
#define FL_BREAK 1
#define FL_CONTINUE 2
#define FL_RETURN 3
#define FL_END 4
#define FL_SWBREAK 5
#define FL_GOTO 6

extern char srcbuf[SRCSZ];
extern char *lexsrc;
extern int lexpos;
extern int lexline;
extern int toktype;
extern int tokval;
extern int tokfrac;
extern char toktext[VARNAMELEN + 8];
extern char tokstr[VALSTRSZ];
extern int err;
extern char *errmsg;
extern int errline;
extern int exitcode;
extern int flow;
extern int flowdepth;
extern int framedepth;
extern int progargc;
extern char **progargv;
extern int interactive;

/* variables */
extern char varname[MAXVAR][VARNAMELEN];
extern int vartype[MAXVAR]; /* 0 int 1 str */
extern int vardim1[MAXVAR];
extern int vardim2[MAXVAR];
extern int varoff[MAXVAR];
extern int nvar;
extern int intpool[MAXINTPOOL];
extern int nintpool;
extern char strpool[MAXSTRSLOT][STRSLOTSZ];
extern int nstrpool;

/* labels and user functions */
extern char labname[MAXLABEL][VARNAMELEN];
extern int labpos[MAXLABEL];
extern int nlabel;
extern char funcname[MAXFUNC][VARNAMELEN];
extern int funcpos[MAXFUNC];
extern int funcnparam[MAXFUNC];
extern char funcparam[MAXFUNC][MAXPARAM][VARNAMELEN];
extern int funcptype[MAXFUNC][MAXPARAM];
/* param types: 0 int 1 str 2 var 3 local */
extern int funcisvalue[MAXFUNC];
extern int nfunc;
extern char defname[MAXDEFINE][VARNAMELEN];
extern char deftext[MAXDEFINE][40];
extern int ndefine;
extern int enumval;

/* value stack */
extern int valtype[MAXVAL]; /* 0 int 1 str */
extern int valint[MAXVAL];
extern char valstr[MAXVAL][VALSTRSZ];
extern int nval;

/* system state */
extern int sys_stat;
extern char sys_refstr[VALSTRSZ];
extern int sys_strsize;
extern int notevar;
extern int rndseed;
extern int curx;
extern int cury;
extern int pendx;
extern int calldepth;
extern int gosubpos[16];
extern int gosubdepth[16];
extern int ngosub;
extern char linebuf[160];
extern char scratch[SCRSZ];

int s_len(char *s);
int s_eq(char *a, char *b);
int s_eqci(char *a, char *b);
void s_copy(char *d, char *s, int cap);
void s_cat(char *d, char *s, int cap);
int s_cmp(char *a, char *b);
int norm16(int v);
void out_s(char *s);
void out_n(int v);
void seterr(char *m);
void lex_next(void);
int lex_peek_type(void);
int lex_peek_sym(void);
void lex_save(int *pos, int *line);
void lex_restore(int pos, int line);
int is_sep(void);
void skip_seps(void);
int find_var(char *name);
int get_var(char *name);
int var_elem_count(int vi);
void var_alloc(int vi, int type, int d1, int d2);
int var_index(int vi, int i, int j);
int var_get_int(int vi, int idx);
char *var_get_str(int vi, int idx);
void var_set_int(int vi, int idx, int v);
void var_set_str(int vi, int idx, char *s);
void val_push_int(int v);
void val_push_str(char *s);
int val_pop_int(void);
void val_pop_str(char *buf, int cap);
void val_to_str(int vi2, char *buf, int cap);
int parse_expr(void);
int parse_args(int *isvar, int *varidx, int maxarg);
int find_func(char *name);
int call_func(int fi, int wantvalue);
int find_label(char *name);
int find_define(char *name);
void exec_block(int depth);
void exec_stmt(void);
void stmt_if(void);
void stmt_repeat(void);
void stmt_while(void);
void stmt_do(void);
void stmt_switch(void);
void do_goto(int isgosub);
void stmt_on(void);
int skip_to_end(char *kw1, char *kw2);
void skip_block_brace(void);
void skip_one_stmt(void);
int load_file(char *file, char *buf, int cap);
int expand_includes(char *dst, int cap);
void prescan(void);
void th_init(void);
int builtin_func(char *name);
int is_builtin_func(char *name);
void delay_ms(int ms);
int note_count(void);
void note_add(char *s, int idx);
void note_del(int idx);
void note_get(char *buf, int cap, int idx);
int exec_command(char *name);
int exec_command_peek(char *name);
int parse_index_pub(int vi);
extern char endkw[VARNAMELEN];
