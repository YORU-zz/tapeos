/* fem.h - FEM (File Extended Memory) for CC
 * programs (2026-12-24).
 *
 * FEM gives a program large byte-addressable
 * storage outside main memory, the way the EMM
 * pool (interface-spec 2.4) already serves the
 * kernel, but as a program-facing service:
 * fem_alloc() reserves a region, fem_read() /
 * fem_write() move bytes between the region and
 * a main-memory window, fem_free() releases it.
 * Only the window lives in main memory, so a
 * 32 KB text needs only the window, not 32 KB
 * of heap.
 *
 * Backing, in order: an EMM pool extent (EPADR,
 * owner key "FEM1") when the pool is present;
 * otherwise a malloc() block in main memory
 * (the shrink behaviour: the same program runs,
 * with capacity limited to the heap).  The
 * fallback also applies when the pool is present
 * but cannot satisfy the request.  fem_backend()
 * says which backing a handle got, so a program
 * that cares can tell; fem_available() probes
 * the pool alone (the probe may lazy-load the
 * .EPOOL driver into its 0xD000 seat, as any
 * EPADR call does).
 *
 * Handles are small integers (1..FEM_MAXHANDLE),
 * 0 is never valid.  Sizes and offsets are long
 * so a full 64 KB region is expressible; the v1
 * cap is FEM_MAXSIZE (65536) because the pool
 * transfer descriptor carries a 16-bit offset.
 * A region larger than that, an HD0:-backed
 * region, and a named/persistent region are
 * empty cells (see the FEM report, 2026-12-24).
 *
 * Errors: fem_alloc returns 0, fem_read /
 * fem_write / fem_free return -1, and
 * fem_error() returns the last error code:
 * pool codes where they apply (1 no EMM,
 * 2 bad argument, 3 no space, 4 table full,
 * 6 not found, 9 unsupported), FEM_EHANDLE (12)
 * for a bad handle and FEM_EMEM (13) when the
 * main-memory fallback could not allocate.
 * fem_read / fem_write transfer the full
 * requested count or fail; a request running
 * past the region end is clamped to the end
 * (the short count is returned), and an offset
 * at or past the end is an error, not a short
 * transfer.  len <= 0 is an error.
 *
 * Exit does not free regions: call fem_free()
 * or fem_free_all() before returning to the
 * shell, or the extent (and the "FEM1" user
 * slot) stays claimed until reboot / reap.
 * The library lives in CLIB4.A (FEM.OBJ +
 * FEMASM.OBJ) and pulls MALLOC.OBJ for the
 * fallback; link order CLIB4.A, CLIB3.A,
 * CLIB2.A, CLIB.A as usual.
 */
#ifndef FEM_H
#define FEM_H

#define FEM_MAXHANDLE 8
#define FEM_MAXSIZE 65536L

#define FEM_BACKEND_NONE 0
#define FEM_BACKEND_EMM 1
#define FEM_BACKEND_MEM 2

#define FEM_ENOEMM 1
#define FEM_EINVAL 2
#define FEM_ENOSPACE 3
#define FEM_ETABLE 4
#define FEM_ENOTFOUND 6
#define FEM_EUNSUP 9
#define FEM_EHANDLE 12
#define FEM_EMEM 13

/* 1 when the EMM pool answers, 0 when only the
 * main-memory fallback is available. */
int fem_available(void);
/* Approximate EMM bytes free for FEM regions
 * (free pool pages x 4096), or -1 without the
 * pool.  The fallback heap size is not
 * reported (it depends on the image end). */
long fem_capacity(void);
/* Reserve size bytes; handle or 0. */
int fem_alloc(long size);
/* Release a handle; 0 / -1. */
int fem_free(int h);
/* Release every handle; count released. */
int fem_free_all(void);
/* Bytes in the region, or -1. */
long fem_size(int h);
/* FEM_BACKEND_* for a handle, 0 if invalid. */
int fem_backend(int h);
/* Move len bytes; count moved or -1. */
int fem_read(int h, long off, void *buf, int len);
int fem_write(int h, long off, void *buf, int len);
/* Last error code, 0 after a success. */
int fem_error(void);

#endif
