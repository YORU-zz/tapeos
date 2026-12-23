/* tclas.h - Tiny classical languages shared
 * core: Tiny COBOL / Tiny FORTRAN / Tiny
 * Pascal interpreters for TapeOS, written
 * in C for CC.  Reproduction-side flavour
 * (language shelf), not a novel mechanism.
 *
 * CC measured constraints honoured: local
 * arrays stay <=120 bytes or are static,
 * no pointer arithmetic on local arrays
 * (use &b[i]), no buf[len++] subscript
 * assignment across the 256 boundary. */
#define NULL 0
int __cc_conout(int c);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_blk_read(int drv, int rec, char *buf);
#define SRCSZ 3840
#define MAXLINE 160
#define MAXVAR 48
#define NAMELEN 17
#define STRLEN 40
#define MAXARR 32
#define MODE_COBOL 1
#define MODE_FORT 2
#define MODE_PASCAL 3
extern char srcbuf[SRCSZ];
extern char *ltext[MAXLINE];
extern int nlines;
extern int mode;
extern char *ep;
extern int eerr;
extern char *emsg;
extern int curline;
extern int exitcode;
extern int progargc;
extern char **progargv;
extern int argpos;
extern int stopped;
extern char vname[MAXVAR][NAMELEN];
extern int vtype[MAXVAR]; /* 0 int 1 str */
extern int vival[MAXVAR];
extern char vsval[MAXVAR][STRLEN];
extern int vdim[MAXVAR];
extern int vaval[MAXVAR][MAXARR];
extern int vframe[MAXVAR];
extern int nvar;
extern int curframe;
int s_len(char *s);
int s_eq(char *a, char *b);
void s_cpy(char *d, char *s);
void s_ncpy(char *d, char *s, int n);
int upc(int c);
void out_s(char *s);
void out_i(int v);
void out_c(int c);
void seterr(char *m);
int find_var(char *name);
int make_var(char *name, int type, int dim);
int get_ival(char *name, int idx);
void set_ival(char *name, int idx, int v);
char *get_sval(char *name);
void set_sval(char *name, char *s);
void skip_ws(void);
int kw(char *w);
int peek_kw(char *w);
void read_name(char *name);
int parse_expr(void);
int parse_cmp(void);
void parse_str(char *buf, int cap);
int is_str_start(void);
void print_expr_list(int sep_space);
int next_arg_int(int *ok);
int next_arg_str(char *buf, int cap);
int load_script(char *file);
void split_lines(void);
void normalize(void);
/* Each entry links only its own front end
   (tclas2 COBOL / tclas3 FORTRAN / tclas4
   Pascal) plus the shared core; linking all
   three into every image cost ~10KB and left
   TPASCAL so little stack below the 0xE000
   seat that Pascal call depth 3 corrupted it
   (B40).  The expression parser reaches the
   Pascal procedure call through this hook,
   registered by run_pascal. */
extern int (*tclas_call_hook)(char *name,
                              int *handled);
int pascal_call(char *name, int *handled);
int run_cobol(void);
int run_fort(void);
int run_pascal(void);
int tclas_main(int m, int argc, char **argv,
               int (*run)(void));
