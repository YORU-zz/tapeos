; shellsvc.inc - shell service nucleus (roadmap 163)
        include "src/fsmdef.inc"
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
        inc     de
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
        IF      DEFINED KPROF
        dw      kp_t36
        dw      kp_t37
        dw      kp_t38
        dw      kp_t39
        dw      kp_t40
        dw      kp_t41
        dw      kp_t42
        dw      kp_t43
        dw      kp_t44
        dw      kp_t45
        dw      kp_t46
        dw      kp_t47
        dw      kp_t48
        dw      kp_t49
        dw      kp_t50
        dw      kp_t51
        dw      kp_t52
        dw      kp_t53
        dw      kp_t54
        dw      kp_t55
        dw      kp_t56
        dw      kp_t57
        dw      kp_t58
        dw      kp_t59
        dw      kp_t60
        dw      kp_t61
        dw      kp_t62
        dw      kp_t63
        dw      kp_t64
        dw      kp_t65
        dw      kp_t66
        dw      kp_t67
        ELSE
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
        IF      DEFINED TARGET_X1
        dw      fsm_stub19              ; 19-27: FS2 services
        dw      fsm_stub20              ; (spec 3.7.2/3.7.3),
        dw      fsm_stub21              ; veneered to the mounted
        dw      fsm_stub22              ; FSMOD module
        dw      fsm_stub23
        dw      fsm_stub24
        dw      fsm_stub25
        dw      fsm_stub26
        dw      fsm_stub27
        dw      fsm_stub28              ; 28-30: FS2 utility
        dw      fsm_stub29              ; services (enum/rename/
        dw      fsm_stub30              ; rebuild, utility ovl)
        ELSE
        dw      i_stub                  ; 19-30: no FS2 layer on
        dw      i_stub                  ; this target yet; the
        dw      i_stub                  ; defined failure
        dw      i_stub
        dw      i_stub
        dw      i_stub
        dw      i_stub
        dw      i_stub
        dw      i_stub
        dw      i_stub
        dw      i_stub
        dw      i_stub
        ENDIF
        IF      DEFINED TARGET_MZ80K
        dw      i_stub                  ; 31: ENV excluded on the
                                        ; 80K single image (body
                                        ; zone); defined failure
        ELSE
        dw      svc_env                 ; 31: PATH/LIBPATH/cwd
                                        ; state (spec 3.7.4)
        ENDIF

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
; ARG_MAX tokens; further tokens are dropped. The string
; area is bounded at ARGBUF+62 (+63 is the exit-code cell):
; B23 widened the 80-column shell line to 63 chars, whose
; argument text no longer always fits, so an over-long
; token is truncated there and later tokens are dropped
; (the defined form; the 40-column line still always fits
; whole). Destroys af/bc/de/hl.
; (Moved here from cmd_core.inc in roadmap 163-S1: the
; argument buffer is the launch service's business, and the
; front never calls arg_build directly.)
; ---------------------------------------------------------------
arg_build:
        xor     a
        ld      (ARGBUF + 63), a        ; exit code cleared
        ld      de, ARGBUF + 1 + 2 * ARG_MAX   ; string area
        ld      bc, ARGBUF + 1          ; argv table pointer
ab_skip:
        call    skip_sp
        ld      a, (hl)
        or      a
        jr      z, ab_done              ; end of line
        ld      a, c                    ; table full? (bc advances
        cp      (ARGBUF + 1 + 2 * ARG_MAX) & 0FFh
        jr      z, ab_done              ;  by 2 per token; the low
                                        ;  byte alone decides: the
                                        ;  table never wraps)
        ld      a, e                    ; string area full?
        cp      (ARGBUF + 62) & 0FFh    ; (B23 bound, above)
        jr      nc, ab_done
        ld      (bc), a                 ; record argv pointer
        inc     bc
        ld      a, d
        ld      (bc), a
        inc     bc
ab_copy:
        ld      a, e
        cp      (ARGBUF + 62) & 0FFh
        jr      nc, ab_tok_end             ; truncate at +62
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
;   0x40-0x5F: shell services 0-31, taken straight from
;     svc_addr_list - no SHLSVC registration needed.
;   0x60-0x63, 0x70/0x71, 0x80-0x82, 0x90/0x91: the
;     display / graphic / PSG / PCG layers (roadmaps
;     248/250, spec 13/14), via sys_tab below.
;   0xF0 SYSCAP: A = number -> A = 1 present / 2 not
;     defined in this version, carry clear (0 = defined
;     but its backing absent occurs only on the MZ-80K
;     ROM form). BC/DE/HL preserved; Z reflects A == 0.
;   0xF1 SYSVER: -> A = 14, carry clear. BC/DE/HL kept.
;   (13: B20 font/graphic/text-display drivers 64/72/92)
;   (10: RD1 second RAMDISK unit + EMM cap lift, spec 2.4;
;    11: SYS_GRAM_EVICT 0x63, inventory B3)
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
        push    bc                      ; table scan uses b
        ld      hl, 8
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
        cp      060h
        jr      c, sys_svc
        call    sys_tab_scan
        jr      c, sys_unimpl
sys_tab_hit:
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                  ; hl = target
        jr      sys_go
sys_unimpl:
        pop     bc
        pop     af
        scf                             ; defined failure, A kept
        pop     de
        pop     hl
        ret
; sys_cap_entry: SYSCAP target (entered like a service:
; A = number to ask about -> A = 1 present / 2 unknown,
; carry clear, BC/DE/HL preserved).
sys_cap_entry:
        cp      024h
        jr      c, sys_cap_yes
        cp      040h
        jr      c, sys_cap_unk
        cp      060h
        jr      c, sys_cap_yes
        push    bc
        push    hl
        call    sys_tab_scan
        pop     hl
        pop     bc
        jr      c, sys_cap_unk
        jr      sys_cap_yes
; sys_tab_scan: a = call number -> hl = sys_tab entry,
; carry clear; carry set = not in table. Destroys b, hl.
sys_tab_scan:
        ld      hl, sys_tab
        ld      b, 18
sys_tab_lp:
        cp      (hl)
        ret     z
        inc     hl
        inc     hl
        inc     hl
        djnz    sys_tab_lp
        scf
        ret
sys_cap_unk:
        ld      a, 2
        or      a
        ret
sys_cap_yes:
        ld      a, 1
        or      a
        ret
sys_ver_entry:
        ld      a, 14                   ; SYSVER: version 14
                                        ; (font-height rows)
        or      a                       ; carry clear
        ret
sys_iocs:
        ld      hl, IOCS_BASE
        ld      e, a
        ld      d, 0
        add     hl, de
        add     hl, de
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
        pop     bc
        pop     af
        pop     de
        ex      (sp), hl                ; hl restored, target stacked
        ret                             ; jump to the target

sys_tab:
        db      SYS_DISP_GRAM
        dw      disp_gram
        db      SYS_DISP_INFO
        dw      disp_info
        db      SYS_DISP_MODE
        dw      disp_mode
        db      SYS_GRAM_EVICT
        dw      gram_evict
        db      SYS_GRF_CLEAR
        dw      grf_clear
        db      SYS_GRF_POINT
        dw      grf_point
        db      SYS_PSG_REG
        dw      psg_reg
        db      SYS_PSG_TONE
        dw      psg_tone
        db      SYS_PSG_MUTE
        dw      psg_mute
        db      SYS_PCG_DEF
        dw      pcg_def
        db      SYS_PCG_INFO
        dw      pcg_info
        db      SYS_SYSCAP
        dw      sys_cap_entry
        db      SYS_SYSVER
        dw      sys_ver_entry
        db      SYS_PM_EXEC
        dw      pm_exec_stub
        db      SYS_PM_INFO
        dw      pm_info_stub
        db      SYS_TDISP
        dw      gfx_tdisp
        db      SYS_GRF_DRAW
        dw      gfx_grf
        db      SYS_FONT
        dw      gfx_font
