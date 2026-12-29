/* tperl.h - Tiny Perl shared header */
int __cc_conout(int c);
int __cc_getlin(char *buf, int max);
int __cc_cfio_open(char *name, int mode);
int __cc_cfio_close(void);
int __cc_cfio_getc(void);
int __cc_cfio_putc(int c);
int __cc_cfio_setup(int cap, char *ws);
int __cc_cfio_select(int handle);
#ifndef __CC__
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif
#define NULLP ((char *)0)
typedef struct Val {
    short ref;
    short len;
    short flg;          /* 1 = num is milli-scaled,
                           2 = array ref, 4 = hash
                           ref, 8 = scalar ref */
    long num;
    char s[1];
} Val;
typedef struct Arr {
    short ref;
    short n;
    short cap;
    Val **v;
} Arr;
typedef struct HEnt {
    Val *k;
    Val *v;
} HEnt;
typedef struct Hash {
    short ref;
    short n;
    short cap;
    short iter;
    HEnt *e;
} Hash;
typedef struct Sym {
    char name[16];
    Val *sv;
    Arr *av;
    Hash *hv;
    struct Sym *next;
} Sym;
typedef struct Sub {
    char name[24];
    char pkg[16];
    char *body;
} Sub;

#define MAXSYM 32
#define MAXSUB 16
#define MAXSCOPE 24
#define MAXFH 8
#define MAXARG 32
typedef struct ScopeEnt {
    Sym *sym;
    int kind;           /* 0 scalar 1 array 2 hash */
    void *old;
} ScopeEnt;
typedef struct FH {
    int used;
    int handle;         /* CFIO handle, 0 = console */
    int mode;           /* 1 read 2 write */
    int eof;
    char name[16];
} FH;
typedef struct SBuf {
    char *s;
    int n;
    int cap;
} SBuf;
#define RX_MAX 96
#define RX_CLASS_MAX 4
typedef struct RInst {
    short op;
    short a;
    short b;
} RInst;
#define LV_NONE 0
#define LV_SCALAR 1     /* lv_sym->sv */
#define LV_ELEM 2       /* lv_arr[lv_idx] */
#define LV_HELEM 3      /* lv_hash{lv_key} */
#define LV_ARRAY 4      /* lv_sym->av / lv_arr */
#define LV_HASH 5       /* lv_sym->hv / lv_hash */
#define LV_LIST 6       /* lv_list[] descriptors */
#define LV_DEREF 7      /* $$lv_ref */
typedef struct LvEnt {
    int kind;
    Sym *sym;
    Arr *arr;
    Hash *hash;
    int idx;
    Val *key;
} LvEnt;
typedef struct FHName {
    char name[16];
    int fh;
} FHName;
#ifdef __CC__
#define ARENA ((char *)0x8700)
#define ARENA_SZ 2304
#define HDRSZ 2
#else
extern char arena_buf[];
#define ARENA arena_buf
#define ARENA_SZ 262144
#define HDRSZ 4
#endif
extern Sym sympool[MAXSYM];
extern int nsym;
extern Sub subpool[MAXSUB];
extern int nsub;
extern char *p;
extern char *script_base;
extern char *cur_src_start;
extern int flow;
extern Val *retv;
extern Val *lastv;
extern char curpkg[24];
extern int exitcode;
extern char errmsg[64];
extern long lineno_dollar;
extern unsigned long rng_state;
extern int regex_steps;
extern char *heap_base;
extern char *heap_top;
extern int out_prev;
extern ScopeEnt scopepool[MAXSCOPE];
extern int nscope;
extern FH fhs[MAXFH];
extern int cfio_ready;
extern int diamond_idx;
extern int diamond_fh;
extern char *cap_base;
extern int cap_s[10];
extern int cap_e[10];
extern int cap_n;
extern int cap_len;
extern int interp_mode;
extern RInst rx_code[RX_MAX];
extern int rx_n;
extern unsigned char rx_class[RX_CLASS_MAX][32];
extern int rx_nclass;
extern char *rx_pat;
extern int rx_icase;
extern int rx_dotall;
extern Val *g_pos_lhs;
extern int g_pos;
extern int rx_groups;
extern char *rx_str;
extern int rx_len;
extern int rx_slots[20];
extern int lv_kind;
extern Sym *lv_sym;
extern Arr *lv_arr;
extern Hash *lv_hash;
extern int lv_idx;
extern Val *lv_key;
extern Val *lv_ref;
extern LvEnt lv_list[16];
void lv_copy(LvEnt *d, LvEnt *s);
extern int lv_nlist;
extern Val *list_res[MAXARG];
extern Val *assign_vals[MAXARG];
extern LvEnt assign_llist[16];
extern int list_n;
extern int list_flag;
extern int want_list;
extern Val *retlist[MAXARG];
extern int retlist_n;
extern Val *list_scalar;
extern FHName fhnames[16];
extern int nfhnames;
extern char *begin_bodies[8];
extern int nbegin;
extern char *end_bodies[8];
extern int nend;
int slen(char *s);
int scmp(char *a, char *b);
int sncmp(char *a, char *b, int n);
void scpy(char *d, char *s);
void sncpy(char *d, char *s, int n);
int isdig(int c);
int isalpha_(int c);
int isalnum_(int c);
void smove(void *d, void *src, int n);
int tolower_(int c);
int toupper_(int c);
void heap_init(char *base, char *top);
char *halloc(int n);
void hfree(char *ptr);
void out_ch(int c);
void out_str(char *s);
void out_val(Val *v);
void vparse_num(Val *v);
Val *val_alloc(int len);
Val *vnew(char *s, int len);
Val *vstr(char *s);
char *fmt_long(long n, char *buf);
Val *vnum_long(long n);
Val *vmilli_long(long m);
/* CC does not widen int args to long at calls;
 * force the cast at every call site. */
