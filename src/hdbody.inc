; hdbody.inc - embedded SASI HDD driver body
; (spec 2.17), the same code HDDRV installs as a
; pool resident, assembled directly into file-layer
; consumers.  Why embedded: the pool resident at
; 0x9200 is destroyed by any 0x9000-seat load
; (PATHRUN on every TISH external exec, CFIO,
; SCMCORE), and the NMADR name service lives in
; EPOOL at 0xD000, which FSMOD module loads evict.
; A file layer that resolves the resident therefore
; crashes or fails exactly on the normal exec path
; (measured 2026-12-23: HDDRV INFO after TISH exec
; says NO HDDRV; DIR HD0:/ reset).  Embedding the
; embedded body makes HD0: work with only the image
; attached (XMIL_HDD_IMAGE), no install step.
; Entry hb_iface: A = function (0 info -> HL =
; capacity capped 65535, 1 read / 2 write DE =
; block HL = buffer, 3 probe, 4 info32 -> HL =
; capacity low / DE = high, 5 read32 / 6 write32
; DE = block low, BC = block high, HL = buffer;
; functions 3-6 were missing until 2026-12-30
; (B39): .CFHDOVL called info32/read32/write32
; on this embedded body and always got error 5,
; so /DEV/HD0 never opened.  The wide surface
; (3-6) is assembled only when the includer
; defines HB_WIDE (.CFHDOVL does): the FS2 module
; seat (3968) has no room for it and the file
; layer needs only 0-2.  Read/write preserve
; BC/DE/HL;
; errors carry + A (1 no device, 2 range, 3
; timeout, 4 check condition, 5 unknown function).
; Same contract as hddlib.inc.  The including
; program must not define hb_* labels.

hb_body:
        ds      10                      ; +0..9 CDB scratch
        dw      0                       ; +10 buffer ptr
        db      0                       ; +12 length code
        db      0                       ; +13 direction
        db      0                       ; +14 last status

; Interface entry: hddlib.inc contract (fn 0-2).
hb_iface:
        push    ix
        push    af
        push    bc
        push    de
        push    hl
hbp1:    call    hb_self
hb_self:
        pop     hl
        ld      de, 65536 - (hb_self - hb_body)
        add     hl, de
        push    hl
        pop     ix                      ; ix = body base
        pop     hl
        pop     de
        pop     bc
        pop     af
        or      a
        jr      z, hb_fn_info
        dec     a
        IF      DEFINED HB_WIDE
        jp      z, hb_fn_read
        ELSE
        jr      z, hb_fn_read
        ENDIF
        dec     a
        IF      DEFINED HB_WIDE
        jp      z, hb_fn_write
        ELSE
        jr      z, hb_fn_write
        ENDIF
        IF      DEFINED HB_WIDE
        sub     1                       ; a = fn - 3 (after two dec)
        jp      z, hb_fn_probe
        dec     a
        jp      z, hb_fn_info32
        dec     a
        jp      z, hb_fn_read32
        dec     a
        jp      z, hb_fn_write32
        ENDIF
        ld      a, 5
        jr      hb_if_err
hb_if_ok:
        xor     a
        pop     ix
        ret
hb_if_err:
        scf
        pop     ix
        ret

; hb_cap_query: READ CAPACITY; reply (last LBA
; BE32, block size BE32) lands in the CDB area.
; Carry + A on error.  Destroys AF/BC/DE/HL.
hb_cap_query:
        ld      (ix + 0), 025h          ; READ CAPACITY
        ld      b, 9
        push    ix
        pop     hl
        inc     hl
hb_info_zero:
        ld      (hl), 0
        inc     hl
        djnz    hb_info_zero
        push    ix
        pop     hl                      ; reply into CDB area
        ld      (ix + 10), l
        ld      (ix + 11), h
        ld      (ix + 12), 2            ; 8-byte phase
        ld      (ix + 13), 1            ; target -> initiator
        jp      hb_txn

; info: HL = capacity capped at 65535.
; Preserves BC/DE.  READ CAPACITY each call (no
; cache: the embedded body is trimmed; range
; rejection on read/write is the device's CHECK
; CONDITION, error 4, not the resident's 2).
hb_fn_info:
        push    bc
        push    de
        call    hb_cap_query
        jr      c, hb_info_err
        ld      a, (ix + 0)
        or      (ix + 1)
        jr      nz, hb_info_cap
        ld      h, (ix + 2)
        ld      l, (ix + 3)
        inc     hl                      ; last LBA + 1
        ld      a, h
        or      l
        jr      nz, hb_info_done
hb_info_cap:
        ld      hl, 0ffffh
hb_info_done:
        pop     de
        pop     bc
        jr      hb_if_ok
hb_info_err:
        pop     de
        pop     bc
        jr      hb_if_err

        IF      DEFINED HB_WIDE
; info32: HL = capacity low, DE = high. BC kept.
hb_fn_info32:
        push    bc
        call    hb_cap_query
        jr      c, hb_info32_err
        ld      h, (ix + 2)
        ld      l, (ix + 3)
        ld      d, (ix + 0)
        ld      e, (ix + 1)
        inc     hl                      ; last LBA + 1
        ld      a, h
        or      l
        jr      nz, hb_info32_done
        inc     de
hb_info32_done:
        pop     bc
        jp      hb_if_ok
hb_info32_err:
        pop     bc
        jp      hb_if_err

; probe: TEST UNIT READY. Preserves BC/DE/HL.
hb_fn_probe:
        push    bc
        push    de
        push    hl
        ld      (ix + 0), 0             ; opcode 00
        ld      b, 5
        push    ix
        pop     hl
        inc     hl
hb_probe_zero:
        ld      (hl), 0
        inc     hl
        djnz    hb_probe_zero
        ld      (ix + 12), 0            ; no data phase
        call    hb_txn
        jr      c, hb_probe_err
        pop     hl
        pop     de
        pop     bc
        jp      hb_if_ok
hb_probe_err:
        pop     hl
        pop     de
        pop     bc
        jp      hb_if_err
        ENDIF

hb_fn_read:
        ld      a, 008h                 ; READ
        ld      (ix + 13), 1            ; target -> initiator
        jr      hb_fn_rw
hb_fn_write:
        ld      a, 00ah                 ; WRITE
        ld      (ix + 13), 0            ; initiator -> target
hb_fn_rw:
        ld      (ix + 0), a             ; CDB opcode
        push    bc
        push    de
        push    hl
        ; CDB: op, 0, block hi, block lo, 1, 0
        ld      (ix + 1), 0
        ld      (ix + 2), d
        ld      (ix + 3), e
        ld      (ix + 4), 1
        ld      (ix + 5), 0
        pop     hl                      ; buffer
        push    hl
        ld      (ix + 10), l
        ld      (ix + 11), h
        ld      (ix + 12), 1            ; 256-byte phase
        call    hb_txn
        jr      c, hb_rw_err
        pop     hl
        pop     de
        pop     bc
        jp      hb_if_ok
hb_rw_err:
        pop     hl
        pop     de
        pop     bc
        jp      hb_if_err

        IF      DEFINED HB_WIDE
; read32/write32: DE = block low, BC = block
; high (SASI LBA is 21 bits: CDB byte 1 holds
; block bits 16-20), HL = buffer.  Preserves
; BC/DE/HL; range rejection is the device's
; CHECK CONDITION, as with read/write.
hb_fn_read32:
        ld      a, 008h                 ; READ
        ld      (ix + 13), 1            ; target -> initiator
        jr      hb_fn_rw32
hb_fn_write32:
        ld      a, 00ah                 ; WRITE
        ld      (ix + 13), 0            ; initiator -> target
hb_fn_rw32:
        ld      (ix + 0), a             ; CDB opcode
        ld      a, c
        and     01fh                    ; LBA[20:16]
        ld      (ix + 1), a
        ld      (ix + 2), d
        ld      (ix + 3), e
        ld      (ix + 4), 1
        ld      (ix + 5), 0
        push    bc
        push    de
        push    hl
        ld      (ix + 10), l
        ld      (ix + 11), h
        ld      (ix + 12), 1            ; 256-byte phase
        call    hb_txn
        jr      c, hb_rw_err
        pop     hl
        pop     de
        pop     bc
        jp      hb_if_ok
        ENDIF

; hb_txn: one SASI transaction. CDB at +0, length
; code +12 (0 none, 1 = 256 bytes, 2 = 8 bytes),
; direction +13, buffer +10. Destroys AF/BC/DE/HL.
; Carry + A: 1 no device, 3 timeout, 4 CHECK
; CONDITION (status byte at +7).
hb_txn:
        ld      bc, 00e01h
        in      a, (c)
        bit     5, a                    ; PRESENT
        jr      nz, hb_txn_sel
        ld      a, 1
        scf
        ret
hb_txn_sel:
        ld      de, 00200h              ; wait BSY = 0
        call    hb_wait
        jp      c, hb_txn_timeout
        ld      bc, 00e02h
        ld      a, 1                    ; SEL
        out     (c), a
        ld      de, 01d05h              ; REQ+C/D, I/O=MSG=0
hbp8:    call    hb_wait
hbp19:   jp      c, hb_txn_timeout
        ; send CDB (6 bytes, 10 for READ CAPACITY)
        ld      a, (ix + 0)
        cp      025h
        ld      b, 6
        jr      nz, hb_txn_cdb
        ld      b, 10
hb_txn_cdb:
        push    ix
        pop     hl                      ; hl = CDB
hb_txn_cdb_lp:
        push    bc
        push    hl
        call    hb_wait_req
        jr      c, hb_txn_to2
        pop     hl
        ld      a, (hl)
        inc     hl
        ld      bc, 00e00h
        out     (c), a
        pop     bc
        djnz    hb_txn_cdb_lp
        ; data phase (length code 0 none, 1 = 256
        ; bytes, 2 = 8 bytes)
        IF      DEFINED HB_WIDE
        ld      a, (ix + 12)
        or      a
        jr      z, hb_txn_status
        ENDIF
        ld      de, 00501h              ; REQ, C/D = 0
hbp10:   call    hb_wait
hbp20:   jr      c, hb_txn_timeout
        ld      l, (ix + 10)
        ld      h, (ix + 11)            ; hl = buffer
        ld      a, (ix + 12)
        cp      2
        ld      b, 0                     ; 256 bytes
        jr      nz, hb_txn_data
        ld      b, 8
hb_txn_data:
        push    bc
        push    hl
        call    hb_wait_req
        jr      c, hb_txn_to2
        pop     hl
        ld      a, (ix + 13)
        or      a
        jr      z, hb_txn_out
        ld      bc, 00e00h
        in      a, (c)
        ld      (hl), a
        jr      hb_txn_next
hb_txn_out:
        ld      a, (hl)
        ld      bc, 00e00h
        out     (c), a
hb_txn_next:
        inc     hl
        pop     bc
        djnz    hb_txn_data
hb_txn_status:
        ld      de, 01d0dh              ; REQ+C/D+I/O, MSG=0
hbp12:   call    hb_wait
hbp21:   jr      c, hb_txn_timeout
        ld      bc, 00e00h
        in      a, (c)
        ld      (ix + 14), a             ; status byte
        ld      d, 01dh                 ; message phase
        ld      e, 01dh
hbp13:   call    hb_wait
hbp22:   jr      c, hb_txn_timeout
        ld      bc, 00e00h
        in      a, (c)                  ; message byte, discard
        ld      a, (ix + 14)
        or      a
        ret     z                       ; a = 0, carry clear
        ld      a, 4
        scf
        ret
hb_txn_to2:
        pop     hl
        pop     bc
hb_txn_timeout:
        ld      bc, 00e02h
        ld      a, 2                    ; bus reset
        out     (c), a
        ld      a, 3
        scf
        ret

hb_wait_req:
        ld      d, 001h                 ; wait REQ
        ld      e, 001h
; hb_wait: D = status mask, E = wanted value.
; Destroys AF/BC/HL. Carry set on timeout.
hb_wait:
        ld      hl, 0
hb_wait_lp:
        ld      bc, 00e01h
        in      a, (c)
        and     d
        cp      e
        ret     z                       ; carry clear
        dec     hl
        ld      a, h
        or      l
        jr      nz, hb_wait_lp
        scf
        ret