; pm_exec_stub / pm_info_stub: PM layer entries
; (0xA0/0xA1).  The body is resident at 0xF700
; (.PMOVL, src/pmovl.z80) when installed; the stub
; checks the magic and jumps there with C = op and
; the caller's HL/BC pushed (the PM frame).  Absent
; = carry set, A = 0.  X1 only; elsewhere the
; defined failure with A kept.
pm_exec_stub:
        IF      DEFINED TARGET_X1
        ld      c, 0
        jr      pm_stub
pm_info_stub:
        ld      c, 1
pm_stub:
        push    hl
        ld      hl, 0f702h
        ld      a, (hl)
        cp      '.'
        jr      nz, pm_absent
        inc     hl
        ld      a, (hl)
        cp      'P'
        jr      nz, pm_absent
        inc     hl
        ld      a, (hl)
        cp      'M'
        jr      nz, pm_absent
        pop     hl
        push    bc
        push    hl
        jp      0f709h
pm_absent:
        pop     hl
        xor     a
        scf
        ret
        ELSE
        scf
        ret
pm_info_stub:
        scf
        ret
        ENDIF


; gfx_tdisp / gfx_grf / gfx_font: B20 driver entries
; (SYS_TDISP 64h / SYS_GRF_DRAW 72h / SYS_FONT 92h,
; spec 13.6/14.5).  The bodies are the .GFXDRV pool
; module at 9000h (src/gfxdrv.z80, installed by
; GFXSET / DEVCTRL / USE); the nucleus checks the
; "GF" magic and jumps to its gate with C = entry,
; A = function, HL = param block.  Absent (or another
; pool occupant): carry set, A = 2.  X1 only; other
; machines take the defined failure (dg_bad).
        IF      DEFINED TARGET_X1
gfx_tdisp:
        ld      c, 0
        jr      gfx_go
gfx_grf:
        ld      c, 1
        jr      gfx_go
gfx_font:
        ld      c, 2
gfx_go:
        push    af
        ld      a, (09000h)
        cp      'G'
        jr      nz, gfx_absent
        ld      a, (09001h)
        cp      'F'
        jr      nz, gfx_absent
        pop     af
        jp      09004h
gfx_absent:
        pop     af
        ld      a, 2
        scf
        ret
        ELSE
gfx_tdisp equ     dg_bad
gfx_grf equ       dg_bad
gfx_font equ      dg_bad
        ENDIF

