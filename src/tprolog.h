/* tprolog.h - Tiny Prolog shared header */
#define NULL 0
int __cc_conout(int c);
int __cc_getlin(char *buf, int max);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_blk_read(int drv, int rec, char *buf);

#define HEAPN 1792
#define PERMN 896
#define MAXATOM 160
#define ATOMPOOL 896
#define MAXVARID 384
#define MAXCLAUSE 128
#define SRCSZ 2048
#define CONSZ 1536
#define MAXQVAR 24
#define COLLBUF 768
#define MAXCOLL 64

#define T_VAR 0
#define T_INT 1
#define T_ATOM 2
#define T_COMP 3
#define T_CONT 4
#define C_BARRIER 0
#define C_ONCE 1
#define C_NEG 2
#define C_FINDALL 3
#define C_FORALL 4
#define C_IF 5
#define C_MAPLIST 6
#define C_INCLUDE 7
extern int rand_state;

extern int hx[HEAPN];
extern int hy[HEAPN];
extern int perm_top;
extern int heap_top;
extern int alloc_perm;
extern char atompool[ATOMPOOL];
extern int atomoff[MAXATOM];
extern int natom;
extern int bindv[MAXVARID];
extern int trail[MAXVARID];
extern int trail_top;
extern int var_top;
extern int chead[MAXCLAUSE];
extern int cbody[MAXCLAUSE];
extern int cdel[MAXCLAUSE];
extern int nclause;
extern int dynatom[32];
extern int dynarity[32];
extern int ndyn;
extern char srcbuf[SRCSZ];
extern char conbuf[CONSZ];
extern int errflag;
extern char errmsg[64];
extern int haltflag;
extern int haltcode;
extern int suppress;
extern int solcount;
extern int depth;
extern int frame_counter;
extern int cut_frame;
int cut_pruned(int cp);
void cut_add(int barrier);
extern int stop_token;
extern int stop_active;
extern char qvname[MAXQVAR][16];
extern int qvvar[MAXQVAR];
extern int nqvar;
extern int progargc;
extern char **progargv;
extern int out_mode;
extern char collbuf[COLLBUF];
extern int coll_len;
extern int coll_off[MAXCOLL];
extern int ncoll;
extern int writeq_flag;

int s_len(char *s);
int s_eq(char *a, char *b);
void s_cpy(char *d, char *s);
void out_c(int c);
void out_s(char *s);
void out_i(int v);
void seterr(char *m);
int atom_intern(char *s, int len);
char *atom_name(int a);
int mk_node(int t, int v, int y);
int mk_var(void);
int mk_int(int v);
int mk_atom(int a);
int mk_comp(int a, int arity, int first);
int term_type(int t);
int term_val(int t);
int term_arity(int t);
int term_arg(int t, int i);
int deref(int t);
int is_list_term(int t);
int list_len(int t);
void trail_mark_restore(int mark);
int unify(int a, int b);
int term_equal(int a, int b);
int term_compare(int a, int b);
int copy_term_search(int t);
int copy_term_fresh(int t);
int copy_clause_pair(int head, int body);
int parse_text_term(char *text);
int sort_list_term(int t, int dedup);
void record_solution(void);
int solve_rest(int rest, int barrier);
int copy_term_perm(int t);
void print_term(int t);
void print_term_q(int t);
int eval_arith(int t);
extern int arith_ok;
int parse_sentence(char *text, int *pos);
int run_text(char *text, int interactive);
int solve(int t, int rest, int barrier);
int load_script(char *file, char *buf, int cap);
void load_prelude(void);
void init_state(void);
int builtin_dispatch(int t, int rest, int barrier, int *handled);
extern int atompool_top;
extern char *pp;
extern int npv;
extern int parse_query_vars;
extern int neg_found;
extern int forall_failed;
extern int consult_depth;
int parse_term_prec(int maxprec);
int mk_comp_args(int atom, int *args, int nargs);
int mk_cont(int subtype, int *args, int nargs);
int cont_arg(int t, int i);
int cont_rest(int t);
int mk_conj(int a, int b);
int solve_user(int t, int rest, int barrier,
               int atom, int arity);
int solve_cont(int t, int barrier);
int build_goal1(int pred, int arg);
int build_goal2(int pred, int a, int b);
int det(int ok, int rest, int barrier);
int arg_d(int t, int i);
int mk_list2(int a, int b);
int empty_list(void);
int list_from_atoms(char *s, int codes);
int codes_to_buf(int t, char *buf, int cap,
                 int atoms);
int is_ground(int t);
int collect_vars(int t, int *vars, int n);
void print_clause(int i);
int next_char(void);
int builtin_dispatch2(int t, int rest,
                      int barrier, int *handled);
int builtin_dispatch_mid(int t, int rest,
                         int barrier,
                         int *handled);
int builtin_dispatch3(int t, int rest,
                      int barrier, int *handled);
void skip_ws(void);
int parse_name_primary(int c);
int eval_bin(char *op, int a, int b);
int is_alpha(int c);
int is_alnum(int c);
int is_sym(int c);
extern char pvname[32][16];
extern int pvvar[32];
int builtin_dispatch4(int t, int rest,
                      int barrier, int *handled);
int parse_primary(void);
extern int cut_lo[64];
extern int cut_hi[64];
extern int ncut;
extern int copy_map_old[64];
extern int copy_map_new[64];
extern int copy_map_n;
extern char inbuf[128];
extern int inpos;
extern int inlen;
int tprolog_main(int argc, char **argv);
