/* rgedit.h - RGEDIT shared declarations.
 * RGEDIT is the RGCS-series editor set for the
 * VSHOOT tool data file VSDATA (novel ep.25:
 * map / scenario / music editors, plus the
 * user-added map-chip and sound-effect editors
 * as taste).  One C program, five modes, one
 * data file holding all five sections, so the
 * write side (RGEDIT) and the read side
 * (VSHOOT) stay symmetric.  Format spec:
 * docs/interface-spec.md section 2.20 and
 * docs/programs/rgedit.md.
 *
 * No stdio/string library is linked (the
 * COBASE/M4 precedent): console and file I/O
 * call the CCRT entries directly.  The whole
 * file is 1648 bytes, inside the CFIO staging
 * cap of 2048 (src/cfio.z80 STAGE_MAX), so a
 * save always fits one staged write.
 * NOTE: no adjacent-literal concatenation and
 * locals only at function top (CC quirks). */
#ifndef RGEDIT_H
#define RGEDIT_H

int __cc_conout(int c);
int __cc_keyin(void);
int __cc_getlin(char *buf, int max);
int __cc_cfio_open(char *name, int mode);
int __cc_cfio_close(void);
int __cc_cfio_getc(void);
int __cc_cfio_putc(int c);

/* VSDATA layout (fixed size, all sections) */
#define VS_SIZE 1648
#define VS_HDR 16
#define VS_MAP_W 30
#define VS_MAP_H 32
#define VS_MAP_OFF 16
#define VS_SCEN_MAX 64
#define VS_SCEN_OFF 976
#define VS_CHIP_N 16
#define VS_CHIP_OFF 1232
#define VS_SE_N 4
#define VS_SE_OFF 1360
#define VS_MUS_MAX 256
#define VS_MUS_OFF 1392

/* shared state (rgedit2.c; vsdata last there) */
extern char vsdata[];
extern int vs_dirty;
extern int vs_exists;
extern char vs_name[];

/* helpers (rgedit2.c) */
int rg_slen(char *s);
int rg_seq(char *a, char *b);
int rg_out(char *s);
int rg_nl(void);
void rg_num(int n);
void rg_num2(int n);
int vs_get(int off);
void vs_put(int off, int v);
int vs_get16(int off);
void vs_put16(int off, int v);
int vs_scen_n(void);
int vs_music_len(void);
void vs_defaults(void);
int vs_validate(void);
int vs_load(char *name);
int vs_save(char *name);
int vs_checksum(void);
int rg_show(void);
int rg_test(char *name);

/* interactive modes (rgedit.c / rgedit2.c) */
int ed_map(void);
int ed_scen(void);
int ed_chip(void);
int ed_se(void);
int ed_music(void);
int rg_key(void);
int rg_quit_ask(void);
void rg_arm_clear(void);

#endif
