; epadr.inc - IOCS 34 EPADR (nucleus stub, roadmap 121).
; ---------------------------------------------------------------
; The EMM pool driver is a boot-loaded resident module
; (TOSD file "EPOOL" at EP_DRVBASE = 0D000h, loaded by
; frontload.inc - the same pattern as the GTLEDIT seat).
; This stub returns the driver's service table address,
; cold-initialising the pool on the first call (through
; the driver's own init service). The seat is shared with
; the FS1 ver.1 layer (FS2MOD, spec 3.7.2) by eviction:
; when the seat does not hold EPOOL, EPADR reloads it
; from the FD first (clobbering NAMEBUF / fs state, like
; any module load). When the module cannot be loaded,
; EPADR is the defined failure (carry + A = 1), exactly
; like the reserved seat it replaces.
; ---------------------------------------------------------------

EP_VERSION      equ     1               ; must match emmpool.inc

i_epadr:
        push    bc
        push    de
        ld      hl, (ep_drvtab)
        ld      a, h
        or      l
        jr      z, epa_reload
        ld      a, (EP_DRVBASE)         ; seat evicted by the
        cp      EP_VERSION              ; FS1 ver.1 layer
        jr      z, epa_present          ; (FS2MOD, spec 3.7.2)?
epa_reload:
        ; Lazy (re)load from the FD: at boot FS2MOD takes
        ; the seat first, so EPOOL arrives on first use.
        ; Clobbers NAMEBUF and the fs layer state (like a
        ; module load); cur_drv is restored.
        ld      a, (cur_drv)
        push    af
        xor     a
        ld      (cur_drv), a
        call    epool_load
        pop     bc                      ; b = saved drive
        ld      a, b
        ld      (cur_drv), a
        jr      c, epa_absent
epa_present:
        ld      a, (EP_STATE)
        cp      'E'
        jr      nz, epa_init
        ld      a, (EP_STATE + 1)
        cp      'P'
        jr      z, epa_ok
epa_init:
        ld      hl, (ep_drvtab)
        ld      de, 4                   ; table + 4 = entry 1
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        xor     a                       ; mode 0: cold init
        call    epa_jp
        jr      c, epa_fail
epa_ok:
        ld      hl, (ep_drvtab)
        ld      a, EP_VERSION
        or      a
        pop     de
        pop     bc
        ret
epa_absent:
        ld      a, 1
        jr      epa_sc
epa_fail:
        ld      a, 1
epa_sc:
        pop     de
        pop     bc
        scf
        ret
epa_jp:
        jp      (hl)
