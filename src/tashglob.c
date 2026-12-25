/* tashglob.c - TASH resident globals */
#include "tash.h"
char tokpool[TOKPOOL];
int tokp;
int toktype[MAXTOK];
char *toktext[MAXTOK];
int ntok;
char vname[MAXVAR][16];
char vval[MAXVAR][FIELDSZ];
int vexp[MAXVAR];
int vframe[MAXVAR];
int nvar;
int curframe;
int nextframe;
char fname[MAXFUNC][16];
int fstart[MAXFUNC];
int fend[MAXFUNC];
int nfunc;
char fields[MAXFIELD][FIELDSZ];
int nfields;
int last_status;
int flow;
int flow_n;
int ret_status;
int exit_status;
int loop_depth;
int func_depth;
int errexit;
int nounset;
int xtrace;
int errflag;
char errmsg[32];
char posname[16];
char posargs[6][FIELDSZ];
int npos;
char capbuf[CAPSZ];
int caplen;
int capon;
char inbuf[INSZ];
char heredoc_body[4][64];
int heredoc_quoted[4];
int nheredoc;
int inpos;
int inlen;
int inon;


/* buffers that must survive overlay swaps */
char *ap;
char test_buf[36];
char save_pool[TOKPOOL];
int save_type[MAXTOK];
char *save_text[MAXTOK];
int save_func_s[MAXFUNC];
int save_func_e[MAXFUNC];
char save_fields[MAXFIELD][FIELDSZ];
char save_exp[64];

#ifndef __CC__
char srcbuf[SRCSZ];
char cleanbuf[SRCSZ];
char dot_buf[SRCSZ];
char local_src[512];
char cat_buf[512];
char line_buf[128];
#endif
char save_args_buf[360];

char expbuf[64];
int explen;

char pipebuf[CAPSZ];
char outdata_buf[CAPSZ];
char disp_savebuf[2][CAPSZ];
char disp_savein[2][INSZ];
int disp_depth;
char pipe_savebuf[2][CAPSZ];
char pipe_savein[2][INSZ];
int pipe_depth;

int exp_depth;
int call_depth;
int simple_depth;
char val_buf[48];

int heredoc_idx;

/* external-exec snapshot extent (tash20.c) */
int ta_exec_ok;
char ta_exec_base[3];

/* B27 state (tash21.c / tash19.c) */
char alias_name[MAXALIAS][16];
char alias_val[MAXALIAS][FIELDSZ];
int nalias;
int alias_depth;
char alias_active[3][16];
char trap_name[MAXTRAP][8];
char trap_act[MAXTRAP][40];
int ntrap;
int trap_running;
int go_pos;
int go_last_ind;
int glob_ok;
int glob_pending;
int nested_depth;
int save_ntok_g;
int save_tokp_g;
int outer_nfunc;
int ss_depth;
char ss_vname[MAXVAR][16];
char ss_vval[MAXVAR][FIELDSZ];
int ss_vexp[MAXVAR];
int ss_vframe[MAXVAR];
int ss_nvar;
int ss_curframe;
int ss_nextframe;
char ss_posargs[5][FIELDSZ];
char ss_posname[16];
int ss_npos;
int ss_fstart[MAXFUNC];
int ss_fend[MAXFUNC];
char ss_fname0[MAXFUNC];
int ss_nfunc;
int ss_flags[4];
char ss_alias_name[MAXALIAS][16];
char ss_alias_val[MAXALIAS][FIELDSZ];
int ss_nalias;
char ss_trap_name[MAXTRAP][8];
char ss_trap_act[MAXTRAP][40];
int ss_ntrap;

char ec_redir[2][2][FIELDSZ];
char *ec_argv[2][MAXFIELD];
char ec_save_val[2][2][FIELDSZ];
char ec_save_name[2][2][16];
char glob_dir_b[64];
char glob_pat_b[36];
char glob_pre_b[8];
char exp_inner[128];
char exp_seg[128];
char dollar_buf[64];
char dollar_word[64];
char dollar_expanded[64];
char dollar_saveexp[64];
