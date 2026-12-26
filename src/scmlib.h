/* scmlib.h - CC library: safe handles for SCMCORE
 * v2 data types and lists, on top of scheme.h
 * (249 ABI).  Link SCHEME.A (SCHEME.OBJ + SCMLIB.OBJ)
 * in addition to CLIB.A; see scheme.h for the seat
 * rules (SCMCORE and CFIO share 0x9000, so no file
 * I/O in the same program).
 *
 * A scm_val is an opaque handle (0 = invalid), not a
 * Scheme pointer.  The value itself lives in the
 * Scheme global environment under a library-owned
 * name, which is a GC root: a live handle keeps its
 * value alive across collections and across other
 * scmlib/scheme calls.  scm_release drops that root
 * (the value may then be collected) and frees the
 * handle for reuse; at most 64 handles are live at
 * once.  Handles do not survive (reinit) or a fresh
 * gate_init, and must not be used after either.
 *
 * Constructors return 0 on error; scmerr() then
 * holds the scheme.h error byte (251 core absent,
 * 1..10 E_* codes, 254 buffer too small).  The
 * Byte/Word/Long/BigInt/Char constructors go through
 * the numeric-tower conversions (->byte etc.): in
 * the embedded core those need the .SCMCORE2
 * dispatcher (descriptor version 2) plus the
 * .SCMNTA/B/C body modules registered with a fetch
 * callback (gate v8/v9; the shell L command does
 * this, host libraries currently do not), and
 * without registration they fail honestly with
 * E_BIG (8), or E_TAPE (6) when the dispatcher is
 * registered but a body module cannot be fetched,
 * instead of faking a type.  Single is FP5 storage
 * since B22 (2026-12-26) but scmlib still offers no
 * Single constructor (empty cell: construct one in
 * Scheme text, e.g. scm_read("1.5")); BCD (deferred)
 * and Double remain type reservations with no
 * constructor.  scm_type reports all of them.
 *
 * Text arguments (symbol names, decimal strings,
 * S-expressions) are length-checked against the
 * library's 512-byte expression buffer; overlong
 * input fails with scmerr 254 rather than being
 * truncated.
 */
#ifndef SCMLIB_H
#define SCMLIB_H

typedef int scm_val;

/* scm_type results */
#define SCM_T_INVALID 0
#define SCM_T_NIL     1
#define SCM_T_BOOL    2
#define SCM_T_FIXNUM  3
#define SCM_T_BYTE    4
#define SCM_T_WORD    5
#define SCM_T_LONG    6
#define SCM_T_BIGINT  7
#define SCM_T_CHAR    8
#define SCM_T_STRING  9
#define SCM_T_SYMBOL  10
#define SCM_T_PAIR    11
#define SCM_T_PROC    12
#define SCM_T_SINGLE  13
#define SCM_T_OTHER   14

/* constructors */
scm_val scm_nil(void);
scm_val scm_from_bool(int b);
scm_val scm_from_int(int n);
scm_val scm_from_long(long n);
scm_val scm_from_string(char *s);
scm_val scm_from_symbol(char *name);
scm_val scm_from_char(int code);
scm_val scm_from_byte(int n);
scm_val scm_from_word(int n);
scm_val scm_from_ulong(unsigned long n);
scm_val scm_from_bigint(char *decimal);
scm_val scm_read(char *sexpr);

/* inspection / conversion back to C.
   Return 0 on success, -1 on error (scmerr set). */
int scm_type(scm_val v);
int scm_to_int(scm_val v, int *out);
int scm_to_long(scm_val v, long *out);
int scm_to_string(scm_val v, char *buf, int cap);
int scm_to_sexpr(scm_val v, char *buf, int cap);
int scm_equal(scm_val a, scm_val b);

/* lists */
scm_val scm_cons(scm_val a, scm_val b);
scm_val scm_car(scm_val v);
scm_val scm_cdr(scm_val v);
int scm_length(scm_val v);
scm_val scm_list_ref(scm_val v, int i);
scm_val scm_append(scm_val a, scm_val b);
scm_val scm_reverse(scm_val v);
scm_val scm_list_from_ints(int *a, int n);
int scm_list_to_ints(scm_val v, int *a, int cap);
scm_val scm_string_to_list(scm_val v);
scm_val scm_list_to_string(scm_val v);

/* lifetime */
void scm_release(scm_val v);
int scm_collect(void);

#endif
