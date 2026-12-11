; arglib.inc - command-line argument library for TOSD programs
; (roadmap 82). The shell's G/J command fills ARGBUF when it
; launches a program; the program reads the arguments back
; through the ARGADR service (IOCS 32) and these routines.
; The buffer address is never hardcoded here: every routine
; asks the service for it, so the layout stays behind the
; interface (interface-spec section 1.6).
;
; The including program defines, before the include:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
;
; Buffer format (64 bytes):
;   +0        argc (0..8)
;   +1..+16   argv pointer table (8 x 2 bytes, LE)
;   +17..     NUL-terminated argument strings, packed
;
; Routines:
;   get_argc  -> HL = argc (A = argc too), BC/DE preserved
;   get_argv  -> HL = argv pointer table base (ARGBUF + 1),
;              A/BC/DE preserved
;   arg_nth   A = index -> HL = argv[A] string, carry clear;
;              index >= argc -> HL = 0, carry set. BC preserved.

; common.inc already defines C_ARGADR (as IOCS_BASE + 3 *
; I_ARGADR, the same value); a program that includes both
; (PRT is the first, roadmap 172) must not see a duplicate
; definition.
        IF      NOT DEFINED C_ARGADR
C_ARGADR        equ     IOCS_BASE + 3 * 32
        ENDIF

; get_argc: HL = argc
get_argc:
        call    C_ARGADR                ; hl = ARGBUF
        ld      a, (hl)                 ; argc
        ld      l, a
        ld      h, 0
        ret

; get_argv: HL = argv pointer table base
get_argv:
        call    C_ARGADR                ; hl = ARGBUF
        inc     hl
        ret

; arg_nth: A = index -> HL = argv[A]
arg_nth:
        push    bc
        ld      b, a                    ; b = index
        call    C_ARGADR                ; hl = ARGBUF
        ld      a, (hl)                 ; argc
        cp      b                       ; index < argc?
        jr      c, an_oob               ; argc < index
        jr      z, an_oob               ; argc == index
        ld      a, b
        add     a, a                    ; 2 * index
        ld      c, a
        ld      b, 0
        inc     hl                      ; hl = ARGBUF + 1
        add     hl, bc                  ; hl -> argv[index] pointer
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                  ; hl = argv[index] string
        pop     bc
        and     a                       ; carry clear
        ret
an_oob:
        pop     bc
        ld      hl, 0
        scf
        ret
