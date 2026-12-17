; cmd_pool.inc - shell command Z + the EMM pool name layer
; (shell front, roadmap 121). X1 classic only (EMMPOOL).
; ---------------------------------------------------------------
; The page driver is a resident module reached through
; IOCS 34 EPADR (the table address is cached in zp_tab;
; the front image is restored from the golden copy after
; every program, which resets the cache and the owner
; registration - both are re-established on demand, and
; user-start is idempotent by key).
;
; The name layer lives here, as a client of the driver:
; the ledger sits in work RAM at EP_NTAB (documented
; layout, spec 2.4) and name allocate/free/find are
; built from driver services 6/7 plus direct ledger
; access - the same pattern as the N command over the
; main-memory pool. Extents allocated by name carry the
; NAMED flag in their extent entry (patched directly,
; entry layout is documented too), so the driver's
; page/id free refuses them and the ledger cannot be
; orphaned by a page-level free.
;
;   Z              list the name ledger + free summary
;   Z name size    allocate 'size' 256-byte blocks under
;                  'name' (hex, like every shell number)
;   Z F name       free the named extent
; ---------------------------------------------------------------

; ep_tab: -> HL = pool service table (carry = no pool).
ep_tab:
        ld      hl, (zp_tab)
        ld      a, h
        or      l
        ret     nz                      ; cached
        call    C_EPADR
        ret     c
        ld      (zp_tab), hl
        or      a
        ret

; ep_ent: HL = table, A = service index -> HL = entry.
ep_ent:
        add     a, a
        ld      e, a
        ld      d, 0
        add     hl, de
        inc     hl
        inc     hl                      ; skip version/count
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ret

; zp_call: call the service whose address is in (zp_fn),
; with the caller's registers as the service defines.
; The entry goes through the stack so HL (the primary
; argument register) survives the jump.
zp_call:
        push    hl
        ld      hl, (zp_fn)
        ex      (sp), hl
        ret

; zp_svc: A = service index -> (zp_fn) set, HL = table.
; carry = no pool.
zp_svc:
        ld      (zp_svix), a
        call    ep_tab
        ret     c
        ld      hl, (zp_tab)
        ld      a, (zp_svix)
        call    ep_ent
        ld      (zp_fn), hl
        or      a
        ret

; zp_getown: -> A = the shell's pool owner byte
; (carry = no pool). Registers the key "SHEL" once.
zp_getown:
        ld      a, (zp_own)
        or      a
        ret     nz
        ld      a, 4                    ; service 4: user start
        call    zp_svc
        ret     c
        ld      hl, zp_key
        call    zp_call                 ; -> A = user slot
        ret     c
        inc     a                       ; owner = slot + 1
        ld      (zp_own), a
        or      a
        ret
zp_key:
        db      "SHEL"

; zp_nptrf: A = ledger slot -> HL = ledger entry.
zp_nptrf:
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl                  ; *4
        ld      e, l
        ld      d, h
        add     hl, hl
        add     hl, hl                  ; *16
        add     hl, de                  ; *20
        ld      de, EP_NTAB
        add     hl, de
        ret

; zp_xptrf: A = extent slot -> HL = extent entry.
zp_xptrf:
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl                  ; *4
        ld      e, l
        ld      d, h
        add     hl, hl                  ; *8
        add     hl, de                  ; *12
        ld      de, EP_XTAB
        add     hl, de
        ret

; ep_lfindf: find NAMEBUF in the ledger.
; -> carry clear: HL = entry, A = slot.
; -> carry set: not found; (zp_lempty) = first empty
; slot, or 0FFh when the ledger is full.
ep_lfindf:
        call    ep_tab                  ; force the cold
                                        ; init first: before
                                        ; it, the ledger area
                                        ; is all zero and slot
                                        ; 0 looks "empty" -
                                        ; an allocate would
                                        ; then overwrite the
                                        ; RAMDISK reservation
                                        ; entry the init just
                                        ; registered
        ret     c
        ld      a, 0ffh
        ld      (zp_lempty), a
        xor     a
        ld      (zp_lcur), a
        ld      b, EP_MAXLED
eplf_w:
        push    bc
        ld      a, (zp_lcur)
        call    zp_nptrf
        ld      a, (hl)
        or      a
        jr      z, eplf_e
        ld      de, NAMEBUF
        ld      b, 10
eplf_c:
        ld      a, (de)
        cp      (hl)
        jr      nz, eplf_n
        inc     hl
        inc     de
        djnz    eplf_c
        pop     bc
        ld      a, (zp_lcur)
        call    zp_nptrf                ; hl = entry
        ld      a, (zp_lcur)
        or      a
        ret
eplf_e:
        ld      a, (zp_lempty)
        cp      0ffh
        jr      nz, eplf_n
        ld      a, (zp_lcur)
        ld      (zp_lempty), a
eplf_n:
        pop     bc
        ld      a, (zp_lcur)
        inc     a
        ld      (zp_lcur), a
        djnz    eplf_w
        scf
        ret

