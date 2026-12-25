/* tcasl.h - CASL II / COMET II shared header */
#define NULL 0
#ifdef TC_HOST
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif
int __cc_conout(int c);
int __cc_getlin(char *buf, int max);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_peek16(int addr);
int __cc_fs_begin(void);
int __cc_fs_find(void);
int __cc_blk_read(int drv, int rec, char *buf);
#define MEMSZ 4096
#define SRCSZ 4096
#define MAXLAB 128
#define MAXLIT 64
#define NAMELEN 16
#define K_CURDRV 0xE904
#define K_NAMEBUF 0xE358
extern int mem[MEMSZ];
extern int gr[8];
extern int sp, pr, of, sf, zf;
extern int err;
extern char *errmsg;
extern int errline;
extern char srcbuf[SRCSZ];
extern int prog_end, exec_start, traceflag;
int norm(int v);
int s_len(char *s);
int s_eq(char *a, char *b);
void out_s(char *s);
void out_n(int v);
void out_hex(int v);
void seterr(char *m);
int assemble(char *src);
extern char labname[MAXLAB][NAMELEN];
extern int labaddr[MAXLAB];
extern int nlab, litval[MAXLIT], litaddr[MAXLIT], nlit;
extern int pass, lc, lineno, ended;
extern char startlabel[NAMELEN];
extern char *opnames[];
extern int opmem[], opreg[], opkind[];
int upc(int c);
int issp(int c);
void copyname(char *d, char *s);
int findlab(char *name);
void addlab(char *name, int addr);
int expr_val(char *s);
int addr_val(char *s);
int regno(char *s);
void emit(int v);
int findop(char *s);
int isdirective(char *s);
int splitops(char *s, char ops[][40], int maxops);
int execute(void);
int load_file(char *file, char *buf, int cap);
