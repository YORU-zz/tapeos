; cmd_date.inc - Q command: print the date and time (X1 only).
; Moved here from serial_x1.inc in roadmap 163-S2: cmd_date is
; a front command (it only speaks IOCS seats), so it belongs
; in the front image. The front master (front_x1.z80) and the
; single-image build (tapeos_4800.z80) and the YAHBI front variant (front_yahbi.z80, via front_x1.z80)
; include this file; the nucleus master (tapeos.z80) does not.
; ---------------------------------------------------------------
; C - print the date and time (shell command, X1 only).
; Dogfoods RTGET through the table, like everything else.
; Format: 20YY-MM-DD HH:MM:SS
; ---------------------------------------------------------------
cmd_date:
        ld      hl, date_buf
        call    C_RTGET
        jp      c, err_exit
        ld      hl, msg_cent
        call    C_PRTMSG
        ld      a, (date_buf)
        call    dec2
        ld      a, '-'
        call    C_CONOUT
        ld      a, (date_buf + 1)
        call    dec2
        ld      a, '-'
        call    C_CONOUT
        ld      a, (date_buf + 2)
        call    dec2
        ld      a, ' '
        call    C_CONOUT
        ld      a, (date_buf + 3)
        call    dec2
        ld      a, ':'
        call    C_CONOUT
        ld      a, (date_buf + 4)
        call    dec2
        ld      a, ':'
        call    C_CONOUT
        ld      a, (date_buf + 5)
        call    dec2
        call    C_CRLF
        jp      shell_loop

; dec2: print a as two decimal digits (zero padded).
dec2:
        push    bc
        ld      b, '0'
dc2_t:
        cp      10
        jr      c, dc2_u
        sub     10
        inc     b
        jr      dc2_t
dc2_u:
        push    af
        ld      a, b
        call    C_CONOUT
        pop     af
        add     a, '0'
        call    C_CONOUT
        pop     bc
        ret

msg_cent:
        db      "20", 0

date_buf:
        ds      6
