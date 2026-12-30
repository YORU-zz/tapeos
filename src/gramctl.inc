; gramctl.inc - GRAMON / GRAMOFF common body (roadmap 86,
; the GVRAM display convention, interface-spec section
; 2.11; migrated to the display layer in roadmap 248,
; spec 13). TOSD program, load 0x4000, no arguments (the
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
; Since roadmap 248 the switch itself is the display
; layer's SYS_DISP_GRAM system call (RST 08H + DB 60H);
; the per-machine port sequences live in the kernel
; (shellsvc.inc, MZ-80K in its IPL ROM), not here. This
; program is therefore machine-independent apart from
; the IOCS table base. On a machine with no graphics
; plane (MZ-80K) the call returns carry and the program
; prints NO GRAM - the reduced form. A pre-248 kernel
; has no display layer and this program does not run on
; it (spec 12.5); the old port-direct GRAMON / GRAMOFF
; binaries still work on a 248 kernel.
;
; The including file defines GRAM_ON (display on) or
; leaves it undefined (display off), and at most one of
; GRAM_PC88 / GRAM_MZ80B / GRAM_MZ80K (no define = X1);
; the machine defines now only select IOCS_BASE.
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
        IF      DEFINED GRAM_PC88
        ELSE
        IF      DEFINED GRAM_MZ80B
        ELSE
        IF      DEFINED GRAM_MZ80K
        ELSE
        ; X1: GRAM ownership coordination (B43).
        ; GRAMOFF releases the KANJI demo claim 'N'
        ; and refuses to hide another owner's plane;
        ; GRAMON refuses to expose storage owners
        ; ('T' seat backup / 'R' RAMDISK / 'D' store)
        ; and names a display owner after showing.
        ld      a, (0e6f3h)
        cp      'G'
        jr      nz, gram_switch
        ld      a, (0e6f4h)
        cp      'R'
        jr      nz, gram_switch
        ld      a, (0e6f0h)
        or      a
        jr      z, gram_switch          ; free
        ld      (msg_held_ch), a
        IF      DEFINED GRAM_ON
        cp      'T'
        jr      z, gram_held
        cp      'R'
        jr      z, gram_held
        cp      'D'
        jr      z, gram_held
        ELSE
        cp      'N'
        jr      z, gram_release_n
        jr      gram_held
gram_release_n:
        xor     a
        ld      (0e6f0h), a
        ld      (0e6f1h), a
        ld      (0e6f2h), a
        ENDIF
        ENDIF
        ENDIF
        ENDIF
gram_switch:
        IF      DEFINED GRAM_ON
        ld      a, 1
        ELSE
        xor     a
        ENDIF
        rst     008h
        db      060h                    ; SYS_DISP_GRAM
        jr      c, gram_nogram
        ld      hl, msg_done
        call    C_PRTMSG
        IF      DEFINED GRAM_ON
        IF      DEFINED GRAM_PC88
        ELSE
        IF      DEFINED GRAM_MZ80B
        ELSE
        IF      DEFINED GRAM_MZ80K
        ELSE
        ld      a, (msg_held_ch)
        or      a
        ret     z
        ld      (msg_owner_ch), a
        ld      hl, msg_owner
        call    C_PRTMSG
        ENDIF
        ENDIF
        ENDIF
        ENDIF
        ret
gram_held:
        ld      hl, msg_held
        call    C_PRTMSG
        ret
gram_nogram:
        ld      hl, msg_nogram
        call    C_PRTMSG
        ret
gram_usage:
        ld      hl, msg_usage
        call    C_PRTMSG
        ret

        IF      DEFINED GRAM_ON
msg_done:       db      "GRAM ON", 13, 10, 0
        ELSE
msg_done:       db      "GRAM OFF", 13, 10, 0
        ENDIF
msg_usage:      db      "USAGE: G 4000 (NO ARGUMENTS)", 13, 10, 0
msg_held:       db      "GRAM HELD BY "
msg_held_ch:    db      0, 13, 10, 0
msg_owner:      db      "GRAM OWNER: "
msg_owner_ch:   db      0, 13, 10, 0
msg_nogram:     db      "NO GRAM ON THIS MACHINE", 13, 10, 0
