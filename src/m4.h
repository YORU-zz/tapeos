/* m4.h - M4 macro processor, shared declarations.
 * See docs/programs/m4.md.  The implementation is
 * split into m4.c (scanner, main), m4b.c
 * (strings, macro table), m4c.c (eval) and
 * m4d.c (arguments, builtins) because one
 * TU hits CC's per-file relocation cap (the COBASE
 * precedent).  No stdio/string library is linked:
 * file and console I/O call the CCRT CFIO/console
 * entries directly, exactly as src/stdio.c declares
 * them; a trimmed ccrt (ccrt_m4, no signal/exec
 * tail) is the only runtime linked, and the heap
 * allocator is M4's own (m4b.c).
 * Measured reason: stdio alone is 10,025 bytes
 * (8,265 of it the FOPEN_MAX context workspace);
 * ccrt + M4 + stdio would push the workspace past
 * the 0x9000 CFIO pool seat, where loading .CFIO
 * would overwrite it (see docs/programs/cobase.md
 * for the same measurement). */
#ifndef M4_H
#define M4_H

/* CCRT entries (src/ccrt.z80, declared as in
 * src/stdio.c).  cfio_open returns a nonzero
 * handle or 0; getc/putc return <0 on EOF/error;
 * setup(cap, ws) enables up to cap simultaneous
 * handles with (cap-1)*2756 bytes of workspace;
 * select(handle) makes a handle current. */
int __cc_conout(int c);
int __cc_getlin(char *buf, int max);
int __cc_cfio_open(char *name, int mode);
int __cc_cfio_close(void);
int __cc_cfio_getc(void);
int __cc_cfio_putc(int c);
int __cc_peek(int addr);
int __cc_poke(int addr, int val);
int __cc_gram_probe(void);
int __cc_gram_hide(void);
int __cc_gram_get(int off);
int __cc_gram_put(int off, int val);

/* CLIB2.A malloc (heap: image end .. 0x9000). */
void *malloc(int n);
void *realloc(void *p, int n);
void free(void *p);

struct Buf {
    char *p;
    int len;
    int cap;
};

struct Mac {
    char *name;
    char *body;
    struct Mac *next;
};

/* m4b.c: strings, buffers, macro table, eval */
int m4_slen(char *s);
int m4_seq(char *a, char *b);
char *m4_dup(char *s);
char *m4_ndup(char *s, int n);
int m4_isname1(int c);
int m4_isname(int c);
void buf_init(struct Buf *b);
void buf_free(struct Buf *b);
void buf_shrink(struct Buf *b);
void buf_shrink(struct Buf *b);
void buf_putc(struct Buf *b, int c);
void buf_puts(struct Buf *b, char *s);
void buf_putn(struct Buf *b, char *s, int n);
struct Mac *mac_find(char *name);
int mac_define(char *name, char *body, int push,
               int steal);
int mac_remove(char *name, int all);
long m4_atol(char *s, int *ok);
void m4_ltoa(long v, char *dst);
long m4_eval(char *s, int *ok);

/* m4.c: output, errors, scanner, CFIO handles */
#define DIVN 10
extern int m4_err;
extern int cur_divert;
extern struct Buf divbuf[DIVN];
extern char qopen[9];
extern char qclose[9];
extern char copen[9];
extern char cclose[9];
extern struct Buf *cap_top;
void m4_error(char *msg);
void con_s(char *s);
extern int m4_exit_flag;
extern int m4_exit_code;
void heap_fail(void);
void out_c(int c);
void out_s(char *s);
void out_n(char *s, int n);
int file_open(char *name, int mode);
int file_getc(int h);
int file_close(int h);
int process_string(char *text);
int process_string_n(char *text, int len);
extern struct Src *main_src;
extern char *main_name;
extern int main_handle;

struct Src {
    int kind;       /* 0 file, 1 string, 2 stdin */
    int handle;
    char *str;
    int pos;
    char pb[8];
    int npb;
    char *line;     /* stdin only, heap */
    int lpos;
    int llen;
    int leof;
    int fpos;       /* file bytes read so far */
};
int src_getc(struct Src *s);
void src_unget(struct Src *s, int c);
int match_rest(struct Src *s, char *pat, int first);
void copy_until(struct Src *s, struct Buf *out,
                int kind);

/* m4d.c: arguments, expansion, builtins */
#define MAXARGS 16
#define MAXNAME 23
#ifdef M4_HOST
#define PTR_ALLOC 8
#define MAC_ALLOC 24
#else
#define PTR_ALLOC 2
#define MAC_ALLOC 6
#endif
int collect_args(struct Src *s, char **args);
void free_args(char **args, int nargs);
char *expand_capture(char *text);
int valid_name(char *s);
void set_delim(char *dst, char *src);
void expand_user(char *name, char *body,
                 char **args, int nargs);
void builtin(int bi, char **args, int nargs,
             int has_paren, struct Src *src);
int is_builtin(char *name);
int bare_builtin(int bi);
long arg_long(char **args, int i, int *ok);
void expand_arg(char **args, int i);
void rescan_buf(struct Buf *b);
int builtin2(int bi, char **args, int nargs,
             struct Src *src);
char *strip_quotes(char *s);
void strip_bounds(char *s, int *start, int *len);
void strip_bounds(char *s, int *start, int *len);
void rescan_arg(char *arg);
int do_include(char *name, int silent);

#endif
