/* tiad.h - TIAD: Tiny Intelligent Action Pad.
 * Text-mode pad GUI environment (2026-12-19
 * redesign; the former TIAD dataflow language
 * is now TUPL).  Drawing modes: text (this
 * implementation), PCG and graphics (reserved,
 * not implemented).  Edit mode and run mode;
 * an app built in run mode can be saved with
 * every pad state.  Reproduction-side flavour
 * (the user's hobby), not a novel mechanism.
 *
 * Every pad has common slots: id (read-only),
 * name, x, y, w, h, visible, move-left,
 * move-right, move-up, move-down (action
 * slots), parent (required for every pad
 * except the hidden root pad) and children[]
 * (the inverse of parent), plus read-only
 * depth and descendants.  A base pad is the
 * substrate pads are pasted onto and the
 * distribution point for update propagation
 * to its subtree (its updates slot counts
 * distributed calc recomputations); children
 * inherit effective visibility and x offset
 * from their ancestors.  Every app has one
 * hidden root pad (kind root, name ROOT,
 * visible=0, no parent): the single parent
 * exception, so no base pad is special.
 * Base pads are ordinary children of it.
 * Kind slots are
 * listed in docs/programs/tiad.md.
 * Split into tiad.c (data, slots, load/save,
 * propagation) and tiad2.c (commands and the
 * interactive edit/run loops) and tiad3.c
 * (code pads and load/save) for CC's
 * per-file relocation cap.  No stdio library
 * is linked; app files go through the legacy
 * FS services (root only, name 1-10 chars,
 * the TPYTHON/TASH shape) so the image may
 * span the program seat past 0x9000. */
#ifndef TIAD_H
#define TIAD_H

int __cc_conout(int c);
int __cc_keyin(void);
int __cc_getlin(char *buf, int max);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_poke16(int addr, int val);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_fs_alloc(int flags, int *out);
int __cc_fs_commit(void);
int __cc_blk_read(int drv, int rec, char *buf);
int __cc_blk_write(int drv, int rec, char *buf);

#define MAXPAD 24
#define MAXDICT 32
#define NAMELEN 13
#define TEXTLEN 65
#define VALLEN 33

/* pad kinds */
#define K_BASE 0
#define K_LABEL 1
#define K_NUMIN 2
#define K_TEXTIN 3
#define K_BUTTON 4
#define K_CALC 5
#define K_DICT 6
#define K_TIMER 7
#define K_COUNTER 8
#define K_CODE 9
#define K_ROOT 10
#define NKIND 11

extern int npad;
extern int pkind[MAXPAD];
extern char pname[MAXPAD][NAMELEN];
extern int px[MAXPAD];
extern int py[MAXPAD];
extern int pw[MAXPAD];
extern int ph[MAXPAD];
extern int pvis[MAXPAD];
extern int pparent[MAXPAD];
extern int pval[MAXPAD];
extern int pmin[MAXPAD];
extern int pmax[MAXPAD];
extern int pstep[MAXPAD];
extern int pflag[MAXPAD];
extern char ptext[MAXPAD][TEXTLEN];
extern char plines[MAXPAD][TEXTLEN];
extern char paction[MAXPAD][NAMELEN];

extern int ndict;
extern int dpad[MAXDICT];
extern char dkey[MAXDICT][NAMELEN];
extern char dval[MAXDICT][VALLEN];

extern char appfile[32];
extern int appdirty;
extern int td_loading;

/* tiad.c */
int td_len(char *s);
int td_eq(char *a, char *b);
void td_cpy(char *d, char *s);
void td_ncpy(char *d, char *s, int n);
int td_atoi(char *s);
void td_out(char *s);
void td_outi(int v);
void td_nl(void);
char *td_kindname(int kind);
int td_kindof(char *s);
int td_find(char *name);
int td_addpad(int kind, char *name, int x,
              int y, int w, int h, int vis);
int td_delpad(int i);
int td_duppad(int i, char *name);
int td_root(void);
int td_attach(int i, int j);
int td_detach(int i);
int td_depth(int i);
int td_descendants(int i);
int td_effvis(int i);
int td_effx(int i);
void td_normalize(void);
int td_numval(int i, int *ok);
int td_propagate(void);
int td_render(char *tmpl, char *out, int cap);
int td_slotstr(int i, char *slot, char *out,
               int cap);
int td_setslot(int i, char *slot, char *val);
void td_showpad(int i);
void td_content(int i, char *out, int cap);
int td_press(int i);
int td_tick(int n);
int td_exec_code(int i);
int td_load(char *file);
int td_save(char *file);
int td_newapp(char *file);
void td_itoa(int v, char *out, int cap);
int td_clamp(int i, int v);
int td_eval(char *s, int *ok);
int td_run_loop(void);
int td_edit_loop(void);
int td_legacy_load(char *file, char *buf,
                   int cap);
int td_legacy_write(char *file, char *data);

#endif
