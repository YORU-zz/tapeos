/* stdio.h - CC library: minimal stdio for TapeOS.
 *
 * File I/O goes through the CFIO module at the 0x9000
 * pool seat (interface-spec 11.2), loaded from the FD
 * (then RAMDISK) root by the library when not resident.
 * With CFIO version 3 or later, up to FOPEN_MAX files
 * may be open at once (the library supplies CFIO's
 * context workspace); an older CFIO falls back to one
 * open file at a time.  stdin/stdout/stderr are the
 * console and do not count.
 *
 * Names are TOSD root names: optional FD0:/RD0: prefix,
 * optional leading '/', 1..10 characters, stored
 * upper-case.  Longer names and subdirectories are
 * refused (NULL), never truncated.  Modes: "r" and "w"
 * ("rb"/"wb" accepted, same thing); append and update
 * modes are refused.  TOSD writes are staged by CFIO
 * (2048-byte cap on TOSD/FS1 media; foreign formats
 * stream) and committed at fclose, so fclose can fail.
 * fflush writes buffered output out without closing
 * (CFIO version 5 ctl flush; an older CFIO fails the
 * call): on TOSD/FS1 media it commits the staged
 * bytes as a snapshot and keeps staging, so later
 * writes append and fclose commits the exact final
 * size; on foreign media (FAT/Hu-BASIC/CP/M) the
 * stream is record-oriented, so a partial record is
 * refused with EOF rather than padded into a gap
 * (an empty buffer succeeds, a CP/M buffer with
 * exactly one full 128-byte record flushes cleanly);
 * on devices it acts as at close (raw volumes write
 * the buffered sector zero-padded, MML plays the
 * staged text and clears it, NULL/ZERO/CON succeed).
 * fflush(NULL) flushes every open write stream.
 * stdout/stderr are unbuffered and always succeed;
 * fflush(stdin) discards the unread remainder of the
 * cooked line; fflush on a read file is a harmless
 * no-op.  A failed fflush sets the stream error
 * indicator (ferror) and errno.
 *
 * getchar/fgets on stdin are line-cooked through IOCS
 * GETLIN (echo and editing come from the kernel).
 * _getch is the raw KEYIN extension: one key, no echo.
 * putchar writes through IOCS CONOUT; '\n' is sent
 * as-is (CONOUT handles LF; use "\r\n" for a fresh
 * line start if the column matters).
 *
 * The rest of the standard set (gets, fread/fwrite,
 * ungetc, fseek/ftell, scanf family, perror, ...)
 * lives in CLIB4.A (LOWIO.OBJ) / CLIB3.A
 * (SCANF.OBJ) over this core; link order is
 * CLIB4.A, CLIB3.A, CLIB2.A, then CLIB.A.  gets() strips
 * the newline and, because stdin is line-cooked with
 * a 127-character GETLIN cap, never writes more than
 * 128 bytes including the NUL -- but it still cannot
 * know the buffer size, so prefer fgets.  fseek on a
 * read stream may reopen the file by name (the name
 * is kept in the FILE); write streams and the console
 * refuse real repositioning (ESPIPE).  remove/rename
 * and tmpfile always fail (ENOSYS): deletion is the
 * DEL/REN utilities' FS2 path, not a CFIO service,
 * and a tmpfile would need a read/write stream.
 * tmpnam generates a fresh TMPnnnnn name (existence
 * is not checked).  setbuf/setvbuf accept and ignore
 * the request (buffering is CFIO's, not the
 * library's).  append/update fopen modes ("a", "r+")
 * are refused as before.
 */
#ifndef STDIO_H
#define STDIO_H

#ifndef NULL
#define NULL 0
#endif
#define EOF (-1)
#define BUFSIZ 256
#define FOPEN_MAX 4
#define FILENAME_MAX 16
#define L_tmpnam 16
#define TMP_MAX 1000
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif

#ifndef __SIZE_T_DEFINED
#define __SIZE_T_DEFINED
typedef int size_t;
#endif
#ifndef __VA_LIST_DEFINED
#define __VA_LIST_DEFINED
typedef int *va_list;
#endif
typedef long fpos_t;

typedef struct FILE {
    int mode;   /* 0 closed, 1 read, 2 write,
                   3 stdin, 4 stdout/stderr */
    int eof;
    int err;
    int handle; /* CFIO handle (mode 1/2 only) */
    long pos;   /* logical byte position */
    int push;   /* ungetc pushback, -1 = none */
    char name[16]; /* fopen name, for fseek reopen */
} FILE;

extern FILE *stdin;
extern FILE *stdout;
extern FILE *stderr;
extern int errno;

FILE *fopen(char *name, char *mode);
int fclose(FILE *f);
int fflush(FILE *f);
int fgetc(FILE *f);
int fputc(int c, FILE *f);
char *fgets(char *buf, int n, FILE *f);
int fputs(char *s, FILE *f);
int feof(FILE *f);
int ferror(FILE *f);

int getchar(void);
int putchar(int c);
int puts(char *s);
int _getch(void);

/* CLIB4.A LOWIO.OBJ over this core */
char *gets(char *buf);
int getc(FILE *f);
int putc(int c, FILE *f);
size_t fread(void *buf, size_t size, size_t n,
             FILE *f);
size_t fwrite(void *buf, size_t size, size_t n,
              FILE *f);
int ungetc(int c, FILE *f);
void clearerr(FILE *f);
int fseek(FILE *f, long offset, int whence);
long ftell(FILE *f);
void rewind(FILE *f);
int fgetpos(FILE *f, fpos_t *pos);
int fsetpos(FILE *f, fpos_t *pos);
FILE *freopen(char *name, char *mode, FILE *f);
void setbuf(FILE *f, char *buf);
int setvbuf(FILE *f, char *buf, int mode, size_t n);
void perror(char *msg);
int remove(char *name);
int rename(char *oldname, char *newname);
char *tmpnam(char *buf);
FILE *tmpfile(void);
int fileno(FILE *f);
FILE *fdopen(int fd, char *mode);

/* CLIB3.A SCANF.OBJ: %d %i %u %o %x %c %s %[...]
   %f %e %g %n %%, width, * suppression, l for long
   (h accepted, short is int-sized); %f stores a
   float (double is the same type), %lf likewise. */
int scanf(char *fmt, ...);
int fscanf(FILE *f, char *fmt, ...);
int sscanf(char *buf, char *fmt, ...);
int vscanf(char *fmt, va_list ap);
int vfscanf(FILE *f, char *fmt, va_list ap);
int vsscanf(char *buf, char *fmt, va_list ap);

int printf(char *fmt, ...);
int fprintf(FILE *f, char *fmt, ...);
int sprintf(char *buf, char *fmt, ...);
int vprintf(char *fmt, va_list ap);
int vfprintf(FILE *f, char *fmt, va_list ap);
int vsprintf(char *buf, char *fmt, va_list ap);
/* printf family: %d %i %u %x %X %c %s %%, optional
   flags - 0 + space, field width, .precision
   (min digits / max string length), and l for
   long %ld %lu %lx, float %f %e %g (via __ftoa
   in MATHLIB.A; link it with printf programs). */

#endif
