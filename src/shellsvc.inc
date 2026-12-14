; shellsvc.inc - shell service nucleus (roadmap 163)
; (common layer). The core side of the shell service table
; (spec 11): the registration seat SHLSVC (33), the launch
; veneer, the pool-find veneer, the argument builder, the
; ARGADR seat implementation, and the registration-failure
; handler. Included last by every shell build.
;
; The front registers its table at startup (shell.inc):
; HL = table address, A = offered version, B = capacity.
; The core validates (version 3, capacity >= SVC_NENT)
; and fills the table: header "SS" + version, then one JP
; entry per service, in the order of the SVC_* equates
; (common.inc). A mismatch returns carry set and leaves
; the table untouched (no partial fill). The front then
; calls the services through its table (CALL SVC_xxx).
; The pool entries (9-12) exist only on X1 classic
; (EXTIOCS); elsewhere they point at i_stub, the defined
; failure (carry set), like the reserved seats.
; Roadmap 163-S2: version 2 adds entries 13-15 (debug stub
; entry, tape skip, tape-data load into the front). Entry 1
; is a veneer (svc_fs_load): a file loaded into the front
; image overwrites the front, so the veneer restores it
; through the nucleus instead of returning to it.
; ---------------------------------------------------------------

; ---------------------------------------------------------------
; i_shlsvc: IOCS 33 SHLSVC - register the front's table.
;   HL = table address, A = requested version (the oldest
;   table version the caller needs), B = entry capacity.
;   -> carry clear: filled with min(B, SVC_NENT) entries.
;   carry set: request newer than this core, or capacity
;   below the v3 floor of 17 (table untouched). Roadmap
;   110 relaxed the old exact-match contract so that a
;   version bump no longer breaks older consumers (the
;   front and TSCM register v3/17 and keep working).
; ---------------------------------------------------------------
i_shlsvc:
        or      a
        jr      z, shl_bad
        cp      SVC_VERSION + 1
        jr      nc, shl_bad             ; newer than this core
        ld      a, b                    ; capacity
        cp      17
        jr      c, shl_bad              ; below the v3 floor
        cp      SVC_NENT + 1
        jr      c, shl_cap
        ld      b, SVC_NENT             ; fill at most all entries
shl_cap:
        push    bc
        ; header: "SS", version
        ld      (hl), 'S'
        inc     hl
        ld      (hl), 'S'
        inc     hl
        ld      (hl), SVC_VERSION
        inc     hl
        ; fill the entries from the address list
        ld      de, svc_addr_list
        pop     bc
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
        dw      svc_fs_load             ; 1: load file by name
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
        IF      DEFINED DBGSTUB
        dw      dbg_main                ; 13: debug stub entry
        ELSE
        dw      i_stub                  ; 13: no stub on this target
        ENDIF
        IF      DEFINED TARGET_X1
        dw      tp_skipdat              ; 14: tape skip (X1)
        ELSE
        IF      DEFINED HAS_TAPE
        dw      tp_skipdat              ; 14: tape skip (MZ)
        ELSE
        dw      i_stub                  ; 14: no tape on this target
        ENDIF
        ENDIF
        IF      DEFINED FRONT_SEPARATE
        dw      svc_tp_load             ; 15: tape-data load (front)
        ELSE
        dw      i_stub                  ; 15: single image: the front
                                        ; calls C_TDAT directly
        ENDIF
        IF      DEFINED TARGET_MZ80K
        dw      i_stub                  ; 16-18: no scheduler /
        dw      i_stub                  ; streaming consumer on
        dw      i_stub                  ; the 80K single image and
                                        ; its 8 KB body zone
                                        ; cannot hold them (see
                                        ; fs_core.inc header);
                                        ; defined failure
        ELSE
        dw      sched_entry             ; 16: cooperative scheduler (161)
        dw      fw_alloc_core           ; 17: streaming allocation (110)
        dw      fw_commit_core          ; 18: streaming commit (110)
        ENDIF