; ---------------------------------------------------------------
; Display / graphic layers (roadmap 248, spec 13). The
; display layer owns display control only: plane
; visibility (the roadmap-86 convention's switch, moved
; here from gramctl.inc's per-program port code) and the
; dimension query (roadmap 232's helper seat). The
; graphic layer owns drawing into the plane: clear and
; point are the first primitives; line / blit / glyph
; numbers (0x72-0x7F) stay reserved for the graphic
; driver (42) and font driver (136) work. Neither layer
; calls the other: drawing does not change visibility,
; visibility does not touch plane contents. The MZ-80K
; form of these numbers lives in its IPL ROM
; (ipl_mz80k.z80): no graphics plane there, so DISP_GRAM
; and the graphic numbers are the defined failure and
; DISP_INFO reports a zero-size plane.
; ---------------------------------------------------------------

; disp_gram: SYS_DISP_GRAM. A = 0 hide / 1 show the
; graphics plane (spec 2.11 switch). -> A = 0, carry
; clear; bad argument: carry set, A kept. BC/DE/HL kept.
disp_gram:
        or      a
        jr      z, dg_off
        cp      1
        jr      nz, dg_bad
        IF      DEFINED TARGET_PC88
        ld      a, 01bh                 ; VDISP+COLOR+64RAM+200
        out     (031h), a
        xor     a
        ret
        ELSE
        IF      DEFINED TARGET_MZ80B
        ld      a, 002h                 ; render page 0
        out     (0f5h), a
        xor     a
        ret
        ELSE
        push    hl                      ; BC/DE/HL kept
        push    de
        ld      hl, dg_pal_on           ; X1: default palette
        ld      e, 4                    ; B/R/G + text priority
        jr      dg_out
        ENDIF
        ENDIF
dg_off:
        IF      DEFINED TARGET_PC88
        ld      a, 00ah                 ; COLOR+64RAM, no VDISP
        out     (031h), a
        xor     a
        ret
        ELSE
        IF      DEFINED TARGET_MZ80B
        xor     a                       ; render none
        out     (0f5h), a
        ret
        ELSE
        push    hl
        push    de
        ld      hl, dg_pal_off          ; X1: palette all black
        ld      e, 3
dg_out:
        push    bc
        ld      bc, 01000h
dg_lp:
        ld      a, (hl)
        out     (c), a
        inc     hl
        inc     b
        dec     e
        jr      nz, dg_lp
        pop     bc
        pop     de
        pop     hl
        xor     a                       ; A = 0, carry clear
        ret
dg_pal_on:
        db      0aah, 0cch, 0f0h, 0
dg_pal_off:
        db      0, 0, 0
        ENDIF
        ENDIF
dg_bad:
        scf
        ret

; disp_info: SYS_DISP_INFO. -> B = text cols, C = text
; rows, D = gram width / 8, E = gram height / 8,
; A = flags (bit0: graphics plane present, bit1:
; palette ports), carry clear. HL preserved. Dimensions
; are the logical TapeOS screen (40x25 text at boot;
; columns switch by SYS_DISP_MODE, roadmap 232, rows by
; the font cell height through the TDISP driver, 25/16/
; 12, spec 13.6; the PC-8801 CRTC's physical 80 columns
; are still mapped to the logical 40, display_pc88.inc).
disp_info:
        IF      DEFINED TARGET_X1
        ld      a, (scr_h)              ; current rows (25/16/
        ld      c, a                    ; 12 by font cell height)
        ld      a, (scr_w)              ; current columns
        ld      b, a                    ; (40/80, roadmap 232)
        ELSE
        ld      a, (scr_w)              ; current columns
        ld      b, a                    ; (40/80, roadmap 232)
        ld      c, SCRH
        ENDIF
        IF      DEFINED TARGET_PC88
        ld      de, 80 * 256 + 25       ; 640x200
        ld      a, 001h
        ELSE
        IF      DEFINED TARGET_MZ80B
        ld      de, 40 * 256 + 25       ; 320x200 mono
        ld      a, 001h
        ELSE
        ld      d, b                    ; X1: plane width
        ld      e, 25                   ; follows columns:
        ld      a, 003h                 ; 40=320x200, 80=640x200
        ENDIF
        ENDIF
        or      a                       ; carry clear
        ret

; disp_mode: SYS_DISP_MODE (roadmap 232, spec 13.5).
; A = 40 or 80 text columns. The mode switch itself
; lives in the .SYSOVL overlay with the PCG writer
; (src/sysovl.z80): both are display-layer services
; used at most once per program run, and the nucleus
; seat has no room for either body. Argument
; validation stays here so a bad argument is the
; defined failure without touching the disk; overlay
; absent from both drives is likewise carry set, A
; kept (the no-mode-machine form). BC/DE/HL preserved
; by the trampoline + overlay contract.
disp_mode:
        IF      DEFINED TARGET_X1
        cp      40
        jr      z, dm_go
        cp      80
        jr      nz, dg_bad              ; scf / ret, A kept
dm_go:
        push    bc                      ; caller BC
        push    hl                      ; caller HL
        ld      c, 1                    ; .SYSOVL entry 1
        jr      ge_jp
        ELSE
        scf                             ; no width mode here
        ret
        ENDIF

; gram_evict: SYS_GRAM_EVICT (inventory B3, spec
; 3.7.8/13.4). Display consumers call this just before
; GRAMST arbitration: when the dd-mmap store owns the
; plane ('D', the store-mode default of decision 13)
; the store files evacuate to EM0:/MM0: and the plane
; is released, so the consumer takes it; any other
; owner (or none) is a no-op success and arbitration
; proceeds as before. The body is entry 2 of the
; .SYSOVL overlay (src/sysovl.z80); the nucleus keeps
; only this owner check, so the common path never
; touches the disk. Refusal (pin/resident/zombie/ref
; file, RD riding on GRAM, no destination room/name,
; overlay absent): carry set, A = 'D', the store keeps
; the plane and the consumer degrades. Machines with
; no GRAM store answer success (nothing to evacuate).
; BC/DE/HL/IX preserved. EPOOL is ensured resident
; here, before the overlay load: the evacuation body
; runs from the 0EFA0 seat and its EM0: accesses must
; never trigger an EPADR reload, whose FS load would
; evict that seat (FSMVEN) under the running body.
; EPADR failure is ignored - the body then degrades
; to MM0:-only (it seat-checks EPOOL before use).
gram_evict:
        IF      DEFINED TARGET_X1
        ld      a, (0e6f0h)             ; GRAMST owner
        cp      'D'
        jr      z, ge_go
        xor     a                       ; not the store: done
        ret
ge_go:
        push    hl
        call    C_EPADR                 ; EPOOL resident
        pop     hl
        push    bc                      ; caller BC
        push    hl                      ; caller HL
        ld      c, 2                    ; .SYSOVL entry 2
ge_jp:  ld      hl, sysovl_name
        jp      ovl_tramp
        ELSE
        xor     a                       ; no GRAM store here
        ret
        ENDIF

; grf_clear: SYS_GRF_CLEAR. Zero the whole graphics
; plane (all planes/pages the display switch can show).
; Visibility is not changed. -> A = 0, carry clear.
; BC/DE/HL destroyed.
grf_clear:
        IF      DEFINED TARGET_PC88
        ld      hl, pc88_gclr           ; stub -> low RAM: the
        ld      de, GVTRAMP             ; kernel and stack sit
        ld      bc, pc88_gclr_end - pc88_gclr
        ldir                            ; inside the bank window
        call    GVTRAMP
        xor     a
        ret
        ELSE
        IF      DEFINED TARGET_MZ80B
        ld      hl, 0e000h              ; page 0 window (the
        ld      de, 0e001h              ; CPU window page is 0
        ld      bc, 01fffh              ; in both display
        ld      (hl), 0                 ; states, spec 2.11)
        ldir
        xor     a
        ret
        ELSE
        call    clear_gram              ; X1 (gram_x1.inc)
        xor     a
        ret
        ENDIF
        ENDIF

; grf_point: SYS_GRF_POINT. HL = x, DE = y, A = colour
; (bit0 B, bit1 R, bit2 G; mono machines: 0 clears, any
; other value sets). Planes whose colour bit is clear
; have the pixel cleared, so A = 0 erases. Visibility
; is not changed. -> carry clear; out of range: carry
; set. BC/DE/HL and IX/IY destroyed. Not reentrant
; (static work bytes below).
grf_point:
        ld      (gp_color), a
        ld      a, d
        or      a
        jp      nz, gp_bad              ; y >= 256
        ld      a, e
        cp      200
        jp      nc, gp_bad              ; y >= 200
        IF      DEFINED TARGET_PC88
        ld      a, h                    ; x < 640
        cp      3
        jr      nc, gp_bad
        cp      2
        jr      nz, gp_range_ok
        ld      a, l
        cp      128
        jr      nc, gp_bad
        ELSE
        ld      a, h                    ; x < 768 first, then
        cp      3                       ; x / 8 < scr_w below:
        jp      nc, gp_bad              ; 40 cols = 320x200,
        ld      a, l                    ; 80 cols = 640x200
        and     7                       ; (MZ-80B scr_w stays
        ld      c, a                    ; 40). hl ends as x / 8
        srl     h                       ; and c as x & 7 for
        rr      l                       ; the mask code below
        srl     h
        rr      l
        srl     h
        rr      l
        ld      a, (scr_w)
        dec     a
        cp      l
        jr      c, gp_bad
        ENDIF
gp_range_ok:
        IF      DEFINED TARGET_PC88
        ; offset = y * 80 + x / 8, mask = 128 >> (x & 7)
        ld      a, l
        and     7
        ld      b, a
        ld      a, 080h
        jr      z, gp_pc_mask
gp_pc_mlp:
        srl     a
        djnz    gp_pc_mlp
gp_pc_mask:
        ld      (gp_mask), a
        srl     h                       ; x / 8
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l
        push    hl                      ; x / 8
        ld      h, 0
        ld      l, e                    ; y
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; y * 16
        ld      d, h
        ld      e, l
        add     hl, hl
        add     hl, hl                  ; y * 64
        add     hl, de                  ; y * 80
        pop     de
        add     hl, de                  ; offset
        push    hl
        ld      hl, pc88_gpt
        ld      de, GVTRAMP
        ld      bc, pc88_gpt_end - pc88_gpt
        ldir
        pop     hl                      ; offset
        ld      a, (gp_mask)
        ld      b, a
        ld      a, (gp_color)
        call    GVTRAMP
        or      a                       ; carry clear, A = colour
        ret
        ELSE
        IF      DEFINED TARGET_MZ80B
        ; addr = 0e000h + y * 40 + x / 8, mask = 1 << (x & 7)
        ; (bit 0 is the leftmost pixel, kanji_mz80b.inc);
        ; hl = x / 8 and c = x & 7 from the range check
        ld      a, c
        or      a
        ld      b, a
        ld      a, 001h
        jr      z, gp_mz_mask
gp_mz_mlp:
        add     a, a
        djnz    gp_mz_mlp
gp_mz_mask:
        ld      (gp_mask), a
        push    hl
        ld      h, 0
        ld      l, e                    ; y
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; y * 8
        ld      d, h
        ld      e, l
        add     hl, hl
        add     hl, hl                  ; y * 32
        add     hl, de                  ; y * 40
        pop     de
        add     hl, de
        ld      de, 0e000h
        add     hl, de                  ; window address
        ld      a, (gp_color)
        or      a
        jr      z, gp_mz_clr
        ld      a, (gp_mask)
        or      (hl)
        ld      (hl), a
        xor     a
        inc     a                       ; A = 1, carry clear
        ret
gp_mz_clr:
        ld      a, (gp_mask)
        cpl
        and     (hl)
        ld      (hl), a
        xor     a                       ; A = 0, carry clear
        ret
        ELSE
        ; X1: cell = (y / 8) * scr_w + x / 8, row = y & 7,
        ; mask = 128 >> (x & 7); plane row ports are
        ; ((8 + row) << 11) + cell, then +8, +8 (B/R/G).
        ; hl = x / 8 and c = x & 7 from the range check.
        ld      a, e
        and     7
        ld      (gp_row), a
        ld      a, c
        or      a
        ld      b, a
        ld      a, 080h
        jr      z, gp_x1_mask
gp_x1_mlp:
        srl     a
        djnz    gp_x1_mlp
gp_x1_mask:
        ld      (gp_mask), a
        push    hl                      ; x / 8
        ld      a, e
        srl     a
        srl     a
        srl     a                       ; y / 8 (0..24)
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; (y/8) * 8
        ld      d, h
        ld      e, l
        add     hl, hl
        add     hl, hl                  ; (y/8) * 32
        add     hl, de                  ; (y/8) * 40
        ld      a, (scr_w)              ; 80 cols: double to
        cp      80                      ; (y/8) * 80 (640 wide)
        jr      nz, gp_x1_cell
        add     hl, hl
gp_x1_cell:
        pop     de
        add     hl, de                  ; cell
        ld      (gp_cell), hl
        ld      a, (gp_row)
        add     a, 8                    ; first plane offset
        ld      (gp_j), a
        ld      b, 3                    ; B, R, G planes
gp_x1_plane:
        push    bc
        ld      hl, (gp_cell)           ; cell < 2048: h < 8
        ld      a, (gp_j)
        add     a, a
        add     a, a
        add     a, a                    ; j * 8 = port high
        or      h
        ld      b, a                    ; BC = port
        ld      c, l
        in      a, (c)
        ld      d, a                    ; current byte
        ld      a, (gp_color)
        and     001h
        jr      z, gp_x1_clr
        ld      a, (gp_mask)
        or      d
        jr      gp_x1_out
gp_x1_clr:
        ld      a, (gp_mask)
        cpl
        and     d
gp_x1_out:
        out     (c), a
        ld      a, (gp_color)           ; next colour bit
        srl     a
        ld      (gp_color), a
        ld      a, (gp_j)
        add     a, 8
        ld      (gp_j), a
        pop     bc
        djnz    gp_x1_plane
        xor     a                       ; carry clear
        ret
        ENDIF
        ENDIF
gp_bad:
        scf
        ret
        IF      DEFINED NUCLEUS
gp_color equ     0e478h
        ELSE
gp_color:       db      0
        ENDIF
        IF      DEFINED NUCLEUS
gp_mask equ     0e479h
        ELSE
gp_mask:        db      0
        ENDIF
        IF      DEFINED NUCLEUS
gp_row equ     0e47ah
        ELSE
gp_row:         db      0
        ENDIF
        IF      DEFINED NUCLEUS
gp_j equ     0e47bh
        ELSE
gp_j:           db      0
        ENDIF
        IF      DEFINED NUCLEUS
gp_cell equ     0e47ch
        ELSE
gp_cell:        dw      0
        ENDIF

        IF      DEFINED TARGET_PC88
; PC-8801 bank-window stubs, copied to GVTRAMP (low RAM)
; before use, like kanji_pc88.inc's gv_code: position
; independent, register state only, no stack use while a
; plane is selected (the stack itself is inside the
; window; the return address is read back from main RAM
; after the 05fh restore).
pc88_gclr:
        xor     a
        out     (05ch), a               ; plane B
        ld      hl, 0c000h
        ld      de, 0c001h
        ld      bc, 03fffh
        ld      (hl), a
        ldir
        xor     a
        out     (05dh), a               ; plane R
        ld      hl, 0c000h
        ld      de, 0c001h
        ld      bc, 03fffh
        ld      (hl), a
        ldir
        xor     a
        out     (05eh), a               ; plane G
        ld      hl, 0c000h
        ld      de, 0c001h
        ld      bc, 03fffh
        ld      (hl), a
        ldir
        xor     a
        out     (05fh), a               ; back to main RAM
        ret
pc88_gclr_end:
; pc88_gpt: HL = byte offset, B = pixel mask, A = colour.
pc88_gpt:
        ld      d, a                    ; colour
        ld      a, h
        add     a, 0c0h
        ld      h, a                    ; window address
        xor     a
        out     (05ch), a               ; plane B
        ld      a, d
        and     001h
        jr      z, gpt_b_clr
        ld      a, (hl)
        or      b
        ld      (hl), a
        jr      gpt_r
gpt_b_clr:
        ld      a, b
        cpl
        and     (hl)
        ld      (hl), a
gpt_r:
        xor     a
        out     (05dh), a               ; plane R
        ld      a, d
        and     002h
        jr      z, gpt_r_clr
        ld      a, (hl)
        or      b
        ld      (hl), a
        jr      gpt_g
gpt_r_clr:
        ld      a, b
        cpl
        and     (hl)
        ld      (hl), a
gpt_g:
        xor     a
        out     (05eh), a               ; plane G
        ld      a, d
        and     004h
        jr      z, gpt_g_clr
        ld      a, (hl)
        or      b
        ld      (hl), a
        jr      gpt_done
gpt_g_clr:
        ld      a, b
        cpl
        and     (hl)
        ld      (hl), a
gpt_done:
        xor     a
        out     (05fh), a               ; back to main RAM
        ld      a, d                    ; A = colour
        ret
pc88_gpt_end:
        ENDIF

; ---------------------------------------------------------------
; PSG / PCG layers (roadmap 250, spec 14). The PSG layer
; owns sound-chip access: raw register write, tone start
; and mute. The PCG layer owns programmable-character
; pattern definition and its geometry. Neither layer
; calls the other, and neither touches display state
; at all. Only the X1 carries both devices
; in the current machine set (CAPSUM: X1 PSG/PCG yes;
; PC-8801 unknown, MZ-80B/MZ-80K no PSG); the other
; builds answer the defined failure for the operations
; and a zero geometry from PCG_INFO. The MZ-80K form
; lives in its IPL ROM (ipl_mz80k.z80): its PCG-8000 is
; present but pattern definition and activation are
; owned by the body kanji layer's staging allocator, so
; the ROM form reports PCG_INFO present-without-DEF and
; PCG_DEF is the defined failure there.
; ---------------------------------------------------------------

; psg_reg: SYS_PSG_REG. A = register 0-13, E = value.
; -> A kept, carry clear; bad register / no PSG: carry
; set, A kept. BC/DE/HL preserved.
psg_reg:
        IF      DEFINED TARGET_X1
        cp      14
        jr      nc, psg_bad
        push    af
        call    psg_w                   ; a = reg, e = value
        pop     af
        or      a                       ; carry clear
        ret
psg_bad:
        scf
        ret
        ELSE
        scf                             ; no PSG on this machine
        ret
        ENDIF

; psg_tone: SYS_PSG_TONE. A = channel 0-2, HL = period
; (12 bit), E = volume 0-15 (+16 = envelope). Writes the
; period pair and volume, then enables tone and disables
; noise for the channel in the mixer, keeping the other
; channels' mixer bits (register 7 is read back first).
; -> A kept, carry clear; bad argument / no PSG: carry
; set, A kept. BC/DE/HL preserved. Not reentrant.
psg_tone:
        IF      DEFINED TARGET_X1
        cp      3
        jr      nc, psg_bad
        push    af
        ld      a, e
        cp      32
        jr      nc, pt_bad1
        ld      a, h
        cp      16
        jr      nc, pt_bad1             ; period must be 12 bit
        pop     af
        ld      (pt_ch), a
        push    af
        push    bc
        push    de
        push    hl
        add     a, a                    ; 2*ch
        ld      e, l
        call    psg_w                   ; period low
        ld      a, h
        and     00fh
        ld      e, a
        ld      a, (pt_ch)
        add     a, a
        inc     a                       ; 2*ch+1
        call    psg_w                   ; period high
        pop     hl
        pop     de                      ; e = volume
        push    de
        push    hl
        ld      a, (pt_ch)
        add     a, 8                    ; volume register
        call    psg_w
        ; mixer: read reg 7, clear tone bit ch, set noise
        ; bit ch+3, keep the rest
        ld      a, 7
        ld      bc, PSG_LATCH
        out     (c), a
        ld      bc, PSG_DATA
        in      a, (c)
        ld      e, a
        ld      a, (pt_ch)
        call    pt_bit                  ; a = 1 << ch
        ld      d, a                    ; keep for noise bit
        cpl
        and     e                       ; tone enable (active low)
        ld      e, a
        ld      a, d
        add     a, a
        add     a, a
        add     a, a                    ; noise bit ch+3
        or      e                       ; noise disable
        ld      e, a
        ld      a, 7
        call    psg_w
        pop     hl
        pop     de
        pop     bc
        pop     af
        or      a                       ; carry clear
        ret
pt_bad1:
        pop     af
        scf
        ret
; pt_bit: a = channel -> a = 1 << channel. Destroys b.
pt_bit:
        ld      b, a
        ld      a, 1
        inc     b
pt_bit_l:
        dec     b
        ret     z
        add     a, a
        jr      pt_bit_l
        IF      DEFINED NUCLEUS
pt_ch equ     0e478h          ; GRF_POINT scratch cell
                                        ; (gp_color): the tone
                                        ; path and the point
                                        ; path never interleave;
                                        ; 0E47Eh is scr_h now
        ELSE
pt_ch:          db      0
        ENDIF
        ELSE
        scf
        ret
        ENDIF

; psg_mute: SYS_PSG_MUTE. Channel volumes 8/9/10 to 0.
; -> A = 0, carry clear; no PSG: carry set, A kept.
; BC/DE/HL preserved.
psg_mute:
        IF      DEFINED TARGET_X1
        push    de
        ld      e, 0
        ld      a, 8
        call    psg_w                   ; psg_w returns A = E,
        ld      a, 9                    ; so name each volume
        call    psg_w                   ; register explicitly
        ld      a, 10
        call    psg_w
        pop     de
        xor     a                       ; A = 0, carry clear
        ret
        ELSE
        scf
        ret
        ENDIF

; pcg_info: SYS_PCG_INFO. -> A = flags (bit0 present,
; bit1 PCG_DEF available), B = max code, C = pattern
; height, D = colour planes, E = 0, carry clear.
; HL preserved.
pcg_info:
        IF      DEFINED TARGET_X1
        ld      bc, 255 * 256 + 8
        ld      de, 3 * 256
        ld      a, 003h                 ; present, DEF path
        or      a
        ret
        ELSE
        ld      bc, 0
        ld      de, 0
        xor     a
        ret
        ENDIF

; pcg_def: SYS_PCG_DEF. A = code, HL = 8 pattern bytes.
; X1: the writer itself is entry 0 of the .SYSOVL
; overlay (src/sysovl.z80, seat 0xEFA0 mutually
; evicting with .DBGOVL / .FSMVEN): the nucleus seat
; had 2 bytes free and the writer is about 450 bytes,
; so the nucleus keeps only the shared trampoline
; below. Overlay absent from both drives = carry
; set, the defined failure consumers already fall
; back on. A/BC/DE/HL/IX preserved.
pcg_def:
        IF      DEFINED TARGET_X1
        push    bc                      ; caller BC (contract)
        push    hl                      ; caller HL (contract)
        ld      c, 0                    ; .SYSOVL entry 0
        jp      ge_jp
        ELSE
        scf
        ret
        ENDIF

; ovl_tramp: demand-load a 0xEFA0-seat overlay
; (.SYSOVL display layer, .SEROVL serial/beep) through
; fsm_ensure_seat (current drive, then FD; the DBGOVL
; pattern) and call its entry with C = entry index
; and the caller's registers intact. Carry set (A
; kept) when the overlay is absent from both drives.
        IF      DEFINED TARGET_X1
; Entry: C = entry index (bits 0-5) plus flags:
; bit 7 = A = 0 on overlay-absent failure (SIN/SPOLL;
; otherwise A is kept, the .SYSOVL contract), bit 6 =
; HL = A on success (SIN's byte mirror; otherwise the
; caller's HL is restored). HL = overlay name (10B,
; its first 4 bytes are the seat magic), caller BC
; then caller HL pushed by the stub (the index rides
; in C and the name in HL, so neither caller register
; can). The overlay is called, not jumped to, so the
; caller's BC/DE/HL are restored on the way back
; whatever the overlay body does to them; A and the
; carry are the body's result.
ovl_tramp:
        push    de
        push    af
        push    ix
        push    bc                      ; entry index in C
        ld      a, c
        ld      (ovl_flags), a          ; flags survive the
                                        ; caller-BC restore
        ld      b, h
        ld      c, l                    ; magic = name[0..3]
        call    fsm_ensure_seat
        pop     bc                      ; entry index + flags
        pop     ix
        jr      c, ovl_fail
        ld      a, c
        and     03fh                    ; seat entry index
        ld      c, a
        pop     af
        call    FSMVEN_SEAT + 8
        pop     de
        pop     hl
        pop     bc                      ; caller BC
        push    af
        ld      a, (ovl_flags)
        bit     6, a
        pop     af
        ret     z
        ld      l, a                    ; SIN: HL = byte
        ld      h, 0
        or      a                       ; carry clear
        ret
ovl_fail:
        pop     af
        pop     de
        pop     hl
        pop     bc                      ; caller BC
        push    af
        ld      a, (ovl_flags)
        bit     7, a
        pop     af
        jr      z, ovl_keepa
        xor     a                       ; SIN/SPOLL: A = 0
ovl_keepa:
        scf
        ret
        IF      DEFINED NUCLEUS
ovl_flags       equ     0e2e7h         ; GTLEDIT seat tail hole
                                        ; (was ser_ready, freed
                                        ; by the .SEROVL move)
        ELSE
ovl_flags:
        db      0
        ENDIF
sysovl_name:
        db      ".SYSOVL   "
        ENDIF
        ENDIF


; ---------------------------------------------------------------
; FSMOD trampoline (spec 3.7.3, X1 only): the generic FS
; module frame. Every non-resident file format (FS2
; today; foreign formats next) is a TOSD module file
; dispatched through a registry table. The registry,
; probe scan, dispatch, module ensure and compat veneers
; live in the FSMVEN overlay (src/fsmven.z80, DBGOVL seat
; 0EFA0h, mutually evicting with DBGOVL), because the
; nucleus has no room for them; the nucleus keeps only
; these trampolines, the raw module loader, and the
; resident FS0/legacy layer (fs_core.inc), which is the
; bootstrap fallback every module load stands on (loading
; a module itself needs a file layer). Adding a format is
; one registry row in FSMVEN (plus its formatter row when
; separate) and the module file: no nucleus code.
; Module header (8 bytes, then the JP table): "FSMD",
; ABI version 1, format ID, capability flags, entry
; count. Entries: 0 probe, 1 find, 2 alloc, 3 commit,
; 4 delete, 5 mkdir, 6 rmdir, 7 path, 8 link, 9 format,
; 10 compat find, 11 compat write, 12 compat load.
; Arguments/results ride the parameter block FSMPB
; (0E9C0h, 64B; FS2PB is its old name). Main and
; formatter modules share the driver-area seat 0D000h
; (3968 usable; top 128B is stack room under STACKTOP
; 0E000h; EPOOL eviction). Loading an overlay/module
; clobbers DIRBUF/IDXBUF/FSMSCR and the fs layer state;
; NAMEBUF and cur_drv are restored.
; ---------------------------------------------------------------
        IF      DEFINED TARGET_X1
fsm_stub19:
        ld      b, 1
        jr      fsm_dispatch
fsm_stub20:
        ld      b, 2
        jr      fsm_dispatch
fsm_stub21:
        ld      b, 3
        jr      fsm_dispatch
fsm_stub22:
        ld      b, 4
        jr      fsm_dispatch
fsm_stub23:
        ld      b, 5
        jr      fsm_dispatch
fsm_stub24:
        ld      b, 6
        jr      fsm_dispatch
fsm_stub25:
        ld      b, 7
        jr      fsm_dispatch
fsm_stub26:
        ld      b, 8
        jr      fsm_dispatch
fsm_stub27:
        ld      b, 9
        jr      fsm_dispatch
fsm_stub28:
        ld      b, 13
        jr      fsm_dispatch
fsm_stub29:
        ld      b, 14
        jr      fsm_dispatch
fsm_stub30:
        ld      b, 15
        ; fall into fsm_dispatch
; fsm_dispatch: b = FSMOD entry index (1-9 services).
fsm_dispatch:
        ld      c, FSM_V_DISPATCH
        jr      fsm_tramp
; fsm_probe: a = gate (0 descriptor, 1 foreign). While a
; module load is in progress the probe is skipped (the
; loader stands on the resident layer; recursion guard):
; no claim, A = 0.
fsm_probe:
        ld      (fsm_gate), a   ; gate via cell: the
        ld      a, (fsm_loading)
        or      a
        jr      z, fsm_pr_go
        xor     a
        scf
        ret
fsm_pr_go:
                                ; trampoline's stack
                                ; switch clobbers A
        ld      c, FSM_V_PROBE
        jr      fsm_tramp
fsm_compat_find_entry:
        ld      c, FSM_V_CPFIND
        jr      fsm_tramp
fsm_compat_load_entry:
        ld      c, FSM_V_CPLOAD
        jr      fsm_tramp
fsm_compat_fw:
        ld      c, FSM_V_CPFW
        jr      fsm_tramp
fsm_compat_commit:
        ld      c, FSM_V_CPCOMMIT
        jr      fsm_tramp
; fsm_ensure_default: boot-time preload of the
; default format's main module (frontload.inc).
; Foreign formats are stashed on demand through
; the stash-only FORMAT form (PB+44 explicit ID,
; PB+45 <> 0; fsmven fsm_stash_rows), not at boot:
; loading every module at boot costs ~5,000 frames
; to the prompt in the emulator.
fsm_ensure_default:
        ld      c, FSM_V_DEFAULT
        ; fall through
; fsm_tramp: ensure the FSMVEN overlay resident, then
; jump to its entry with HL = core table, C = veneer
; entry index, A/B as the caller set them.
fsm_tramp:
        push    bc
        push    af
        call    fsm_ensure_veneer
        jr      c, fsm_tr_fail   ; pop af would restore the
                                ; caller's flags, not the
                                ; ensure result: test first
        pop     af
        pop     bc
        ld      a, (fsm_stackflag)
        or      a
        ld      hl, fsm_core_tbl
        jp      nz, FSMVEN_SEAT + 8     ; nested: already
                                        ; on scratch stack
        ; Module loads / seat copies end at 0df80h,
        ; inside the caller stack (0e000h down): run
        ; the veneer (and the module it jumps to) on
        ; a scratch stack at the top of memory
        ; (0fff0h down, past the veneer seat) so
        ; deep call chains survive and a compat load
        ; into low memory cannot overwrite the stack
        ; or the saved caller-stack top (0fe00h).
        ld      a, 1
        ld      (fsm_stackflag), a
        ld      (fsm_save_sp), sp
        push    bc
        push    af
        push    hl
        ld      hl, 0df80h               ; caller stack top
        ld      de, 0fe00h               ; above the module
        ld      bc, 128                 ; seat: seat copies
                                        ; overwrite it
        ldir
        pop     hl
        pop     af
        pop     bc
        ld      sp, 0fff0h
        call    FSMVEN_SEAT + 8
        push    af                      ; veneer/module return
        push    hl                      ; values (compat find
        push    de                      ; hl, alloc hl/de)
        push    bc                      ; survive the stack
        ld      hl, 0fe00h              ; restore copy below
        ld      de, 0df80h
        ld      bc, 128
        ldir
        pop     bc
        pop     de
        pop     hl
        pop     af
        ld      sp, (fsm_save_sp)
        push    af
        xor     a
        ld      (fsm_stackflag), a
        pop     af
        ret
fsm_tr_fail:
        pop     af
        pop     bc
        scf
        ret
        IF      DEFINED NUCLEUS
fsm_stackflag   equ     0e10fh         ; 232 shrink hole cells
fsm_save_sp     equ     0e4fch         ; (SIGADDR tail / ENVST
                                        ; tail; scratch, written
                                        ; before read)
        ELSE
fsm_stackflag:
        db      0
fsm_save_sp:
        dw      0
        ENDIF
fsm_ensure_veneer:
        ld      hl, fsmven_name
        ld      bc, fsmven_magic
        call    fsm_ensure_seat
        ret     nc
        ; Seat evicted and this disk cannot supply
        ; .FSMVEN (FS2 old directory is empty):
        ; restore the veneer's EMM stash (page 51 of
        ; the FSMD reservation, written at every
        ; veneer entry). Without EMM the copy reads
        ; garbage and the magic check fails honestly.
        ld      bc, 00d00h
        xor     a
        out     (c), a                  ; L
        inc     c
        ld      a, 030h
        out     (c), a                  ; M: page 51
        inc     c
        ld      a, 3
        out     (c), a                  ; H
        inc     c                       ; data port
        ld      hl, FSMVEN_SEAT
        ld      de, 1792
