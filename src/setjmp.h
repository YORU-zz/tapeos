/* setjmp.h - CC library: non-local jumps.
 *
 * setjmp/longjmp live in CCRT.OBJ (always linked).
 * The buffer holds the return address, stack pointer
 * and frame registers (IX/IY).  As in standard C,
 * non-volatile locals of the setjmp function that
 * were changed between setjmp and longjmp have
 * indeterminate values afterwards; globals and
 * heap data are untouched.  Jumping into a function
 * that has already returned is undefined, as usual.
 */
#ifndef SETJMP_H
#define SETJMP_H

typedef int jmp_buf[4];

int setjmp(jmp_buf env);
void longjmp(jmp_buf env, int val);

#endif