; ---------------------------------------------------------------
; svc_exec_addr: launch a routine with arguments (entry 0).
;   HL = target address, DE = args text (NUL-terminated).
;   Builds ARGBUF from the text, then jumps to the target.
;   Single image: the target's RET returns to the front (the
;   return address the front's CALL pushed is left on the
;   stack, so the stack depth at the jump matches the old
;   G/J launch). Separated (roadmap 163-S2): the target's RET
;   returns to the nucleus restore entry (kern_return) instead,
;   because the target may have overwritten the front image;
;   the nucleus restores the front and re-enters it. The
;   front's return address is discarded (the front is
;   restored, not returned to).
; ---------------------------------------------------------------
svc_exec_addr:
        push    hl
        ex      de, hl
        call    arg_build
        pop     hl
        IF      DEFINED FRONT_SEPARATE
        call    front_evict             ; save the front first
                                        ; (RAMDISK tier, if intact)
        xor     a
        ld      (fe_prog), a            ; the program's return
                                        ; restores the front (even
                                        ; when launched from the
                                        ; monitor after an overlapping
                                        ; R load, where the front is
                                        ; not resident yet)
        ld      de, kern_return
        ex      (sp), hl                ; hl = front ret, (sp) = target
        ex      de, hl                  ; hl = kern_return, de = front ret
        ex      (sp), hl                ; (sp) = kern_return, hl = target
        jp      (hl)                    ; launch; RET -> kern_return
        ELSE
        jp      (hl)
        ENDIF

; ---------------------------------------------------------------
; svc_fs_load: load the file named in NAMEBUF to its recorded
; load address (entry 1). Carry = failure (as fr_load_byname).
; Separated (roadmap 163-S2): a file loading into the front
; image (04000h..04000h+front_len) overwrites the front code
; that called this service, so returning to the front would
; run the loaded file's bytes as shell code. The veneer
; detects the overlap and jumps to the nucleus restore entry
; (kern_return) instead - but with fe_prog set, so the
; nucleus does NOT restore the front yet (that would erase
; the program just loaded). The user is left at the minimal
; monitor's prompt, runs the program with G, and the launch
; clears fe_prog so the front is restored when the program
; returns. (A load ending exactly at 04000h takes the
; nucleus path too, harmlessly.)
; ---------------------------------------------------------------
svc_fs_load:
        call    fr_load_byname
        ret     c
        IF      DEFINED FRONT_SEPARATE
        ; Overlap with [FRONT_BASE, FRONT_BASE + front_len)?
        ; Overlap iff target < front_end AND end > FRONT_BASE.
        ld      hl, (front_len)
        ld      de, FRONT_BASE
        add     hl, de                  ; hl = front end
        ex      de, hl                  ; de = front end
        ld      hl, (fr_ptr)            ; hl = target
        or      a
        sbc     hl, de                  ; target - front end
        jr      nc, sfl_done            ; target >= front end: safe
        ; target < front end: overlap iff end > FRONT_BASE
        ld      hl, (fr_ptr)
        ld      de, (fr_size)
        add     hl, de                  ; hl = end (target + size)
        jr      c, sfl_ovl              ; wrapped past FFFFh: overlaps
        ld      a, h
        cp      040h
        jr      c, sfl_done             ; end < 04000h: safe
        ; end >= 04000h: overlaps (end == 04000h included, harmless)
sfl_ovl:
        ld      a, 1
        ld      (fe_prog), a            ; program resident at
                                        ; FRONT_BASE: hold the
                                        ; front restore until it runs
        jp      kern_return             ; monitor (quiet), no restore
sfl_done:
        ENDIF
        ret

; ---------------------------------------------------------------
; svc_tp_load: tape-data read for the front (entry 15).
;   HL = target, DE = length. The tape is positioned after
;   the info block by the front's scan. The front calls this
;   only when the target overlaps the front image (it checked
;   first): the read overwrites the front, so the routine
;   jumps to the nucleus restore entry (kern_return) instead
;   of returning - with fe_prog set, so the nucleus does NOT
;   restore the front yet (that would erase the program just
;   loaded). Carry from i_tdat (read error) is ignored here:
;   the user is left at the monitor's prompt either way and
;   runs the program with G (or retries the front with F).
;   Separated build only. The read goes through the IOCS
;   table (C_TDAT) rather than the raw i_tdat label: the
;   PC-8801 has no tape layer and no i_tdat label (its TDAT
;   entry is i_stub), and the table call keeps this routine
;   assemblable on every target (roadmap 163-S3).
; ---------------------------------------------------------------
        IF      DEFINED FRONT_SEPARATE
svc_tp_load:
        call    C_TDAT
        ld      a, 1
        ld      (fe_prog), a            ; program resident at
                                        ; FRONT_BASE: hold the
                                        ; front restore until it runs
        jp      kern_return
        ENDIF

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
; Single-image builds only: in the separated build the
; front returns to the nucleus, whose kern_front_failed
; (frontload*.inc) prints the same text, so this block is
; unreachable there (roadmap 110 nucleus shrink).
; ---------------------------------------------------------------
        IF      NOT DEFINED FRONT_SEPARATE
