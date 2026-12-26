/* rexec.h - returning exec for CC programs.
 *
 * system()/exec() (stdlib.h) launch a child that
 * replaces the caller and never returns.  The
 * rexec family runs a child and returns to the
 * caller afterwards, the way TSCM (exec-program)
 * and TASH external commands do: the caller's
 * whole 0x4000-0xDFFF span (image, buffers, stack)
 * plus the 0xE000-0xE0FF work-buffer tail is
 * snapshotted to an EMM pool extent, PATHRUN -x
 * runs the child (PATH/LIBPATH search, #! dispatch,
 * flat / flat-wrapped / TOSR / RREL images), and a
 * trampoline in the work page restores the caller.
 * See docs/programs/cfiler.md for the design and
 * the symmetry matrix against the other exec
 * forms.
 *
 * Requirements: EMM with the pool driver (.EPOOL)
 * and a PATHRUN file in the root of the current
 * drive or the FD root.  Without them rexec_run
 * refuses with -1 before anything is overwritten
 * (the shrink behaviour, never a half-launch);
 * rexec_available() probes the pool alone.
 *
 * rexec_run(key, name, args): key is a 4-character
 * EMM owner key, unique per program (a nested
 * returning exec under the same key allocates a
 * second extent; distinct keys are still the rule,
 * so one program's extent is never another's).
 * name is the program name or path PATHRUN -x
 * resolves; args is the argument text (space
 * separated tokens, "" or NULL for none).  The
 * command line "-x name args..." must fit ARGBUF:
 * at most 8 tokens and 46 string bytes including
 * NULs, so a long path can be refused.  Returns
 * the child's exit code (ARGBUF+63), or -1 when
 * the launch was refused.  A name PATHRUN cannot
 * find returns 127 from PATHRUN itself, which is
 * not distinguishable from a child exiting 127.
 * A flat child loaded at 0x4000 must end below
 * PATHRUN's seat at 0x9000 (at most 20479 bytes);
 * larger programs cannot be children (CFILER
 * itself is one).
 * The current drive is restored after the child;
 * other kernel cells the child changed (cwd,
 * WIDTH, hooks) are the child's to leave, exactly
 * as after a shell command.
 *
 * exec2(name, args) / system2(cmd) are the
 * returning counterparts of exec()/system() with
 * the default owner key "REXE"; programs that can
 * be nested inside another rexec user should call
 * rexec_run with their own key instead.
 *
 * The __rx_* helpers are the small common services
 * beside rexec (RST 08H dispatch, MINFO, LOCATE,
 * CLRSCR, column count), declared here so a C
 * program needs no other header for them.  They
 * live in the same CLIB2.A members (REXEC.OBJ +
 * REXASM.OBJ); link order CLIB4.A, CLIB3.A,
 * CLIB2.A, CLIB.A as usual.
 */
#ifndef REXEC_H
#define REXEC_H

int rexec_available(void);
void rexec_front_save(void);
void rexec_front_restore(void);
int rexec_run(char *key, char *name, char *args);
/* PM exec: seat-range swap-out launch of an
 * already-loaded child entry (SYS_PM_EXEC);
 * pm_info returns the swap depth or -1. */
int pm_exec(int seat_start, int seat_end,
            int child_addr, char *args,
            char *tramp_save);
int pm_info(void);
int exec2(char *name, char *args);
int system2(char *cmd);

/* RST 08H service dispatch: returns A, or 256 + A
 * when the service returns carry. */
int rx_svc(int num);
/* B20 driver dispatch (SYS_TDISP 0x64 / SYS_GRF_DRAW
 * 0x72 / SYS_FONT 0x92): A = fn, HL = param block,
 * results in the block; returns A, or 256 + A on
 * carry (256 + 2 = driver not installed). */
int rx_gfx(int num, int fn, char *pb);
/* FS_LOAD a 10-byte TOSD name to its recorded load
 * address (current drive); 0 / -1. */
int rx_load(char *name);
/* MINFO descriptor sector into buf (256 bytes);
 * 0 / -1. */
int rx_minfo(int drv, char *buf);
void rx_locate(int x, int y);
void rx_clrscr(void);
/* text columns, 40 or 80 (40 when unknown) */
int rx_cols(void);
/* text rows, 25/16/12 (25 when unknown) */
int rx_rows(void);

#endif
