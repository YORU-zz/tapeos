/* cc.h - CC (full K&R C) compiler shared header.
   CC reads preprocessed text only; the
   preprocessor is the separate CPP command
   (src/cpp*.c, split out 2026-12-17).
   The compiler source itself is written in the subset
   it compiles most reliably (no struct/enum/typedef/
   switch/goto/long in its own source).

   Kept deliberately slim: every declaration here costs
   symbol-table and string-pool space in every TU when
   CC compiles itself, so this header carries only the
   constants, the platform layer, the tables and the
   globals.  Function declarations live at the top of
   each ccNN.c, listing only what that TU calls. */
#define MAXSYM 320
#define MAXTYPE 256
#define MAXSTRUCT 40
#define MAXFIELD 160
#define MAXLABEL 512
#define MAXRELOC 768
#define MAXSCOPE 32

/* big-buffer regions (GRAM on TOS, RAM on host) */
#define RG_PP 0
#define RG_CODE 1
#define RG_DATA 2
#define RG_RELOC 3
#define RG_LABEL 4
#define RG_POOL 5
#define PP_MAX 20480
#define CODE_MAX 12288
#define DATA_MAX 3072
#define POOL_MAX 4096
/* EMM-backed big buffer (89,088 bytes total):
   each region stays below 32768 because lengths
   and indices are 16-bit ints.  The host build
   always uses these limits. */
#define PP_MAX_EMM 31744
#define CODE_MAX_EMM 24576
#define DATA_MAX_EMM 8192
#define POOL_MAX_EMM 8192
#define MAXLABEL_EMM 1024
#define MAXRELOC_EMM 1536

/* type kinds */
#define TY_VOID 0
#define TY_CHAR 1
#define TY_SHORT 2
#define TY_INT 3
#define TY_LONG 4
#define TY_UCHAR 5
#define TY_USHORT 6
#define TY_UINT 7
#define TY_ULONG 8
#define TY_FLOAT 9
#define TY_PTR 10
#define TY_ARRAY 11
#define TY_FUNC 12
#define TY_STRUCT 13
#define TY_UNION 14
#define TY_ENUM 15

/* symbol kinds */
#define SY_GLOBAL 1
#define SY_LOCAL 2
#define SY_PARAM 3
#define SY_FUNC 4
#define SY_ENUMC 5
#define SY_TYPEDEF 6
#define SY_LABEL 7

/* symbol flags */
#define SF_DEFINED 1
#define SF_STATIC 2
#define SF_EXTERN 4
#define SF_BSS 8
#define SF_DEAD 16

/* tokens */
#define TK_EOF 0
#define TK_NUM 256
#define TK_STR 257
#define TK_ID 258
#define TK_EQ 259
#define TK_NE 260
#define TK_LE 261
#define TK_GE 262
#define TK_AND 263
#define TK_OR 264
#define TK_INC 265
#define TK_DEC 266
#define TK_SHL 267
#define TK_SHR 268
#define TK_ARROW 269
#define TK_ELLIPSIS 270
#define TK_ADDEQ 271
#define TK_SUBEQ 272
#define TK_MULEQ 273
#define TK_DIVEQ 274
#define TK_MODEQ 275
#define TK_ANDEQ 276
#define TK_OREQ 277
#define TK_XOREQ 278
#define TK_SHLEQ 279
#define TK_SHREQ 280

/* platform layer (hostplat.c / tosplat.c) */
int pf_init(void);
int pf_read_open(char *name);
int pf_read_getc(void);
void pf_read_close(void);
int pf_write_open(char *name);
void pf_write_putc(int c);
int pf_write_close(void);
void pf_con_putc(int c);
int big_get(int region, int idx);
void big_put(int region, int idx, int v);

/* tables (platform-provided storage: scratch RAM on
   TOS, static arrays on host) */
