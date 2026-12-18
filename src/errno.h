/* errno.h - CC library: error numbers.
 *
 * The values are TapeOS-local (not POSIX numbers);
 * the library sets errno to one of these on failure
 * where stdio.h/stdlib.h say so.  strerror (string.h,
 * CLIB2.A) maps them to messages.
 */
#ifndef ERRNO_H
#define ERRNO_H

extern int errno;

#define EIO     1       /* I/O error (CFIO failure) */
#define ENOENT  3       /* file not found */
#define EINVAL  4       /* invalid argument / mode */
#define ENOMEM  5       /* out of memory */
#define EMFILE  6       /* too many open files */
#define EBADF   7       /* bad file descriptor */
#define ESPIPE  8       /* illegal seek */
#define ERANGE  9       /* result out of range */
#define ENOSYS  10      /* function not implemented */
#define EEXIST  11      /* file exists */

#endif