fv_rs_lp:
        in      a, (c)
        ld      (hl), a
        inc     hl
        dec     de
        ld      a, d
        or      e
        jr      nz, fv_rs_lp
        jp      fsm_magic_ok
fsmven_name:
        db      ".FSMVEN   "
fsmven_magic:
        db      "FSMV"
; Core table handed to the veneer (fsmdef.inc offsets):
; nucleus routines, then nucleus cell addresses.
fsm_core_tbl:
        dw      fs_begin2, magic4, fsm_ensure_raw
        dw      fs_mode, fs_drv, fs_nblk, fs_dstart, fs_cap
        dw      fsm_cur, fsm_pend, fsm_gate, dirblk
        dw      fw_op, fw_load, fw_len, fw_sec, fw_addr
        dw      fw_start, fr_ovr, fr_start

; fsm_ensure_seat: hl = TOSD name (10B), bc = magic
; (4B). Ensure the 0xEFA0 overlay seat (1792 bytes for
; .FSMVEN since 2026-12-23, the span is 4192;
; .FSMVEN / .DBGOVL / .SYSOVL mutually evicting)
; holds it; the three seat loaders share this form.
fsm_ensure_seat:
        ld      de, FSMVEN_SEAT
        ld      ix, 1792
        ; fall into fsm_ensure_raw

