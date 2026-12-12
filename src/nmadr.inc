; nmadr.inc - IOCS 35 NMADR (nucleus stub, roadmap 140).
; ---------------------------------------------------------------
; Returns the name-reference service table address (the
; ARGADR / EPADR pattern): HL = table, A = table version,
; carry clear. The body lives in the EPOOL resident module
; (nmpool.inc) right behind the EPADR table, so this stub
; is only the EPADR absence / cold-init check plus the
; fixed table offset (NM_TAB_OFF, machine_x1.inc; the
; NAMEPOOL build section verifies it from the listing).
; When the module was not loaded, NMADR is the defined
; failure (carry + A = 1), exactly like the reserved seat
; it replaces, and the caller degrades explicitly.
; BC / DE preserved (as i_epadr).
; ---------------------------------------------------------------

NM_VERSION      equ     1               ; must match nmpool.inc

i_nmadr:
        call    i_epadr                 ; hl = ep_table, or
        ret     c                       ; carry + A = 1 absent
        ld      de, NM_TAB_OFF
        add     hl, de                  ; hl = nm_table
        ld      a, NM_VERSION
        or      a                       ; carry clear
        ret