cmd_pool:
        call    skip_sp
        ld      a, (hl)
        or      a
        jp      z, zp_list
        call    upcase
        cp      'F'
        jp      z, zp_fcmd
        call    parse_name              ; -> NAMEBUF
        jp      c, err_exit
        call    skip_sp
        call    parse_hex               ; de = size (blocks)
        jp      c, err_exit
        ld      (zp_size), de
        call    zp_name_alloc
        jr      nc, zp_alloc_ok
        cp      1
        jp      z, zp_noemm
        jp      zp_err
zp_alloc_ok:
        ; report
        ld      hl, msg_zat
        call    C_PRTMSG
        ld      hl, (zp_head)
        call    C_HEX16
        call    C_CRLF
        jp      shell_loop
; zp_name_alloc: NAMEBUF + (zp_size) blocks -> named
; extent, (zp_head) = head page. Carry + A = pool error
; code (1 no pool, 4 ledger/pool full, 5 dup). Shared by
; Z and the I numeric big form (2026-12-17).
zp_name_alloc:
        call    ep_lfindf
        jr      c, zpna_free
        ld      a, 5
        scf
        ret
zpna_free:
        ld      a, (zp_lempty)
        cp      0ffh
        jr      nz, zpna_slot
        ld      a, 4
        scf
        ret
zpna_slot:
        ld      (zp_lslot), a
        call    zp_getown
        jr      nc, zpna_own
        ld      a, 1
        scf
        ret                             ; no pool
zpna_own:
        ; pages = ceil(size / 16)
        ld      hl, (zp_size)
        ld      a, l
        and     0fh
        ld      (zp_tmp), a
        ld      b, 4
zp_pg:
        srl     h
        rr      l
        djnz    zp_pg
        ld      a, (zp_tmp)
        or      a
        jr      z, zp_pg2
        inc     hl
zp_pg2:
        ld      (zp_pages), hl
        ld      a, 6                    ; service 6: allocate
        call    zp_svc
        jr      nc, zpna_svc
        ld      a, 1
        scf
        ret
zpna_svc:
        ld      hl, (zp_pages)
        ld      a, (zp_own)
        ld      c, 0
        call    zp_call                 ; -> HL page, DE id
        ret     c
        ld      (zp_head), hl
        ; write the ledger entry
        ld      a, (zp_lslot)
        call    zp_nptrf
        ex      de, hl                  ; de = entry
        ld      hl, NAMEBUF
        ld      bc, 10
        ldir                            ; name
        ld      hl, NAMEBUF
        ld      bc, 4
        ldir                            ; key = name[0..3]
        ld      hl, (zp_head)
        ex      de, hl                  ; hl = entry + 14
        ld      (hl), e                 ; head page
        inc     hl
        ld      (hl), d
        inc     hl
        ld      a, (zp_size)
        ld      (hl), a                 ; size (blocks)
        inc     hl
        ld      a, (zp_size + 1)
        ld      (hl), a
        inc     hl
        xor     a
        ld      (hl), a                 ; flags: not reserved
        inc     hl                      ; +19 extent slot
        push    hl
        call    zp_xfind                ; A = extent slot
        pop     hl
        ld      (hl), a
        ld      (zp_xslot), a
        ; patch the extent entry: NAMED + ledger index
        call    zp_xptrf
        ld      de, 5
        add     hl, de                  ; +5 flags
        ld      a, (hl)
        or      04h                     ; EPF_NAMED
        ld      (hl), a
        ld      de, 3
        add     hl, de                  ; +8 ledger index
        ld      a, (zp_lslot)
        ld      (hl), a
        or      a
        ret

; zp_xfind: extent entry whose start == (zp_head)
; -> A = slot (the extent exists: it was just made).
zp_xfind:
        xor     a
        ld      b, EP_MAXEXT
zpxf_w:
        push    af
        push    bc
        call    zp_xptrf
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (zp_head)
        or      a
        sbc     hl, de
        jr      z, zpxf_hit
        pop     bc
        pop     af
        inc     a
        djnz    zpxf_w
        ld      a, 0ffh                 ; cannot happen
        ret
zpxf_hit:
        pop     bc
        pop     af
        ret

zp_fcmd:
        inc     hl
        call    skip_sp
        call    parse_name
        jp      c, err_exit
        call    zp_name_free
        jr      nc, zp_free_ok
        cp      1
        jp      z, zp_noemm
        jp      zp_err
zp_free_ok:
        jp      shell_loop
; zp_name_free: NAMEBUF -> free the named extent.
; Carry + A = pool error code (1/6/7/...). Shared by Z F
; and the I form switch (2026-12-17).
zp_name_free:
        call    ep_lfindf
        jr      nc, zpnf_found
        ld      a, 6
        scf
        ret
zpnf_found:
        ld      (zp_lent), hl
        ld      de, 18
        add     hl, de                  ; +18 flags
        ld      a, (hl)
        bit     0, a
        jr      z, zpnf_go
        ld      a, 7
        scf
        ret                             ; reserved name
