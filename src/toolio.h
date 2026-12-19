/* toolio.h - minimal I/O for the language tools
 * LINT/PROF/SDBG (see docs/programs/lint.md).
 * The stdio library image (STDIOF workspace +
 * printf float core) would push these tools past
 * the 0x9000 CFIO pool seat, so, like M4, they
 * call the CCRT CFIO/console entries directly
 * and carry this small formatter instead.  One
 * CFIO handle open at a time. */
#ifndef TOOLIO_H
#define TOOLIO_H

int __cc_conout(int c);
int __cc_getlin(char *buf, int max);
int __cc_cfio_open(char *name, int mode);
int __cc_cfio_close(void);
int __cc_cfio_getc(void);

typedef int jmp_buf[4];
int setjmp(jmp_buf env);
void longjmp(jmp_buf env, int val);

extern char __end[];    /* linker image end */

/* %s %c %d %ld %u %x %X %% with width, 0-pad
 * and left-justify; no float */
int tio_printf(char *fmt, ...);
void tio_putc(int c);
int tio_open(char *name);       /* handle or 0 */
int tio_getc(void);             /* byte or -1 */
void tio_close(void);
/* read one line from the open file into buf
 * (newline kept); returns length, 0 at EOF */
int tio_readline(char *buf, int max);
/* console line via GETLIN (echo, editing);
 * returns length, newline appended */
int tio_getline(char *buf, int max);
/* scratch buffer: image end .. 0x9000 pool seat */
char *tio_scratch(int *cap);
/* streaming reader with one-char peek, for the
 * LINT/PROF scanners: source size is then not
 * bounded by the scratch buffer.  Name "-" is
 * the console, line-cooked, empty line ends. */
int tio_stream_open(char *name);
int tio_sgetc(void);            /* byte or -1 */
int tio_speek(void);
void tio_stream_close(void);

#endif