extern int sym_name[];
extern int sym_type[];
extern int sym_off[];
extern int sym_val[];
extern char sym_kind[];
extern char sym_scope[];
extern char sym_flags[];
extern char ty_kind[];
extern int ty_base[];
extern int ty_size[];
extern int ty_count[];
extern int st_name[];
extern int st_size[];
extern int st_fstart[];
extern int st_fcount[];
extern char st_union[];
extern int fld_name[];
extern int fld_type[];
extern int fld_off[];
extern int fld_bit[];

/* compiler globals: defined once in cc00.c */
/* core / lexer / preprocessor state */
extern int pp_max;
extern int code_max;
extern int data_max;
extern int pool_max;
extern int label_max;
extern int reloc_max;
extern int nsym;
extern int ntype;
extern int nstruct;
extern int nfield;
extern int nlabel;
extern int nreloc;
extern int pool_len;
extern int code_len;
extern int data_len;
extern int bss_len;
extern int pp_len;
extern int pp_pos;
extern int tok;
extern int tok_val;
extern int tok_val_hi;
extern int tok_islong;
extern int tok_isuns;
extern int tok_isfloat;
extern unsigned int num_lo;
extern unsigned int num_hi;
extern int tok_line;
extern char tok_id[64];
extern int tok_str_off;
extern int tok_str_len;
extern char tok_str[256];
extern int cur_line;
extern int err_count;
extern int scope_depth;
extern int local_off;
extern int param_off;
extern int break_label;
extern int cont_label;
extern int ret_label;
extern int cur_func_type;
extern int ret_buf_off;
extern int in_func;
extern char mod_name[32];
extern int gen_off;
extern int opt_level;
extern int opt_size;
extern int pp_subst[8];
extern int pp_nsubst;
extern int pp_jr_target;
extern int pp_span;
extern int tok_pos;
extern int err_suppress;
extern int tok_limit;
/* declaration state */
extern int decl_is_static;
extern int decl_is_extern;
extern int decl_is_typedef;
extern int decl_param_types[16];
extern char decl_param_names[256];
extern int decl_nparam;
extern int decl_variadic;
/* nested parameter lists (a function-pointer parameter
   inside a parameter list) parse into these scratch
   buffers so they cannot clobber decl_param_* while the
   outer list is still being built (2026-12-23, B40) */
extern int nest_param_types[16];
extern char nest_param_names[256];
extern int param_depth;
extern int npend;
extern int pend_off[64];
extern int pend_pool[64];
extern int pend_len[64];
/* expression state: primary value in HL, long in
   DE:HL (DE high); args pushed right-to-left,
   caller cleans up.  A simple primary emits no code
   at first: e_pending describes it and the consumer
   decides how to materialize it (direct IX load,
   ld de,... for a right operand, direct store for
   an assignment target, nothing for a direct call).
   e_lval/e_addr distinguish a pending lvalue from a
   pending address value (&x, decay). */
extern int e_type;
extern int e_lval;
extern int e_isconst;
extern int e_const;
extern int e_const_hi;
extern int e_sym;
extern int e_bit;
extern int e_pending;
extern int e_addr;
extern int e_off;
extern int e_simple;
extern int e_str;
extern int e_impure;
/* shape of the last comparison / && / || / ! seen,
   for condition-jump fusion in parse_condition */
extern int cmp_op;
extern int cmp_left_start;
extern int cmp_op_pos;
extern int cmp_right_start;
extern int cmp_right_end;
extern int cmp_level;
extern int cmp_uns;
extern int cmp_lt;
extern int cmp_rt;
extern int log_op;
extern int log_left_start;
extern int log_op_pos;
extern int log_right_start;
extern int log_right_end;
extern int not_start;
extern int not_operand_start;
extern int not_operand_end;
extern int e_sub_sym;
extern int e_sub_off;
extern int e_discard;
extern int discard_start;
extern int discard_end;
extern int inc_start;
extern int inc_end;
extern int prim_start;
extern int sub_base[14];
/* statement state */
extern int brk_stack[16];
extern int cont_stack[16];
extern int loop_depth;
extern int switch_vals[64];
extern int switch_labels[64];
extern int switch_depth;
extern int switch_default;
extern int switch_break;
extern int local_off_max;

int cc_main(int argc, char **argv);
