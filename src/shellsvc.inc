; shellsvc.inc - shell service nucleus (roadmap 163)
; (common layer). The core side of the shell service table
; (spec 11): the registration seat SHLSVC (33), the launch
; veneer, the pool-find veneer, the argument builder, the
; ARGADR seat implementation, and the registration-failure
; handler. Included last by every shell build.
;
; The front registers its table at startup (shell.inc):
; HL = table address, A = offered version, B = capacity.
; The core validates (version 1, capacity >= SVC_NENT)
; and fills the table: header "SS" + version, then one JP
; entry per service, in the order of the SVC_* equates
; (common.inc). A mismatch returns carry set and leaves
; the table untouched (no partial fill). The front then
; calls the services through its table (CALL SVC_xxx).
; The pool entries (9-12) exist only on X1 classic
; (EXTIOCS); elsewhere they point at i_stub, the defined
; failure (carry set), like the reserved seats.
; ---------------------------------------------------------------

; ---------------------------------------------------------------
; i_shlsvc: IOCS 33 SHLSVC - register the front's table.
;   HL = table address (>= 42 bytes), A = offered version,
;   B = entry capacity. -> carry clear: filled. carry set:
;   version/capacity mismatch (table untouched).
; ---------------------------------------------------------------
i_shlsvc:
        cp      SVC_VERSION             ; offered version must be 1
        jr      nz, shl_bad
        ld      a, b                    ; capacity
        cp      SVC_NENT                ; must hold all entries
        jr      c, shl_bad
        ; header: "SS", version
        ld      (hl), 'S'
        inc     hl
        ld      (hl), 'S'
        inc     hl
        ld      (hl), SVC_VERSION
        inc     hl
        ; fill the entries from the address list
        ld      de, svc_addr_list
        ld      b, SVC_NENT
shl_fill:
        ld      (hl), 0C3h              ; JP
        inc     hl
        ld      a, (de)
        ld      (hl), a
        inc     hl
        inc      de
        ld      a, (de)
        ld      (hl), a
        inc     hl
        inc     de
        djnz    shl_fill
        or      a                       ; carry clear: success
        ret
shl_bad:
        scf
        ret

; Service entry targets, in SVC_* order (common.inc).
svc_addr_list:
        dw      svc_exec_addr           ; 0: launch with args
        dw      fr_load_byname          ; 1: load file by name
        dw      fs_begin                ; 2: establish layer state
        dw      dir_load_n              ; 3: load directory block
        dw      fw_write_core           ; 4: allocation-inclusive write
        dw      dir_init                ; 5: format as FS1
        dw      fs_begin_fd             ; 6: establish layer state (FD)
        dw      find_entry              ; 7: find file by name
        dw      fe_ptrs                 ; 8: first entry of a block
        IF      DEFINED EXTIOCS
        dw      mm_countfree            ; 9: free pool blocks
        dw      svc_mm_find             ; 10: find pool image
        dw      mm_blkaddr              ; 11: pool block address
        dw      mm_fatget               ; 12: pool FAT value
        ELSE
        dw      i_stub                  ; 9-12: no pool on this
        dw      i_stub                  ; target; the defined
        dw      i_stub                  ; failure (carry set)
        dw      i_stub
        ENDIF

; ---------------------------------------------------------------
; svc_exec_addr: launch a routine with arguments (entry 0).
;   HL = target address, DE = args text (NUL-terminated).
;   Builds ARGBUF from the text, then jumps to the target;
;   the target's RET returns to the front (the return address
;   the front's CALL pushed is left on the stack, so the
;   stack depth at the jump matches the old G/J launch).
; ---------------------------------------------------------------
svc_exec_addr:
        push    hl
        ex      de, hl
        call    arg_build
        pop     hl
        jp      (hl)

; ---------------------------------------------------------------
; svc_mm_find: find a pool image by name (entry 10, X1 only).
;   HL = name (10 bytes, space padded) -> HL = entry, carry
;   clear; or carry set (not found). Sets (mm_nptr) for the
;   nucleus, so the caller need not touch it.
; ---------------------------------------------------------------
        IF      DEFINED EXTIOCS
svc_mm_find:
        ld      (mm_nptr), hl
        jp      mm_find
        ENDIF

; ---------------------------------------------------------------
; svc_bad: the registration failed (version/capacity
; mismatch). Print the explicit error and halt: the front
; cannot run against a core whose services it does not know.
; ---------------------------------------------------------------
svc_bad:
        ld      hl, msg_svcbad
        call    C_PRTMSG
        di
        halt
msg_svcbad:
        db      "SVC MISMATCH", 13, 10, 0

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
; (Moved here from cmd_core.inc in roadmap 163-S1: the
; argument buffer is the launch service's business, and the
; front never calls arg_build directly.)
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
; (Moved here from cmd_core.inc in roadmap 163-S1.)
; ---------------------------------------------------------------
i_argadr:
        ld      hl, ARGBUF
        and     a                       ; carry clear (success)
        ret

; ---------------------------------------------------------------
; PC-8801 service-table storage (roadmap 163). The PC-8801
; work page has no free 42-byte hole (0E900h+ is the stack),
; so the front's table lives in the image here (42 bytes:
; 3-byte header + 13 JP entries). SVCTBL (machine_pc88.inc)
; is this label. X1/MZ put the table in work-page RAM.
; ---------------------------------------------------------------
        IF      DEFINED TARGET_PC88
svc_table:
        ds      3 + 3 * SVC_NENT
        ENDIF