; fsm_ensure_raw: hl = TOSD name (10B), de = seat,
; bc = magic (4B), ix = seat capacity. Load unless the
; seat already holds it (the DBGOVL and FSMVEN loaders
; share this raw form; FSMOD rows go through the
; veneer's ensure). The entry's size/load address are
; checked before reading, so a wrong or oversize file
; cannot wrap past the seat. Tries the current drive,
; then FD. Carry = absent/broken.
fsm_ensure_raw:
        ld      (fsm_ld_name), hl
        ld      (fsm_ld_seat), de
        ld      (fsm_ld_magic), bc
        ld      (fsm_ld_cap), ix
fsm_ensure_cells:
        call    fsm_magic_ok
        ret     nc
        ld      hl, NAMEBUF
        ld      de, fsm_save_name
        call    fsm_copy10
        ld      a, (cur_drv)
        ld      l, a
        ld      h, 1                    ; fsm_loading = 1
        ld      (fsm_save_drv), hl      ; +62 drv, +63 loading
        ld      hl, (fsm_ld_name)
        ld      de, NAMEBUF
        call    fsm_copy10
        ld      hl, (fr_ovr)            ; module load must
        ld      (fsm_save_ovr), hl      ; not consume the
        ld      hl, 0                   ; caller's load
        ld      (fr_ovr), hl            ; override
        ; The resident-layer load below runs fs_begin
        ; with the probe skipped, which rewrites
        ; fs_mode (read-only): save it so the next
        ; dispatch still selects the mounted format
        ; (the default row is FS2, so a mounted FS1 /
        ; foreign volume would otherwise be lost
        ; after the first overlay dispatch).
        ld      a, (fs_mode)            ; fsm_cur is not
        push    af                      ; written by the load
        call    fsm_try_load
        jr      nc, fsm_ld_restore
        ld      a, (cur_drv)
        or      a
        jr      z, fsm_ld_fail
        xor     a
        ld      (cur_drv), a
        call    fsm_try_load
        jr      nc, fsm_ld_restore
fsm_ld_fail:
        scf
fsm_ld_restore:
        push    af                      ; result (carry only)
        ld      hl, (fsm_save_ovr)
        ld      (fr_ovr), hl
        ld      hl, fsm_save_name
        ld      de, NAMEBUF
        call    fsm_copy10
        ld      a, (fsm_save_drv)
        ld      (cur_drv), a
        xor     a
        ld      (fsm_loading), a
        pop     af                      ; result carry
        pop     hl                      ; h = saved fs_mode
        ld      a, h                    ; ld keeps carry
        ld      (fs_mode), a
        ret
; fsm_copy10: copy the 10-byte NAMEBUF-form name hl -> de.
fsm_copy10:
        ld      bc, 10
        ldir
        ret
; fsm_try_load: one load attempt from (cur_drv), with the
; entry size/load-address pre-check.  When the resident
; directory cannot supply the file (an FS2 root:
; .EPOOL / .DBGOVL / .FSMVEN live there on tools.d88),
; the compat find/load pair supplies the same synthetic
; entry and load through the mounted module, so the
; pre-check below is shared by both forms.  The loader
; routine address rides the stack across the pre-check.
fsm_try_load:
        call    fs_begin                ; probe is skipped
        ret     c                       ; while fsm_loading,
                                        ; so this stands on
                                        ; the resident layer
                                        ; and restores the
                                        ; old directory view
                                        ; (fs_nblk) that a
                                        ; module claim set
                                        ; to 1: find_entry
                                        ; below needs it
        call    find_entry
        jr      c, fsm_tl_compat
        ld      de, fr_load_byname
        jr      fsm_tl_push
fsm_tl_compat:
        ; FSMOD/FSMVEN files themselves (magic "FSMD" /
        ; "FSMV") must not take this path: compat
        ; dispatch needs the veneer and module resident,
        ; so loading either through compat would recurse.
        ; Their ensures fall back to the EMM stash
        ; instead (fsmven ensure_row / page 51).  The
        ; same applies to every overlay whose seat is
        ; the veneer seat itself (0xEFA0: .DBGOVL,
        ; .SYSOVL): compat dispatch executes in the
        ; veneer there, so loading over it would
        ; overwrite the executing code.  Seat overlays
        ; load through the resident directory only and
        ; fail defined on a volume it cannot read
        ; (FS2 root).
        ld      hl, (fsm_ld_magic)
        ld      a, (hl)
        cp      'F'
        scf
        ret     z
        ld      a, (fsm_ld_seat + 1)
        cp      0efh
        scf
        ret     z
        call    fsm_compat_find_entry   ; hl = synthetic entry
        ret     c
        ld      de, fsm_compat_load_entry
fsm_tl_push:
        push    de                      ; loader routine (hl = entry)
        ld      de, 12
        add     hl, de                  ; hl = entry + 12 (size)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = size
        inc     hl                      ; hl = entry + 14 (load)
        push    hl
        ld      hl, (fsm_ld_cap)
        or      a
        sbc     hl, de                  ; carry if size > cap
        pop     hl
        jr      c, fsm_tl_badpop
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = recorded load
        ld      hl, (fsm_ld_seat)
        or      a
        sbc     hl, de
        jr      nz, fsm_tl_badpop       ; wrong load address
        pop     hl                      ; loader routine
        ld      de, fsm_tl_after
        push    de
        jp      (hl)                    ; NAMEBUF still set
fsm_tl_after:
        ret     c
        jr      fsm_magic_ok
fsm_tl_badpop:
        pop     hl                      ; discard loader routine
fsm_ld_bad:
        scf
        ret
fsm_magic_ok:
        ld      hl, (fsm_ld_seat)
        ld      de, (fsm_ld_magic)
        jp      magic4                  ; fs_core.inc

fsm_loading     equ     FSMPB + 63      ; 1 while loading a module
fsm_save_drv    equ     FSMPB + 62
        IF      DEFINED NUCLEUS
fsm_save_ovr    equ     0e4feh         ; ENVST tail hole (232)
        ELSE
fsm_save_ovr:
        dw      0
        ENDIF
fsm_ld_name     equ     FSMSCR + 16     ; loader cells in the scan
fsm_ld_seat     equ     FSMSCR + 18     ; scratch (destroyed by any
fsm_ld_magic    equ     FSMSCR + 20     ; module call, like RHIOBUF)
fsm_ld_cap      equ     FSMSCR + 22
fsm_save_name   equ     FSMSCR + 24
        ENDIF


; ---------------------------------------------------------------
; svc_env: PATH/LIBPATH/cwd state (entry 31, RST 5Fh,
; spec 3.7.4).  Header block ENVST (work page past
; SEQBUF): +0 "EV", +2 version (ENV_VER), +3 flags,
; +4 cwd drive 0 LE32 (0 = root), +8 cwd drive 1 LE32.
; The PATH/LIBPATH strings live in the ENV_PATH_CELL /
; ENV_LIB_CELL cells (common.inc: ENVEXT PATH 80B /
; LIBPATH 48B / self-path 128B since ENV v4,
; 2026-12-24; the version-1 in-header 32-byte cells,
; 31 chars, on PC-8801, which has no self-path cell).
; Lazily
; initialised on first use (magic + version check; a
; stale version re-defaults), so no boot code and a
; reset simply re-defaults.
;   A = 0: HL = PATH string.  A = 1: set PATH from HL
;     text (truncated to ENV_CAP chars).
;   A = 2/3: same for LIBPATH.
;   A = 4: B = drive (0/1) -> HL = cwd LE32 cell.
;   A = 5: B = drive, HL = LE32 source (0 = root).
;   A = 6: reset to defaults (cwd root both drives).
;   A = 7: HL = self-path string, B = generation;
;     carry set when empty (no loader set it, or it
;     was cleared: the caller falls back to a
;     fixed-name search).  A = 8: set self-path from
;     HL text (truncated to 127 chars), generation++.
;     A = 9: clear self-path, generation++.
;     The loader that resolved the program file sets
;     it before exec (PATHRUN -x); a returning-exec
;     caller that survives the child saves/restores
;     it around the child, and the shell prompt
;     clears it, so a stale value is never read as
;     current: empty is the defined no-path state.
; Carry set = bad function/drive (and A=7 empty).
; Register contract: the get paths (0/2/4) preserve
; BC/DE and return HL (7 returns B = generation);
; the set paths (1/3/5/8/9) and reset (6, returns
; HL = PATH string) destroy A/BC/DE/HL.
; ---------------------------------------------------------------
        IF      NOT DEFINED TARGET_MZ80K
svc_env:
        push    bc
        push    de
        push    hl
        push    af
        ld      hl, (ENVST)
        ld      de, 'E' + 'V' * 256
        or      a
        sbc     hl, de
        jr      nz, env_init
        ld      a, (ENVST + 2)
        cp      ENV_VER
        jr      z, env_ready
env_init:
        ld      hl, ENVST
        ld      b, ENV_CLR
        xor     a
env_clr:
        ld      (hl), a
        inc     hl
        djnz    env_clr
        ld      hl, ENVST
        ld      (hl), 'E'
        inc     hl
        ld      (hl), 'V'
        inc     hl
        ld      (hl), ENV_VER
        ld      hl, env_def_path
        ld      de, ENV_PATH_CELL
        ld      bc, 18          ; 17 chars + NUL; 19 here
        ldir                    ; hl now at env_def_lib
                                ; (the old 19 ate the 'F'
                                ; of the LIBPATH default)
        ld      de, ENV_LIB_CELL
        IF      DEFINED TARGET_PC88
        ld      bc, 18          ; 31-char cell, no consumer:
                                ; old default kept (3.7.6)
        ELSE
        ld      bc, 40          ; 39 chars + NUL
        ENDIF
        ldir
        IF      NOT DEFINED TARGET_PC88
        xor     a
        ld      (ENV_SELF_CELL), a ; self-path empty
        ENDIF
env_ready:
        pop     af
        pop     hl
        pop     de
        pop     bc
        cp      10
        jr      nc, env_bad
        or      a
        jr      z, env_get_path
        dec     a
        jr      z, env_set_path
        dec     a
        jr      z, env_get_lib
        dec     a
        jr      z, env_set_lib
        dec     a
        jr      z, env_get_cwd
        dec     a
        jr      z, env_set_cwd
        dec     a
        jr      z, env_reset
        dec     a
        jr      z, env_get_self
        dec     a
        jr      z, env_set_self
        ; 9: clear self-path
        IF      DEFINED TARGET_PC88
        jr      env_bad
        ELSE
        xor     a
        ld      (ENV_SELF_CELL), a
        jr      env_self_gen
        ENDIF
env_reset:
        ; 6: reset defaults (force re-init next call by
        ; clearing the magic, then fall into a fresh call)
        xor     a
        ld      (ENVST), a
        jr      svc_env                 ; A = 0: get PATH
env_get_self:
        IF      DEFINED TARGET_PC88
        jr      env_bad
        ELSE
        ld      a, (ENV_SELF_CELL)
        or      a
        jr      z, env_bad             ; empty: fallback
        ld      a, (ENVST + 3)
        ld      b, a                   ; generation
        ld      hl, ENV_SELF_CELL
        or      a
        ret
        ENDIF
env_set_self:
        IF      DEFINED TARGET_PC88
        jr      env_bad
        ELSE
        ld      de, ENV_SELF_CELL
        ld      b, ENV_SELF_CAP
        call    env_set_str
env_self_gen:                          ; generation++ (skip 0)
        ld      hl, ENVST + 3
        inc     (hl)
        jr      nz, env_sg_ok
        inc     (hl)
env_sg_ok:
        or      a
        ret
        ENDIF
env_bad:
        scf
        ret
env_get_lib:
        ld      hl, ENV_LIB_CELL
        jr      env_get_ret
env_get_path:
        ld      hl, ENV_PATH_CELL
env_get_ret:
        or      a
        ret
env_set_path:
        ld      de, ENV_PATH_CELL
        ld      b, ENV_CAP
        jr      env_set_str
env_set_lib:
        ld      de, ENV_LIB_CELL
        ld      b, ENV_LIB_CAP
env_set_str:                            ; hl = text, de = cell, b = cap
env_ss_lp:
        ld      a, (hl)
        ld      (de), a
        or      a
        ret     z
        inc     hl
        inc     de
        djnz    env_ss_lp
        xor     a
        ld      (de), a
        ret
env_cwd_cell:                           ; b = drive -> hl = cell
        ld      a, b
        IF      DEFINED TARGET_PC88
        cp      2                       ; v1 header: PATH cell
                                        ; at +12, no drive 2
        ELSE
        cp      3
        ENDIF
        jr      nc, env_bad
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, ENVST + 4
        add     hl, de
        ret
env_get_cwd:
        push    de
        call    env_cwd_cell
        pop     de
        ret     c
        or      a
        ret
env_set_cwd:                            ; hl = LE32 src or 0
        push    bc
        push    de
        push    hl
        call    env_cwd_cell            ; hl = cell (de used)
        pop     de                      ; de = source
        jr      c, env_sc_bad
        ld      a, d
        or      e
        jr      z, env_cwd_root
        ld      b, 4                    ; LE32 copy (roadmap
env_sc_lp:                              ; 194: looped to free
        ld      a, (de)                 ; nucleus bytes; bc is
        ld      (hl), a                 ; saved by the caller
        inc     de                      ; frame above)
        inc     hl
        djnz    env_sc_lp
        or      a
        pop     de
        pop     bc
        ret
env_sc_bad:
        pop     de
        pop     bc
        scf
        ret
env_cwd_root:
        xor     a
        ld      b, 4
env_cr_lp:
        ld      (hl), a
        inc     hl
        djnz    env_cr_lp
        pop     de
        pop     bc
        ret
env_def_path:
        db      "FD0:/BIN;RD0:/BIN", 0
env_def_lib:
        IF      DEFINED TARGET_PC88
        db      "FD0:/LIB;RD0:/LIB", 0
        ELSE
        db      "FD0:/SHARE;FD0:/LIB;RD0:/SHARE;RD0:/LIB", 0
        ENDIF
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
