/* scheme.h - CC library: embedded Tiny Scheme calls
 * (roadmap 249, SCMCORE gate v7).
 *
 * SCMCORE shares the 0x9000 pool seat with CFIO, so
 * Scheme calls and file I/O are mutually exclusive in
 * one program (the SmallC arrangement): when CFIO is
 * resident these functions refuse to load over it, and
 * fopen refuses over a resident SCMCORE.
 *
 * Loading is lazy: the first call searches the FD root,
 * then the RAMDISK root, for SCMCORE, loads it at
 * 0x9000 and initialises it.  That destroys
 * 0x9000-0xC7FF.  When SCMCORE is absent (or CFIO holds
 * the seat) the program keeps running: scmeval/scmcall
 * return 0, the sexpr forms return -1, and scmerr()
 * returns 251.  Definitions persist for the whole
 * program run.
 *
 * scmeval/scmcall return the last value converted to
 * int (fixnum -16384..16383, #t=1, #f/nil=0); anything
 * else is an error (scmerr 253).  scmcall takes an
 * explicit argc (CC variadic calls carry no count,
 * unlike SmallC): scmcall("fact", 1, 7), at most 8 int
 * arguments.
 *
 * The unified ABI forms return any Scheme datum as a
 * write-form S-expression string copied into buf and
 * NUL-terminated; the return value is its length
 * (without the NUL), or -1 on error / when cap is too
 * small (scmerr 254; nothing is copied then).
 * scmcall_argv passes each argv string read as one
 * datum: "42" a number, "\"hi\"" a string, "foo" a
 * symbol, "(1 2)" a list, "#t"/"#f"/"()" as themselves.
 * Inside the called procedure, (get-argc) and
 * (get-argv) return the argument count and list.
 * These forms need gate version 7 or later; with an
 * older resident core they return -1 and scmerr()
 * returns 251 (scmeval/scmcall still work).
 *
 * scmbind(name, addr, sig) registers a host
 * machine-code service (gate v4, SmallC form);
 * addr 0 unregisters.  sig: argc bits 0-2, string
 * mask bits 4-7, rettype bits 8-9.  Returns slot
 * 0..5, 0 for unregister, -1 on error.  Service
 * ABI: DE=argv, C=argc, HL return, carry+A error
 * (docs/abi.md).  A plain C function does not
 * match; write the service in assembly.
 *
 * scmerr() is the gate error byte of the last call:
 * 0 OK, 1..10 Scheme E_* codes, 251 core not loaded,
 * 252 argument outside the fixnum range, 253 result
 * not convertible to int, 254 buffer too small.
 */
#ifndef SCHEME_H
#define SCHEME_H

int scmeval(char *text);
int scmcall(char *name, int argc, ...);
int scmerr(void);
int scmbind(char *name, int addr, int sig);
int scmeval_sexpr(char *text, char *buf, int cap);
int scmcall_argv(char *name, int argc, char **argv,
                 char *buf, int cap);

#endif
