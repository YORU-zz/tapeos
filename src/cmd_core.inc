; cmd_core.inc - core shell commands D/E/M/G (common layer).
; ---------------------------------------------------------------
; D [addr] - dump 128 bytes (hex + ASCII)
; ---------------------------------------------------------------
cmd_dump:
        call    skip_sp
        call    parse_hex               ; de = value, carry if none
        jr      c, cd_use
        ex      de, hl
        ld      (dump_ptr), hl
        ex      de, hl
cd_use:
        ld      hl, (dump_ptr)
        ld      b, 8                    ; 8 lines x 16 bytes
cd_line:
        push    bc
        call    C_HEX16                 ; address (hl preserved)
        ld      a, ':'
        call    C_CONOUT
        ld      a, ' '
        call    C_CONOUT
        push    hl                      ; line start (for ASCII pass)
        ld      b, 16
cd_hex:
        ld      a, (hl)
        inc     hl
        push    hl
        push    bc
        call    C_HEXOUT
        ld      a, ' '
        call    C_CONOUT
        pop     bc
        pop     hl
        djnz    cd_hex
        pop     hl                      ; line start
        ld      b, 16
cd_asc:
        ld      a, (hl)
        inc     hl
        cp      020h
        jr      c, cd_dot
        cp      07fh
        jr      c, cd_ok
cd_dot:
        ld      a, '.'
cd_ok:
        push    hl
        push    bc
        call    C_CONOUT
        pop     bc
        pop     hl
        djnz    cd_asc
        call    C_CRLF
        pop     bc
        djnz    cd_line
        ld      (dump_ptr), hl
        jp      shell_loop

; ---------------------------------------------------------------
; E addr - examine/modify bytes interactively
;   per byte: shows "XXXX: XX " and reads a line:
;   empty = next, hex byte = write + next, "." = quit
; ---------------------------------------------------------------
cmd_exam:
        call    skip_sp
        call    parse_hex
        jp      c, err_exit
        ex      de, hl                  ; hl = address
ce_loop:
        push    hl
        call    C_HEX16
        ld      a, ':'
        call    C_CONOUT
        ld      a, ' '
        call    C_CONOUT
        pop     hl
        push    hl
        ld      a, (hl)
        call    C_HEXOUT
        ld      a, ' '
        call    C_CONOUT
        ld      hl, SUBBUF
        ld      b, 8
        call    C_GETLIN                ; a = length
        pop     hl                      ; hl = address
        or      a
        jr      z, ce_next              ; empty -> next byte
        push    hl
        ld      hl, SUBBUF
        ld      a, (hl)
        cp      '.'
        jr      z, ce_quit
        call    parse_hex
        jr      c, ce_bad
        pop     hl
        ld      a, e
        ld      (hl), a
        jr      ce_next2
ce_bad:
        pop     hl
        jr      ce_loop                 ; re-prompt same address
ce_quit:
        pop     hl
        jp      shell_loop
ce_next:
        inc     hl
        jr      ce_loop
ce_next2:
        inc     hl
        jr      ce_loop

; ---------------------------------------------------------------
; M addr bb [bb ...] - write bytes
; (target pointer kept in BC; parse_hex preserves BC)
; ---------------------------------------------------------------
cmd_mod:
        call    skip_sp
        call    parse_hex
        jp      c, err_exit
        ld      b, d
        ld      c, e                    ; bc = target address
cm_loop:
        call    skip_sp
        ld      a, (hl)
        or      a
        jp      z, shell_loop           ; end of line -> done
        call    parse_hex
        jp      c, err_exit
        ld      a, e
        ld      (bc), a
        inc     bc
        jr      cm_loop

; ---------------------------------------------------------------
; G [addr] [args...] / J [addr] [args...] - call a routine
; (RET returns to the shell). With no address, calls the
; built-in demo routine.
; The text after the address is the launched program's
; command-line arguments (roadmap 82): arg_build copies the
; tokens into ARGBUF before the jump, so the program can
; read them with the ARGADR service (IOCS 32) and the
; arglib.inc library. The demo launch clears the buffer
; (argc = 0) so no stale arguments survive.
; ---------------------------------------------------------------
cmd_go:
        call    skip_sp
        call    parse_hex
        jr      c, cg_demo
        ex      de, hl                  ; hl = target, de = args text
        push    hl
        ex      de, hl                  ; hl = args text
        call    arg_build
        pop     hl
        jr      cg_call
cg_demo:
        xor     a                       ; demo: no arguments
        ld      (ARGBUF), a
        ld      hl, demo_g
cg_call:
        ld      bc, shell_loop
        push    bc
        jp      (hl)

demo_g:
        ld      hl, msg_demo
        call    C_PRTMSG
        ret

; ---------------------------------------------------------------
; arg_build: hl = args text (NUL-terminated, the remainder of
; the shell line after the G/J address) -> build ARGBUF.
; Format: +0 argc, +1.. argv pointer table (ARG_MAX x 2),
; then NUL-terminated token strings. Tokens are split on
; spaces (runs collapsed) and copied verbatim. At most
; ARG_MAX tokens; further tokens are dropped. The 64-byte
; buffer cannot overflow from a shell line: the line is at
; most 40 characters, so the argument text is at most 33
; characters (8 tokens need at most 33 + 8 NUL bytes, plus
; the 17-byte header = 58 bytes). Destroys af/bc/de/hl.
; ---------------------------------------------------------------
arg_build:
        ld      de, ARGBUF + 1 + 2 * ARG_MAX   ; string area
        ld      bc, ARGBUF + 1          ; argv table pointer
ab_skip:
        ld      a, (hl)
        or      a
        jr      z, ab_done              ; end of line
        cp      ' '
        jr      z, ab_next              ; skip spaces
        ld      a, c                    ; table full? (bc advances
        cp      (ARGBUF + 1 + 2 * ARG_MAX) & 0FFh
        jr      z, ab_done              ;  by 2 per token; the low
                                        ;  byte alone decides: the
                                        ;  table never wraps)
        ld      a, e                    ; record argv pointer
        ld      (bc), a
        inc     bc
        ld      a, d
        ld      (bc), a
        inc     bc
ab_copy:
        ld      a, (hl)
        or      a
        jr      z, ab_tok_end
        cp      ' '
        jr      z, ab_tok_end
        ld      (de), a
        inc     de
        inc     hl
        jr      ab_copy
ab_tok_end:
        xor     a
        ld      (de), a                 ; NUL-terminate the token
        inc     de
        jr      ab_skip
ab_next:
        inc     hl
        jr      ab_skip
ab_done:
        ld      a, c                    ; argc = (bc - table) / 2
        sub     (ARGBUF + 1) & 0FFh     ; (b is unchanged, c never
        srl     a                       ;  wraps within ARG_MAX)
        ld      (ARGBUF), a
        ret

; ---------------------------------------------------------------
; i_argadr: IOCS 32 ARGADR - return the argument buffer address.
; CALL C_ARGADR -> HL = ARGBUF, carry clear. BC/DE preserved.
; ---------------------------------------------------------------
i_argadr:
        ld      hl, ARGBUF
        and     a                       ; carry clear (success)
        ret

