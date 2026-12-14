; ---------------------------------------------------------------
; scdrvswap.inc - the common swap orchestrator and
; trampoline for the Scheme front-end driver (roadmap
; 158).  Assembled twice by the host glue:
;   - as the orchestrator image at capstk (0xD000):
;     scdrvstub.z80 (SCI).  Entry +0 = phase 1 (front
;     end -> host), +3 = phase 2 (host -> front end).
;   - as the trampoline at TRAMP_BASE (0xEC00) with
;     SCDRV_TRAMP defined: scdrvtramp.z80.
;
; The orchestrator image is embedded in the driver
; overlay file and also stored in the EMM swap area at
; session entry.  Phase 1 runs from the copy the
; vec-op service plants in capstk; while the VECTAB
; operation runs, capstk may be borrowed by the
; compiler's for-capture or by the overlay swap stub,
; so the operation returns to the trampoline, which
; reloads the orchestrator from EMM and enters phase 2.
;
; Host glue provides: load_ovl, name_ovl, saved_sp,
; RANGETAB, VECTAB (base/overlay addresses) and the
; host_ovl_name / drv_ovl_name strings (10 bytes each)
; after the include.
; ---------------------------------------------------------------

        include "scdrvdef.inc"

IF DEFINED SCDRV_TRAMP
; ---- trampoline (org TRAMP_BASE, 45 bytes of code) ----
; Entered by RET from the VECTAB operation with HL =
; result, carry = failure.  Saves both, reloads the
; orchestrator image from EMM into capstk and enters
; phase 2.  The variables at TR_VARS survive because
; nothing else owns 0xEC00..0xEC3F (debug stub stack
; ends at 0xEBFF, pool tables start at 0xEC40).
tramp:
        ld      (TR_RES), hl
        ld      a, 0
        adc     a, a                    ; A = carry
        ld      (TR_CARRY), a
        ld      bc, EMM_PORT_L
        ld      a, EMM_STUB_LO & 0ffh
        out     (c), a
        inc     c
        ld      a, EMM_STUB_LO >> 8
        out     (c), a
        inc     c
        ld      a, EMM_STUB_HI
        out     (c), a
        inc     c                       ; BC = data port
        ld      hl, capstk
        ld      de, 512
tr_lp:
        in      a, (c)
        ld      (hl), a
        inc     hl
        dec     de
        ld      a, d
        or      e
        jr      nz, tr_lp
        jp      capstk + 3              ; phase 2
ELSE
; ---- orchestrator (org capstk) ----
        jp      sw_phase1
        jp      sw_phase2

; sw_xfer: HL = memory, DE = EMM low 16 bits,
; A = EMM high byte, BC = size (multiple of 8, > 0),
; (sw_xdir) = 0 memory->EMM, 1 EMM->memory.
; Clobbers AF, BC, DE, HL.
sw_xfer:
        ld      (sw_mem), hl
        push    bc
        push    de
        push    af
        ld      bc, EMM_PORT_L
        pop     af
        push    af
        ld      a, e
        out     (c), a                  ; address low
        inc     c
        ld      a, d
        out     (c), a                  ; address mid
        inc     c
        pop     af
        out     (c), a                  ; address high
        inc     c                       ; BC = data port
        pop     de                      ; (discard EMM low)
        pop     de                      ; DE = size
        srl     d
        rr      e
        srl     d
        rr      e
        srl     d
        rr      e                       ; DE = size / 8
        ld      hl, (sw_mem)
        ld      a, (sw_xdir)
        or      a
        jr      nz, sw_rd
sw_wr:
        ld      a, (hl)
        out     (c), a
        inc     hl
        ld      a, (hl)
        out     (c), a
        inc     hl
        ld      a, (hl)
        out     (c), a
        inc     hl
        ld      a, (hl)
        out     (c), a
        inc     hl
        ld      a, (hl)
        out     (c), a
        inc     hl
        ld      a, (hl)
        out     (c), a
        inc     hl
        ld      a, (hl)
        out     (c), a
        inc     hl
        ld      a, (hl)
        out     (c), a
        inc     hl
        dec     de
        ld      a, d
        or      e
        jr      nz, sw_wr
        ret
sw_rd:
        in      a, (c)
        ld      (hl), a
        inc     hl
        in      a, (c)
        ld      (hl), a
        inc     hl
        in      a, (c)
        ld      (hl), a
        inc     hl
        in      a, (c)
        ld      (hl), a
        inc     hl
        in      a, (c)
        ld      (hl), a
        inc     hl
        in      a, (c)
        ld      (hl), a
        inc     hl
        in      a, (c)
        ld      (hl), a
        inc     hl
        in      a, (c)
        ld      (hl), a
        inc     hl
        dec     de
        ld      a, d
        or      e
        jr      nz, sw_rd
        ret

; Transfer shorthands.  Each loads the parameters and
; falls into sw_xfer.
sw_part_out:                            ; partition -> EMM
        ld      hl, PART_BASE
        ld      de, EMM_PART_LO
        ld      a, EMM_PART_HI
        ld      bc, PART_SIZE
        jp      sw_xfer
sw_part_in:                             ; EMM -> partition
        ld      hl, PART_BASE
        ld      de, EMM_PART_LO
        ld      a, EMM_PART_HI
        ld      bc, PART_SIZE
        jp      sw_xfer
sw_scm_out:                             ; SCMCORE zone -> EMM
        ld      hl, SCM_ZONE
        ld      de, EMM_SCM_LO
        ld      a, EMM_SCM_HI
        ld      bc, SCM_ZONE_SIZE
        jp      sw_xfer
