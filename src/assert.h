/* assert.h - CC library: assert macro.
 *
 * A failed assert prints the expression to stderr
 * and calls abort().  CPP has no __FILE__/__LINE__,
 * so the message carries the expression only.
 * Define NDEBUG before including to disable.
 * __assert_fail lives in CLIB3.A (UTIL.OBJ).
 */
#ifdef assert
#undef assert
#endif

#ifdef NDEBUG
#define assert(e) ((void)0)
#else
#ifndef __ASSERT_FAIL_DECLARED
#define __ASSERT_FAIL_DECLARED
void __assert_fail(char *expr);
#endif
#define assert(e) \
    ((e) ? (void)0 : __assert_fail(#e))
#endif
