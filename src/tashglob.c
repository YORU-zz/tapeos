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
char errmsg[64];
char posname[16];
char posargs[6][FIELDSZ];
int npos;
char capbuf[CAPSZ];
int caplen;
int capon;
char inbuf[INSZ];
char heredoc_body[4][128];
int heredoc_quoted[4];
int nheredoc;
int inpos;
int inlen;
int inon;


/* buffers that must survive overlay swaps */
char *ap;
char test_buf[64];
char *exp_names[24];
char save_pool[TOKPOOL];
int save_type[MAXTOK];
char *save_text[MAXTOK];
int save_func_s[MAXFUNC];
int save_func_e[MAXFUNC];
char save_fields[MAXFIELD][FIELDSZ];
char save_exp[128];

#ifndef __CC__
char srcbuf[SRCSZ];
char cleanbuf[SRCSZ];
char dot_buf[SRCSZ];
char local_src[512];
char cat_buf[512];
char exp_inner[192];
char exp_seg[192];
char dollar_buf[96];
char dollar_word[96];
char dollar_expanded[96];
char dollar_saveexp[96];
char line_buf[128];
char save_args_buf[360];
#endif

char expbuf[128];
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
char val_buf[96];
char save_val_buf[144];
char save_name_buf[64];

int heredoc_idx;

/* external-exec snapshot extent (tash20.c) */
int ta_exec_ok;
char ta_exec_base[3];
