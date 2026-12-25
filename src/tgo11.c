/* tgo11.c - Tiny Go resident state.
 * All mutable compiler/VM state lives here so
 * overlay reloads do not lose it (TLUA shape). */
#include "tgo.h"

/* compiler state */
char *lp;
int lline;
int tok, toknum, tokline, toknl;
char toktext[64];
int nloc, curdepth, in_init, iota_val;
int break_patches[64], nbreak;
int cont_patches[64], ncont;
int loop_depth;
int initprog[512];
int ninit;
int entrypc;
char *save_lp;
int save_line, save_tok, save_num, save_tokline;
char save_text[64];
char locname[32][16];
int locdepth[32];
int scope_wm[16];
char saveloc[32][16];
int savenloc;
int savedepth[32], savecur;
char capname[4][16];
int capslot[4], ncap, in_anon;
int anon_counter, temp_counter;
char errbuf[64];

/* VM state */
char glob_t[32];
int glob_v[32];
int sl_len[16], sl_used[16];
char sl_t[16][32];
int sl_v[16][32];
int nsl;
int ch_cap[8], ch_len[8];
int ch_head[8], ch_closed[8];
int ch_used[8];
char ch_t[8][8];
int ch_v[8][8];
int nch;
int task_state[4];
int task_wait[4];
int task_waitch[4];
int fr_func[4][12];
int fr_pc[4][12];
int fr_discard[4][12];
int fr_cl[4][12];
int cl_func[16], cl_ncap[16], cl_used[16];
char cl_at[16][4];
int cl_av[16][4];
int task_nfr[4];
char loc_t[4][12][32];
int loc_v[4][12][32];
char stk_t[4][48];
int stk_v[4][48];
int task_sp[4];
int def_f[4][12][2];
int def_n[4][12];
int def_argc[4][12][2];
char def_at[4][12][2][3];
int def_av[4][12][2][3];
int halted, exit_code;
int cur_task;