svc_bad:
        ld      hl, msg_svcbad
        call    C_PRTMSG
        di
        halt
msg_svcbad:
        db      "SVC MISMATCH", 13, 10, 0
        ENDIF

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
; syscall_entry: the RST 08H system-call dispatcher
; (roadmap 247, spec 12). The byte after the RST is the
; call number; the return address is advanced past it.
; AF/BC/DE/HL (flags included) reach the target exactly as
; the caller left them, and the target is entered with
; only the (advanced) return address on the stack - the
; same stack shape as a CALL to the seat/service. Peak
; stack use inside the dispatcher is the return address
; plus three pushes (8 bytes total, 6 beyond a plain
; CALL); the target's own consumption is unchanged.
;   0x00-0x23: IOCS seats 0-35, entered through the
;     IOCS_BASE jump table itself (the JP there executes),
;     so a hooked/replaced seat is honoured.
;   0x40-0x52: shell services 0-18, taken straight from
;     svc_addr_list - no SHLSVC registration needed.
;   0xF0 SYSCAP: A = number -> A = 1 present / 2 not
;     defined in v1, carry clear (0 = defined but its
;     backing absent occurs only on the MZ-80K ROM form).
;     BC/DE/HL preserved; Z reflects A == 0.
;   0xF1 SYSVER: -> A = 1, carry clear. BC/DE/HL kept.
;   else: unimplemented - carry set, A and BC/DE/HL kept,
;     other flags kept (the i_stub convention, plus A).
; The MZ-80K body excludes this: its ROM owns 0008h and
; carries its own dispatcher (ipl_mz80k.z80), which reaches
; the services through the registered SVCTBL instead.
; ---------------------------------------------------------------
        IF      NOT DEFINED TARGET_MZ80K
syscall_entry:
        push    hl
        push    de
        push    af
        ld      hl, 6
        add     hl, sp                  ; hl -> return address
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de -> inline number
        ld      a, (de)
        inc     de                      ; de = true return
        ld      (hl), d
        dec     hl
        ld      (hl), e                 ; stack return advanced
        cp      024h
        jr      c, sys_iocs
        cp      040h
        jr      c, sys_unimpl
        cp      053h
        jr      c, sys_svc
        cp      SYS_SYSCAP
        jr      z, sys_cap
        cp      SYS_SYSVER
        jr      nz, sys_unimpl
        pop     af
        ld      a, 1                    ; SYSVER: version 1
        or      a                       ; carry clear
        pop     de
        pop     hl
        ret
sys_unimpl:
        pop     af
        scf                             ; defined failure, A kept
        pop     de
        pop     hl
        ret
sys_cap:
        ld      hl, 1
        add     hl, sp                  ; saved A (the query)
        ld      a, (hl)
        cp      024h
        jr      c, sys_cap_yes
        cp      040h
        jr      c, sys_cap_unk
        cp      053h
        jr      c, sys_cap_yes
        cp      SYS_SYSCAP
        jr      z, sys_cap_yes
        cp      SYS_SYSVER
        jr      nz, sys_cap_unk
sys_cap_yes:
        ld      e, 1
        jr      sys_cap_out
sys_cap_unk:
        ld      e, 2
sys_cap_out:
        pop     af
        ld      a, e
        or      a                       ; carry clear, Z = (A==0)
        pop     de
        pop     hl
        ret
sys_iocs:
        ld      l, a
        ld      h, 0
        ld      e, l
        ld      d, h
        add     hl, hl
        add     hl, de                  ; hl = 3 * seat
        ld      de, IOCS_BASE
        add     hl, de                  ; hl = table entry
        jr      sys_go
sys_svc:
        sub     040h
        add     a, a                    ; 2 * service
        ld      l, a
        ld      h, 0
        ld      de, svc_addr_list
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                  ; hl = service address
sys_go:
        pop     af
        pop     de
        ex      (sp), hl                ; hl restored, target stacked
        ret                             ; jump to the target
        ENDIF

; ---------------------------------------------------------------
; PC-8801 service-table storage (roadmap 163). The PC-8801
; work page has no free 51-byte hole (0E900h+ is the stack),
; so the front's table lives in the image here (51 bytes:
; 3-byte header + 16 JP entries). SVCTBL (machine_pc88.inc)
; is this label. X1/MZ put the table in work-page RAM.
; ---------------------------------------------------------------
        IF      DEFINED TARGET_PC88
svc_table:
        ds      3 + 3 * SVC_NENT
        ENDIF
