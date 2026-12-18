/* unistd.h - CC library: low-level I/O.
 *
 * open/close/read/write/lseek share the stdio FILE
 * slots (CLIB4.A LOWIO.OBJ over the CLIB.A stdio
 * core): descriptors 0/1/2 are stdin/stdout/stderr,
 * and a file descriptor is 3 + the stdio slot index,
 * so fileno/fdopen convert between the two views of
 * the same stream and closing one closes the other.
 * At most FOPEN_MAX files are open at once across
 * both interfaces.  Opening the same name twice
 * gives two independent streams (parallel CFIO
 * opens); a writer and a reader of one name see the
 * reader side at the last fflush/fclose snapshot.
 *
 * lseek: read streams seek anywhere (forward by
 * skipping, backward by reopening the name and
 * skipping; SEEK_END scans to the end first, and a
 * target past the end stops at the end).  Write
 * streams only accept a seek to the current position
 * (the staged CFIO write cannot reposition); other
 * seeks fail with ESPIPE.  The console is not
 * seekable.  read/write move bytes one at a time
 * through CFIO; there is no block path.
 *
 * dup/dup2/pipe exist but always fail with ENOSYS:
 * there is no descriptor table separate from the
 * stdio slots to duplicate into, and no pipe device.
 * access(F_OK/R_OK) probes by opening for read;
 * W_OK is refused (ENOSYS) because the only write
 * open truncates.  unlink is remove (see stdio.h).
 */
#ifndef UNISTD_H
#define UNISTD_H

#ifndef NULL
#define NULL 0
#endif

#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif

#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4

#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

int open(char *name, int flags, ...);
int creat(char *name, int mode);
int close(int fd);
int read(int fd, void *buf, int n);
int write(int fd, void *buf, int n);
long lseek(int fd, long offset, int whence);
int isatty(int fd);
int access(char *name, int mode);
int unlink(char *name);
int dup(int fd);
int dup2(int oldfd, int newfd);
int pipe(int fds[2]);

#endif
