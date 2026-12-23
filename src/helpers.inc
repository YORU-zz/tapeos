; helpers.inc - shell-local parsing/printing helpers
; (common layer).
; skip spaces: hl advanced past ' 's (destroys a)
skip_sp:
        ld      a, (hl)
        cp      ' '
        ret     nz
        inc     hl
        jr      skip_sp

; upcase: a -> A-Z if a-z (destroys f)
upcase:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        sub     020h
        ret

; hexval: a = char -> a = 0..15, or carry set if not hex
hexval:
        cp      '0'
        ret     c
        cp      '9' + 1
        jr      nc, hv_letter
        sub     '0'
        ret
hv_letter:
        call    upcase
        cp      'A'
        ret     c
        sub     'A' - 10
        cp      16
        ccf
        ret

; parse_hex: hl = text -> de = value, a = digit count,
;            hl advanced past digits, carry set if no digits.
;            preserves bc.
parse_hex:
        push    bc
        xor     a
        ld      d, a
        ld      e, a
        ld      b, a
ph_loop:
        ld      a, (hl)
        call    hexval
        jr      c, ph_end
        inc     hl
        inc     b
        push    hl
        ex      de, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; value * 16
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl                  ; de = new value
        pop     hl
        jr      ph_loop
ph_end:
        ld      a, b
        or      a                       ; carry clear if digits
        pop     bc
        ret     nz
        scf                             ; no digits
        ret

; Roadmap 110 nucleus shrink (2026-12-13): parse_name /
; parse_tname / parse_tname_d / prt_name have no caller in
; the X1 nucleus (the front carries its own copy of this
; file), so the nucleus image omits them. Single-image
; builds and the fronts keep them.
        IF      NOT DEFINED NUCLEUS
; parse_name: hl = text -> NAMEBUF (10 chars, space padded,
; uppercased). hl advanced past the token.
; carry set if the token is empty or longer than 10 chars.
parse_name:
        push    hl
        ld      hl, NAMEBUF
        ld      b, 10
        ld      a, ' '
pn_sp:
        ld      (hl), a
        inc     hl
        djnz    pn_sp
        pop     hl
        ld      de, NAMEBUF
        ld      c, 0                    ; c = char count
pn_lp:
        ld      a, (hl)
        cp      ' '
        jr      z, pn_end
        or      a
        jr      z, pn_end
        cp      09h                     ; TAB ends the token too
        jr      z, pn_end
        cp      20h
        jr      c, pn_bad               ; control bytes banned
        cp      7fh
        jr      z, pn_bad               ; DEL banned
        ld      a, c
        cp      10
        jr      nc, pn_bad              ; token too long
        ld      a, (hl)
        call    upcase
        ld      (de), a
        inc     hl
        inc     de
        inc     c
        jr      pn_lp
pn_end:
        ld      a, c
        or      a
        jr      z, pn_bad
        or      a                       ; carry = 0
        ret
pn_bad:
        scf
        ret

; parse_tname: hl = text -> TNAMEBUF (13 chars, space padded,
; uppercased). Used by T (load by name) and S/A (save).
;   T form: carry set when no token is present.
;   S/A form: call parse_tname_d, which substitutes the
;   default name TAPEOS when no token is present.
parse_tname:
        push    hl
        ld      hl, TNAMEBUF
        ld      b, 13
        ld      a, ' '
pt_sp:
        ld      (hl), a
        inc     hl
        djnz    pt_sp
        pop     hl
        ld      de, TNAMEBUF
        ld      c, 0
pt_lp:
        ld      a, (hl)
        cp      ' '
        jr      z, pt_end
        or      a
        jr      z, pt_end
        ld      a, c
        cp      13
        jr      nc, pt_bad
        ld      a, (hl)
        call    upcase
        ld      (de), a
        inc     hl
        inc     de
        inc     c
        jr      pt_lp
pt_end:
        ld      a, c
        or      a
        jr      z, pt_none
        or      a
        ret
pt_none:
        scf
        ret
pt_bad:
        scf
        ret

; parse_tname_d: parse_tname with the default name TAPEOS
; when the line has no token. carry set only on a bad token.
parse_tname_d:
        call    parse_tname
        ret     nc
        push    hl
        ld      hl, sv_name
        ld      de, TNAMEBUF
        ld      bc, 6
        ldir
        pop     hl
        or      a
        ret

; prt_loaded: print " LOADED" plus, unless hl is 0,
; " XXXX" (the entry / destination), then CRLF. The
; R and T success lines share it (2026-12-23); hl = 0
; is the unknown-address case (FS2 compat root load,
; data recorded at 0), shown without an address.
prt_loaded:
        ld      a, h
        or      l
        jr      z, prt_ld_msg
        push    hl
        ld      hl, msg_tload
        call    C_PRTMSG
        ld      a, ' '
        call    C_CONOUT
        pop     hl
        call    C_HEX16
        jp      C_CRLF
prt_ld_msg:
        ld      hl, msg_tload
        call    C_PRTMSG
        jp      C_CRLF

; prtmsg_loop: print hl, return to the shell loop.
; Shared tail for the message-and-prompt command
; endings (front record budget, 2026-12-23).
prtmsg_loop:
        call    C_PRTMSG
        jp      shell_loop

; prt_name: print NAMEBUF, stopping at the first space.
prt_name:
        ld      hl, NAMEBUF
        ld      b, 10
prn_lp:
        ld      a, (hl)
        cp      ' '
        ret     z
        inc     hl
        push    hl
        push    bc
        call    C_CONOUT
        pop     bc
        pop     hl
        djnz    prn_lp
        ret
        ENDIF
