; epadr.inc - IOCS 34 EPADR (nucleus stub, roadmap 121).
; ---------------------------------------------------------------
; The EMM pool driver is a boot-loaded resident module
; (TOSD file "EPOOL" at EP_DRVBASE = 0D000h, loaded by
; frontload.inc - the same pattern as the GTLEDIT seat).
; This stub returns the driver's service table address,
; cold-initialising the pool on the first call (through
; the driver's own init service). When the module was
; not loaded, EPADR is the defined failure (carry +
; A = 1), exactly like the reserved seat it replaces.
; ---------------------------------------------------------------

EP_VERSION      equ     1               ; must match emmpool.inc

i_epadr:
        push    bc
        push    de
        ld      hl, (ep_drvtab)
        ld      a, h
        or      l
        jr      z, epa_absent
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
