; lobody.inc - LO0: loop-device block route for the
; file layer (drive 4 = LO0:, B11).  Embedded by
; every consumer that resolves LO0: paths, the
; hdbody.inc shape: the binding record (looprec.inc)
; lives in work-page RAM, so no resident driver is
; needed and seat loads cannot kill the route.
; The bound file's contiguous extent is the volume:
; descriptor block 0, raw geometry like HD0:/RD0:.
;
; The including file defines, before the include:
;   LO_C_DREAD / LO_C_DWRITE / LO_C_RREAD /
;   LO_C_RWRITE   IOCS seat addresses (read/write
;                 seats 3 bytes apart, in that order)
;   LO_C_MINFO    MINFO seat (lo_check_vol)
;   DIRBUF        256-byte scratch (lo_check_vol)
; and must not also include looprec.inc (the record
; constants are defined here; useloop / cfio-lo keep
; using looprec.inc).  Define LO_NO_CHECKVOL to
; drop the fingerprint check (the caller then
; relies on a probe-side check; lo_rec_io still
; refuses unbound / read-only / out-of-range).
LOOPREC         equ     0e4d6h
LO_VER          equ     2
LO_FLAGS        equ     3
LO_DRV          equ     4
LO_START        equ     6
LO_SIZE         equ     10
LO_BLOCKS       equ     14
LO_FPRINT       equ     18
LO_VTOTAL       equ     20
LO_NAME         equ     22
LO_CURDRV       equ     0e904h          ; kernel cur_drv

; lo_bound2: carry clear when a live binding exists.
lo_bound2:
        ld      hl, (LOOPREC)
        ld      de, 04f4ch              ; "LO"
        or      a
        sbc     hl, de
        jr      nz, lob2_no
        ld      hl, (LOOPREC + LO_VER)  ; l = ver, h = flags
        ld      a, l
        dec     a
        jr      nz, lob2_no
        ld      a, h
        rra                             ; carry = bound,
        jr      nc, lob2_no             ; a bit0 = read-only
        or      a                       ; carry clear
        ret
lob2_no:
        scf
        ret

        IF      NOT DEFINED LO_NO_CHECKVOL
; lo_check_vol: MINFO the backing drive into DIRBUF
; and compare the bind-time fingerprint (the CFLO
; overlay rule): a swapped medium is refused.
; Carry = unbound / swapped / unreadable.
lo_check_vol:
        call    lo_bound2
        ret     c
        ld      a, (LOOPREC + LO_DRV)
        cp      3
        jr      nc, lob2_no             ; backing 0/1/2
        ld      hl, DIRBUF
        call    LO_C_MINFO
        ret     c
        ld      hl, (DIRBUF + 10)
        ld      de, (LOOPREC + LO_VTOTAL)
        or      a
        sbc     hl, de
        jr      nz, lob2_no
        ld      ix, DIRBUF
        ld      de, 0                   ; hash * 33 + byte
        ld      b, 16
lcv_lp:
        ld      a, (ix + 0)
        inc     ix
        ld      h, d
        ld      l, e
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, de
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl
        djnz    lcv_lp
        ex      de, hl
        ld      de, (LOOPREC + LO_FPRINT)
        or      a
        sbc     hl, de
        jr      nz, lob2_no
        or      a
        ret
        ENDIF

; lo_rec_io: a = 1 read / 2 write, de = block,
; hl = buffer.  Preserves bc/de/hl;
; carry + A =
; 1 no device / out of range, 4 read-only binding.
; The IOCS sector interfaces take a 16-bit record,
; so an extent past record 65535 is an I/O error
; (the CFLO overlay rule).
lo_rec_io:
        push    bc
        ld      (lo_rw2), a
        ld      a, (LO_CURDRV)
        ld      (lo_sav2), a
        ld      (lo_buf2), hl
        ld      (lo_blk2), de
        call    lo_bound2               ; a bit0 = RO
        jr      c, lo_err1
        and     1
        jr      z, lo_range
        ld      a, (lo_rw2)
        cp      2
        jr      z, lo_err4
lo_range:
        ; backing is FD/RD (USELOOP rule), so the
        ; extent start/total high halves are zero
        ld      hl, (LOOPREC + LO_BLOCKS)
        ld      de, (lo_blk2)
        or      a
        sbc     hl, de                  ; total - block
        jr      c, lo_err1              ; block past total
        jr      z, lo_err1              ; block = total
lo_rec:
        ld      hl, (LOOPREC + LO_START)
        add     hl, de                  ; de = block
        jr      c, lo_err1
        ex      de, hl                  ; de = record
        ld      a, (LOOPREC + LO_DRV)
        or      a
        jr      nz, lo_ram
        ld      hl, LO_C_DREAD
        jr      lo_call
lo_ram:
        cp      3
        jr      nc, lo_err1
        ld      (LO_CURDRV), a          ; a = backing drv
        ld      hl, LO_C_RREAD
lo_call:
        ld      a, (lo_rw2)
        dec     a
        jr      z, lo_go
        inc     hl                      ; write seat
        inc     hl
        inc     hl
lo_go:
        ld      (lo_call2), hl
        ld      hl, (lo_buf2)
        call    0                       ; IOCS seat (a jp)
lo_call2        equ     $ - 2
lo_done:
        push    af
        ld      a, (lo_sav2)
        ld      (LO_CURDRV), a
        pop     af
        ld      de, (lo_blk2)
        ld      hl, (lo_buf2)
        pop     bc
        ret
lo_err4:
        ld      a, 4
        jr      lo_err
lo_err1:
        ld      a, 1
lo_err:
        scf
        jr      lo_done
lo_rw2:         db      0
lo_sav2:        db      0
lo_buf2:        dw      0
lo_blk2:        dw      0
