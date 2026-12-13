; capdet.inc - CAPDET: capability detail driver (roadmap 94,
; interface-spec sections 9 and 10.1). TOSD program,
; load 0x4000. See src/capdef.inc for the query
; convention and the summary/detail split. This driver
; is independent of CAPSUM (src/capsum.inc, the summary):
; neither references the other, so either can be left
; out of a build (a display-less build ships CAPSUM
; without CAPDET / the graphics driver).
;
; The including file defines at most one of CAP_PC88 /
; CAP_MZ80B / CAP_MZ80K (no define = X1).
;
; Assemble from the tapeos/ directory.

        include "src/capdef.inc"

        IF      DEFINED CAP_MZ80B
IOCS_BASE       equ     0c400h
        ELSE
        IF      DEFINED CAP_MZ80K
IOCS_BASE       equ     0c400h
        ELSE
IOCS_BASE       equ     0e400h
        ENDIF
        ENDIF
C_PRTMSG        equ     IOCS_BASE + 3 * 3

        org     04000h
        jp      cap_main
        jp      cap_query
cap_sig:        db      "CAPD"
cap_ver:        db      1
cap_mach:       db      CAP_MACHINE
cap_count:      db      CAP_DET_N
cap_table:
        IF      NOT DEFINED CAP_PC88
        IF      NOT DEFINED CAP_MZ80B
        IF      NOT DEFINED CAP_MZ80K
CAP_MACHINE     equ     CAP_M_X1
        db      1,1,2,1,2,1,1,2
cap_mname:      db      "X1", 0
        ENDIF
        ENDIF
        ENDIF
        IF      DEFINED CAP_PC88
CAP_MACHINE     equ     CAP_M_PC88
        db      1,1,2,1,2,2,2,1
cap_mname:      db      "PC-8801", 0
        ENDIF
        IF      DEFINED CAP_MZ80B
CAP_MACHINE     equ     CAP_M_MZ80B
        db      1,2,2,2,2,1,2,2
cap_mname:      db      "MZ-80B", 0
        ENDIF
        IF      DEFINED CAP_MZ80K
CAP_MACHINE     equ     CAP_M_MZ80K
        db      0,0,0,0,0,0,2,0
cap_mname:      db      "MZ-80K", 0
        ENDIF

        include "src/arglib.inc"

; cap_query: A = ID -> A = CAP_NO/YES/UNK, carry = bad ID
cap_query:
        push    hl
        cp      CAP_DET_N
        jr      nc, cap_bad
        ld      hl, cap_table
        add     a, l
        ld      l, a
        jr      nc, cap_q1
        inc     h
cap_q1: ld      a, (hl)
        pop     hl
        or      a               ; carry clear
        ret
cap_bad:
        pop     hl
        ld      a, CAP_UNK
        scf
        ret

cap_main:
        call    get_argc
        or      a
        jr      nz, cap_one
        ld      hl, msg_head
        call    C_PRTMSG
        ld      hl, cap_mname
        call    C_PRTMSG
        ld      hl, msg_nl
        call    C_PRTMSG
        xor     a
cap_loop:
        push    af
        call    cap_print       ; A = ID
        pop     af
        inc     a
        cp      CAP_DET_N
        jr      c, cap_loop
        call    cap_evidence
        ret
cap_one:
        xor     a
        call    arg_nth         ; HL = argv[0]
        jr      c, cap_usage
        ld      a, (hl)
        sub     '0'
        cp      10
        jr      c, cap_digit
        sub     7               ; 'A'-'0'-7 = 10
        cp      16
        jr      nc, cap_usage
cap_digit:
        cp      CAP_DET_N
        jr      nc, cap_usage
        call    cap_print
        call    cap_evidence
        ret
cap_usage:
        ld      hl, msg_usage
        call    C_PRTMSG
        ret

; cap_print: A = ID; print "NAME YES/NO/UNKNOWN"
cap_print:
        push    af
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, cap_names
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        call    C_PRTMSG
        ld      hl, msg_sp
        call    C_PRTMSG
        pop     af
        call    cap_query
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, cap_vals
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        call    C_PRTMSG
        ld      hl, msg_nl
        call    C_PRTMSG
        ret

; harness evidence: "CAPD" + table at 0e680h
cap_evidence:
        ld      hl, cap_sig
        ld      de, 0e680h
        ld      bc, 7 + CAP_DET_N
        ldir
        ret

msg_head:       db      "CAPDET ", 0
msg_nl:         db      13, 10, 0
msg_sp:         db      " ", 0
msg_usage:      db      "USAGE: G 4000 [ID 0-7]", 13, 10, 0
cap_vals:       dw      v_no, v_yes, v_unk
v_no:           db      "NO", 0
v_yes:          db      "YES", 0
v_unk:          db      "UNKNOWN", 0
cap_names:
        dw      nm0
        dw      nm1
        dw      nm2
        dw      nm3
        dw      nm4
        dw      nm5
        dw      nm6
        dw      nm7
nm0:           db      "GRAM", 0
nm1:           db      "PALETTE", 0
nm2:           db      "ANALOG", 0
nm3:           db      "LINE200", 0
nm4:           db      "LINE400", 0
nm5:           db      "KANJI", 0
nm6:           db      "PCGREDEF", 0
nm7:           db      "TEXT80", 0