zpnf_go:
        inc     hl
        ld      a, (hl)                 ; +19 extent slot
        ld      (zp_xslot), a
        ld      hl, (zp_lent)
        ld      de, 14
        add     hl, de                  ; +14 head page
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (zp_head), de
        ; clear NAMED in the extent entry first
        ld      a, (zp_xslot)
        call    zp_xptrf
        ld      de, 5
        add     hl, de
        ld      a, (hl)
        and     0fbh                    ; ~EPF_NAMED
        ld      (hl), a
        ; service 7: free by page
        ld      a, 7
        call    zp_svc
        jr      nc, zpnf_svc
        ld      a, 1
        scf
        ret
zpnf_svc:
        xor     a                       ; mode 0: by page
        ld      hl, (zp_head)
        call    zp_call
        ret     c
        ld      hl, (zp_lent)
        ld      (hl), 0                 ; clear the name
        or      a
        ret

zp_list:
        ld      a, 2                    ; service 2: report
        call    zp_svc
        jp      c, zp_noemm
        call    zp_call                 ; HL free, BC largest
        jp      c, zp_noemm
        ld      (zp_rfree), hl
        ld      h, b
        ld      l, c
        ld      (zp_rlarg), hl
        ld      hl, EP_NTAB
        ld      (zp_tmp), hl            ; walk pointer
        ld      b, EP_MAXLED
zp_w:
        push    bc
        ld      hl, (zp_tmp)
        ld      a, (hl)
        or      a
        jr      z, zp_wn                ; empty entry
        ld      b, 10                   ; print the name
zp_nc:
        ld      a, (hl)
        push    bc
        push    hl
        call    C_CONOUT
        pop     hl
        pop     bc
        inc     hl
        djnz    zp_nc
        ld      a, ' '
        call    C_CONOUT
        ld      hl, (zp_tmp)
        ld      de, 14
        add     hl, de                  ; +14 head page
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        call    C_HEX16
        ld      a, ' '
        call    C_CONOUT
        ld      hl, (zp_tmp)
        ld      de, 16
        add     hl, de                  ; +16 size (blocks)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        call    C_HEX16
        call    C_CRLF
zp_wn:
        ld      hl, (zp_tmp)
        ld      de, 20
        add     hl, de
        ld      (zp_tmp), hl
        pop     bc
        djnz    zp_w
        ld      hl, msg_zfree
        call    C_PRTMSG
        ld      hl, (zp_rfree)
        call    C_HEX16
        ld      hl, msg_zlarg
        call    C_PRTMSG
        ld      hl, (zp_rlarg)
        call    C_HEX16
        call    C_CRLF
        jp      shell_loop

zp_dup:
        ld      hl, msg_zdup
        jr      zp_ep
zp_full:
        ld      a, 4
        jr      zp_err2
zp_nf6:
        ld      a, 6
        jr      zp_err2
zp_rsv7:
        ld      a, 7
zp_err2:
        ; fall into zp_err with the code in A
zp_err:                                 ; A = pool error code
        cp      3
        jr      z, zp_e3
        cp      4
        jr      z, zp_e3
        cp      5
        jr      z, zp_e5
        cp      6
        jr      z, zp_e6
        cp      7
        jr      z, zp_e7
        jp      err_exit
zp_e3:
        ld      hl, msg_zfull
        jr      zp_ep
zp_e5:
        ld      hl, msg_zdup
        jr      zp_ep
zp_e6:
        ld      hl, msg_znf
        jr      zp_ep
zp_e7:
        ld      hl, msg_zrsv
zp_ep:
        call    C_PRTMSG
        jp      shell_loop
zp_noemm:
        ld      hl, msg_znoemm
        call    C_PRTMSG
        jp      shell_loop

msg_zat:
        db      "AT PAGE ", 0
msg_zfree:
        db      "FREE ", 0
msg_zlarg:
        db      " LARGEST ", 0
msg_zfull:
        db      "POOL FULL", 13, 10, 0
msg_zdup:
        db      "DUP NAME", 13, 10, 0
msg_znf:
        db      "NOT FOUND", 13, 10, 0
msg_zrsv:
        db      "RESERVED", 13, 10, 0
msg_znoemm:
        db      "NO EMM POOL", 13, 10, 0

zp_tab:
        dw      0                       ; cached EPADR table
zp_fn:
        dw      0                       ; service entry staging
zp_svix:
        db      0
zp_own:
        db      0                       ; shell owner byte
zp_size:
        dw      0
zp_pages:
        dw      0
zp_head:
        dw      0
zp_tmp:
        dw      0
zp_oldbase:
        dw      0                       ; (cmd_media I name form)
zp_rfree:
        dw      0
zp_rlarg:
        dw      0
zp_lempty:
        db      0
zp_lcur:
        db      0
zp_lslot:
        db      0
zp_lent:
        dw      0
zp_xslot:
        db      0
