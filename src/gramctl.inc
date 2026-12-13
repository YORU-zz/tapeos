; gramctl.inc - GRAMON / GRAMOFF common body (roadmap 86,
; the GVRAM display convention, interface-spec section
; 2.11). TOSD program, load 0x4000, no arguments (the
; roadmap-82 argument convention: launched with arguments
; it prints usage and does nothing).
;
; The convention: GRAM (the graphics plane) is hidden by
; default - the boot establishes that state - and a
; program that draws into GRAM turns the display on
; itself and restores the hidden state before it returns
; to the shell. GRAMON / GRAMOFF are the deliberate
; exceptions: their whole purpose is to leave the state
; changed for the shell (e.g. to look at what the K
; command drew, then hide it again).
;
; The including file defines GRAM_ON (display on) or
; leaves it undefined (display off), and at most one of
; GRAM_PC88 / GRAM_MZ80B / GRAM_MZ80K (no define = X1).
; The per-machine switch itself:
;   X1:     the graphics palette ports 1000h/1100h/
;           1200h (B/R/G). ON restores the default
;           palette (0aah/0cch/0f0h) and text priority
;           (priority port 1300h = 00h); OFF zeroes the
;           palette, so every graphics colour renders
;           black and only the text plane shows. (The
;           priority port alone cannot hide the plane:
;           its bits give the graphics priority over
;           the text, colour by colour.)
;   PC-8801: grph_ctrl port 31h. ON = 01bh (VDISP +
;           COLOR + 64K RAM + 200-line, the TapeOS
;           graphics mode the K command uses),
;           OFF = 00ah (VDISP clear; COLOR + 64K RAM
;           kept). The port is write-only, so the value
;           is composed, never read-modify-written.
;   MZ-80B: graphics page register port 0f5h, bits 1-2
;           select the rendered page(s). ON = 02h
;           (render page 0, the K command's setting),
;           OFF = 00h (render none). Bit 0 (CPU window
;           page) is 0 in both, so the memory map does
;           not move.
;   MZ-80K: no graphics plane (the PCG text plane is
;           the only canvas); prints NO GRAM and leaves
;           the display untouched - the reduced form.
;
; Assemble from the tapeos/ directory.

        IF      DEFINED GRAM_MZ80B
IOCS_BASE       equ     0c400h
        ELSE
        IF      DEFINED GRAM_MZ80K
IOCS_BASE       equ     0c400h
        ELSE
IOCS_BASE       equ     0e400h
        ENDIF
        ENDIF
C_PRTMSG        equ     IOCS_BASE + 3 * 3

        org     04000h
        jp      gram_main

        include "src/arglib.inc"

gram_main:
        call    get_argc
        or      a
        jr      nz, gram_usage
        IF      DEFINED GRAM_MZ80K
        ld      hl, msg_nogram
        call    C_PRTMSG
        ret
        ELSE
        IF      DEFINED GRAM_PC88
        IF      DEFINED GRAM_ON
        ld      a, 01bh                 ; VDISP+COLOR+64RAM+200
        ELSE
        ld      a, 00ah                 ; COLOR+64RAM, no VDISP
        ENDIF
        out     (031h), a
        ELSE
        IF      DEFINED GRAM_MZ80B
        IF      DEFINED GRAM_ON
        ld      a, 002h                 ; render page 0
        ELSE
        xor     a                       ; render none
        ENDIF
        out     (0f5h), a
        ELSE
        IF      DEFINED GRAM_ON
        ld      bc, 01000h              ; palette B/R/G:
        ld      a, 0aah                 ; default palette
        out     (c), a
        inc     b
        ld      a, 0cch
        out     (c), a
        inc     b
        ld      a, 0f0h
        out     (c), a
        xor     a                       ; text priority
        ld      bc, 01300h
        out     (c), a
        ELSE
        xor     a                       ; palette all black:
        ld      bc, 01000h              ; graphics hidden
        out     (c), a
        inc     b
        out     (c), a
        inc     b
        out     (c), a
        ENDIF
        ENDIF
        ENDIF
        ld      hl, msg_done
        call    C_PRTMSG
        ret
        ENDIF
gram_usage:
        ld      hl, msg_usage
        call    C_PRTMSG
        ret

        IF      DEFINED GRAM_ON
msg_done:       db      "GRAM ON", 13, 10, 0
msg_usage:      db      "USAGE: G 4000 (NO ARGUMENTS)", 13, 10, 0
        ELSE
msg_done:       db      "GRAM OFF", 13, 10, 0
msg_usage:      db      "USAGE: G 4000 (NO ARGUMENTS)", 13, 10, 0
        ENDIF
        IF      DEFINED GRAM_MZ80K
msg_nogram:     db      "NO GRAM ON THIS MACHINE", 13, 10, 0
        ENDIF
