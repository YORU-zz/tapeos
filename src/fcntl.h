/* fcntl.h - CC library: open() flags (see unistd.h).
 *
 * The low two bits are the K&R access mode, exactly
 * as in K&R Appendix B: 0 read, 1 write, 2 read/write.
 * TapeOS/CFIO streams are one-directional, so
 * O_RDWR is refused (EINVAL).  A write open always
 * creates or truncates (the CFIO "w" stream), so
 * O_CREAT and O_TRUNC are accepted and ignored;
 * O_CREAT|O_EXCL is honoured by an existence check
 * first (EEXIST).  O_APPEND is refused: there is no
 * append stream.  O_BINARY/O_TEXT are accepted and
 * ignored (no translation anywhere).
 */
#ifndef FCNTL_H
#define FCNTL_H

#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR   2
#define O_ACCMODE 3
#define O_CREAT  0100
#define O_EXCL   0200
#define O_TRUNC  01000
#define O_APPEND 02000
#define O_BINARY 0x8000
#define O_TEXT   0x4000

int open(char *name, int flags, ...);
int creat(char *name, int mode);

#endif
