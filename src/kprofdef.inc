; kprofdef.inc - kernel profiler table layout, shared by
; the KPROF nucleus variant (src/kprof.inc) and the KPROF
; dump program (src/kprof.z80).  The table lives in the
; reserved RAM span 06E00h-0707Fh of the profiler build;
; programs that use that span corrupt the table (the
; magic check in the dump program detects it).
KPROF_TAB       equ     06e00h  ; header
KPROF_ENT       equ     06e10h  ; 82 entries x 6 bytes:
                                ;   +0 calls (24-bit LE)
                                ;   +3 ticks (24-bit LE)
                                ; tick = 256 CPU cycles
                                ; (CTC ch3, prescaler 256,
                                ; time constant 0: period
                                ; 65536 cycles)
KPROF_NENT      equ     69      ; IOCS37 + SVC32
KPROF_FRAMES    equ     07000h  ; nested frames x32 (4B):
                                ; entry ptr (2B) + start
; header: +0 "KP", +2 reserved, +3 CTC present flag,
; +4 nesting depth, +5 scratch, +6 overhead ticks for
; 256 dummy calls (24-bit LE), +9..15 reserved.