#define vnum(x) vnum_long((long)(x))
#define vmilli(x) vmilli_long((long)(x))
Val *vinc(Val *v);
void vdec(Val *v);
int vtrue(Val *v);
long v_milli(Val *v);
int v_numcmp(Val *a, Val *b);
Arr *arr_new(void);
void arr_grow(Arr *a, int need);
void arr_push(Arr *a, Val *v);
void arr_set(Arr *a, int idx, Val *v);
Val *arr_get(Arr *a, int idx);
void arr_clear(Arr *a);
void arr_dec(Arr *a);
Hash *hash_new(void);
int hash_find(Hash *h, char *key, int klen);
Val *hash_get(Hash *h, Val *key);
void hash_set(Hash *h, Val *key, Val *v);
void hash_clear(Hash *h);
void hash_dec(Hash *h);
Val *vref_arr(Arr *a);
Val *vref_hash(Hash *h);
Sym *sym_find(char *name);
Sym *sym_get(char *name);
void qualify(char *name, char *out);
Sym *var_sym(char *name);
Arr *sym_arr(Sym *s);
Hash *sym_hash(Sym *s);
void scope_push(Sym *s, int kind);
void scope_restore(int mark);
void cfio_init(void);
int fh_open(char *name, int mode);
int fh_close(int i);
int fh_getc(int i);
void fh_putc(int i, int c);
void fh_write(int i, Val *v);
Val *fh_readline(int i);
Val *diamond_readline(void);
void skip(void);
int at_eof(void);
int peek_ch(int c);
int eat_ch(int c);
void expect_ch(int c);
int read_ident(char *buf, int max);
int peek_word(char *w);
int eat_word(char *w);
int is_keyword(char *w);
int err_line(char *pos);
void die_msg(char *m);
void sb_init(SBuf *b);
void sb_addn(SBuf *b, char *s, int n);
void sb_add(SBuf *b, char *s);
void sb_ch(SBuf *b, int c);
Val *sb_val(SBuf *b);
Val *cap_val(int i);
Val *interp(char *s, int len);
int rx_emit(int op, int a, int b);
void class_set(int ci, int c);
int class_test(int ci, int c);
int rx_class_escape(int c, int ci);
int rx_newclass(void);
int rx_escape_char(int c);
int rx_atom(void);
void rx_piece(void);
void rx_compile_alt(void);
int rx_vm(int pc, int pos);
int regex_match(char *pat, char *str,
                       int len, int from, int icase);
void lv_clear(void);
Val *lv_get(void);
void lv_set(Val *v);
char *read_delimited(int close, int *outlen);
int close_delim(int c);
Val *single_quote_val(char *s, int len);
void set_list(Val **vals, int n);
Val *list_to_scalar(void);
Val *eval_var(int sigil, int ctx);
Val *eval_primary(int ctx);
Val *regex_op(Val *lhs, int negate, int ctx);
Val *num_binop(int op, Val *a, Val *b);
int str_cmp_val(Val *a, Val *b);
void skip_expr(void);
Val *eval_unary(int ctx);
int op_prec(char *op, int *oplen);
void skip_bin(int minprec);
Val *eval_bin(int minprec, int ctx);
Val *eval_ternary(int ctx);
int eval_decl(int scoped);
Val *eval_assign_core(int ctx);
Val *eval_assign(int ctx);
Val *eval_expr(int ctx);
int eval_list(Val **out, int max);
int fh_by_name(char *name);
void fh_register(char *name, int fh);
Val *fh_marker(int fh);
int fh_of_val(Val *v);
int parse_args(Val **out, int max);
void free_args(Val **vals, int n);
Val *arg_or_us(Val **vals, int n, int i);
Val *do_sprintf(Val *fmt, Val **args, int n);
char *block_end(char *body);
Val *exec_block_value(char *body);
Sub *sub_find(char *name);
Val *call_sub_ctx(Sub *sub, Val **args,
                         int n, int ctx);
Val *call_sub(char *name, Val **args, int n);
int is_builtin(char *name);
char *parse_block_body(void);
Val *builtin_a(char *name, int ctx);
Val *builtin_b(char *name, int ctx);
Val *builtin2_a(char *name, int ctx);
Val *builtin2_b(char *name, int ctx);
Val *builtin2_c(char *name, int ctx);
Val *builtin3_a(char *name, int ctx);
Val *builtin3_b(char *name, int ctx);
Val *builtin3_c(char *name, int ctx);
Val *builtin(char *name, int ctx);
Val *builtin2(char *name, int ctx);
Val *builtin3(char *name, int ctx);
void register_sub(char *name, char *pkg,
                         char *body);
void exec_stmt_or_block(void);
void exec_block(void);
char *find_modifier(char *start, int *kind);
void exec_stmt(void);
void exec_one_stmt(void);
void prescan(char *src);
char *read_whole_file(char *name, int *outlen);
void import_subs(char *modpkg,
                        Val **imports, int nimp,
                        int have_list);
Val *do_require(char *name, int is_use,
                       Val **imports, int nimp);
void module_use(int is_use);
char *libpath_str(void);
char *path_str(void);
void init_inc_env(void);
int tp_main(int argc, char **argv);
extern int tp_exec_ok;
extern char tp_exec_base[3];