sw_scm_in:                              ; EMM -> SCMCORE zone
        ld      hl, SCM_ZONE
        ld      de, EMM_SCM_LO
        ld      a, EMM_SCM_HI
        ld      bc, SCM_ZONE_SIZE
        jp      sw_xfer
sw_host_in:                             ; EMM -> host overlap
        ld      hl, PART_BASE
        ld      de, EMM_HOST_LO
        ld      a, EMM_SWAP_HI
        ld      bc, HOST_OVL_SIZE
        jp      sw_xfer
sw_vars_out:                            ; driver vars -> EMM
        ld      hl, OVL_VARS
        ld      de, EMM_VARS_LO
        ld      a, EMM_VARS_HI
        ld      bc, 160
        jp      sw_xfer
sw_vars_in:                             ; EMM -> driver vars
        ld      hl, OVL_VARS
        ld      de, EMM_VARS_LO
        ld      a, EMM_VARS_HI
        ld      bc, 160
        jp      sw_xfer

; sw_load_ovl: HL = 10-byte overlay file name.  Patches
; the base loader's name and loads the overlay at
; OVLBASE (its +0 init runs).  Carry = load failed.
sw_load_ovl:
        ld      de, name_ovl
        ld      bc, 10
        ldir
        jp      load_ovl

; ---- phase 1: front end -> host ----
; Entered from the vec-op service (driver overlay) with
; the gate stack saved in TR_GATE_SP and vec_op /
; vec_arg in the driver variable window.
sw_phase1:
        ld      sp, capstk + 512
        ld      a, (OVL_VARS + DV_VEC_OP)
        ld      (TR_OP), a
        ld      hl, (OVL_VARS + DV_VEC_ARG)
        ld      (TR_ARG), hl
        ; exec ops (1 fragment, 6 run) may run module
        ; code, which may reload SCMCORE and re-enter
        ; the gate: the whole SCMCORE zone (image,
        ; arenas, gate stack, bind table, context
        ; state) is saved and restored around them, so
        ; the front end's evaluation resumes byte-
        ; identically.  Other ops never touch the zone.
        ld      a, (TR_OP)
        cp      1
        jr      z, sw_exec
        cp      6
        jr      nz, sw_noexec
sw_exec:
        ld      a, 1
        jr      sw_setexec
sw_noexec:
        xor     a
sw_setexec:
        ld      (TR_EXEC), a
        xor     a
        ld      (sw_xdir), a            ; memory -> EMM
        call    sw_part_out
        ld      a, (TR_EXEC)
        or      a
        call    nz, sw_scm_out
        call    sw_vars_out
        ld      a, 1
        ld      (sw_xdir), a            ; EMM -> memory
        call    sw_host_in
        ld      hl, host_ovl_name
        call    sw_load_ovl
        jr      c, sw_load_fail
        ld      a, 1
        ld      (TR_OVL_OK), a
        ; install the host overlay's variable window
        ; and the range table (its init cleared both)
        ld      hl, VARSAVE
        ld      de, OVL_VARS
        ld      bc, 160
        ldir
        ld      hl, RNGSAVE
        ld      de, RANGETAB
        ld      bc, 160
        ldir
        ; call the VECTAB operation; it returns to the
        ; trampoline, which reloads this orchestrator
        ld      a, (TR_OP)
        ld      l, a
        ld      h, 0
        add     hl, hl
        ld      e, a
        ld      d, 0
        add     hl, de                  ; HL = op * 3
        ld      de, VECTAB
        add     hl, de
        push    hl
        pop     ix                      ; IX = op entry
        ld      hl, (TR_ARG)            ; HL = op argument
        ld      de, TRAMP_BASE
        push    de                      ; return address
        jp      (ix)
sw_load_fail:
        xor     a
        ld      (TR_OVL_OK), a
        ld      hl, 0
        ld      (TR_RES), hl
        ld      a, 1
        ld      (TR_CARRY), a
        jr      sw_phase2

; ---- phase 2: host -> front end ----
; Entered from the trampoline (or directly on a host
; overlay load failure).  TR_RES / TR_CARRY hold the
; operation result.
sw_phase2:
        ld      sp, capstk + 512
        ld      a, (TR_OVL_OK)
        or      a
        jr      z, sw_p2_novl
        ld      hl, OVL_VARS
        ld      de, VARSAVE
        ld      bc, 160
        ldir
        ld      hl, RANGETAB
        ld      de, RNGSAVE
        ld      bc, 160
        ldir
sw_p2_novl:
        ld      hl, drv_ovl_name
        call    sw_load_ovl
        jr      c, sw_dead
        ld      a, 1
        ld      (sw_xdir), a            ; EMM -> memory
        call    sw_vars_in
        call    sw_part_in
        ld      a, (TR_EXEC)
        or      a
        call    nz, sw_scm_in
        ld      hl, (TR_RES)
        ld      (OVL_VARS + DV_VEC_RES), hl
        ld      a, (TR_CARRY)
        ld      (OVL_VARS + DV_VEC_CARRY), a
        ld      hl, (OVL_VARS + DV_SAVED_IX)
        push    hl
        pop     ix
        ld      hl, (OVL_VARS + DV_SAVED_IY)
        push    hl
        pop     iy
        ld      sp, (TR_GATE_SP)
        ld      a, (TR_CARRY)
        ld      l, a
        ld      h, 0                    ; HL = status
        or      a                       ; carry clear
        ret
sw_dead:
        ; The driver overlay cannot be reloaded: the
        ; session cannot continue honestly.  Return to
        ; the shell exactly like the swap stub does.
        ld      sp, (saved_sp)
        ret

sw_xdir: db     0
sw_mem:  dw     0
ENDIF
