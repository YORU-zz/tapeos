; extracted overlay section (segment-backed, seat 0xefa0)
; swap_in / swap_out: arenas <-> extent, CFIO in.
swap_in:
        ld      hl, 09000h
        ld      de, 02b00h
        ld      bc, 04000h
        call    emm_write
        ld      hl, 09000h
        ld      de, 0
        ld      bc, 02b00h
        jp      emm_read
swap_out:
        ld      hl, 09000h
        ld      de, 02b00h
        ld      bc, 04000h
        jp      emm_read

; cfio_usable: carry set unless foreign access can run
; (ready, and the current drive is the FD).
cfio_usable:
        ld      a, (cfio_ready)
        or      a
        jr      z, cfu_no
        ld      a, (CUR_DRV)
        or      a
        ret     z
cfu_no:
        scf
        ret

; foreign_kind: a = fmt_kind of the FD medium, or 0 when
; foreign access is unusable / unreadable.  Read-only.
foreign_kind:
        call    cfio_usable
        jr      c, fk_none
        call    swap_in
        call    09013h                  ; cf_detect
        jr      c, fk_fail
        ld      a, l
        push    af
        call    swap_out
        pop     af
        ret
fk_fail:
        call    swap_out
fk_none:
        xor     a
        ret

; name_to_cfio: hl = STR value -> cfio_name text.
; carry = empty / over 63 bytes.
name_to_cfio:
        call    need_str
        push    hl
        call    str_obj_addr
        ld      (nfs_addr), hl
        pop     hl
        call    str_obj_len
        ld      a, h
        or      a
        jr      nz, ntc_bad
        ld      a, l
        dec     a
        cp      63
        jr      nc, ntc_bad              ; length not 1..63
        inc     a
        ld      b, a
        ld      hl, (nfs_addr)
        ld      de, cfio_name
ntc_cp:
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        djnz    ntc_cp
        xor     a
        ld      (de), a
        ret
ntc_bad:
        scf
        ret

; foreign_read: cfio_name + (cfio_cap) -> staging +
; (cfio_len).  carry = failure / over cap.  The kind
; must be foreign: a TOSD medium is the native layer's
; business and is refused here, so fallback can never
; change native semantics.
foreign_read:
        call    cfio_usable
        ret     c
        call    swap_in
        call    09013h                  ; cf_detect
        jr      c, fr_fail
        ld      a, l
        cp      3
        jr      z, fr_go
        cp      5
        jr      z, fr_go
        cp      6
        jr      nz, fr_fail
fr_go:
        ld      hl, cfio_name
        ld      a, 'r'
        call    09004h                  ; cf_open
        jr      c, fr_fail
        ld      de, CFIO_STAGE
        call    emm_seek                ; staging stream
        ld      hl, 0
        ld      (cfio_len), hl
fr_l:
        call    0900ah                  ; cf_getc
        ld      a, h
        and     l
        inc     a
        jr      z, fr_eof               ; HL = -1
        push    hl
        ld      hl, (cfio_len)
        ld      de, (cfio_cap)
        or      a
        sbc     hl, de
        pop     hl
        jr      nc, fr_big              ; over cap
        ld      a, l
        ld      bc, 00d03h
        out     (c), a
        ld      hl, (cfio_len)
        inc     hl
        ld      (cfio_len), hl
        jr      fr_l
fr_eof:
        call    09007h                  ; cf_close
        call    swap_out
        or      a
        ret
fr_big:
        call    09007h
fr_fail:
        call    swap_out
        scf
        ret

; foreign_exists: cfio_name -> carry clear if present
; on a foreign medium.
foreign_exists:
        ld      hl, 0
        ld      (cfio_cap), hl
        ; read with cap 0 succeeds only for an empty file;
        ; probe by open instead:
        call    cfio_usable
        ret     c
        call    swap_in
        call    09013h
        jr      c, fr_fail
        ld      a, l
        cp      3
        jr      z, fe_go
        cp      5
        jr      z, fe_go
        cp      6
        jr      nz, fr_fail
fe_go:
        ld      hl, cfio_name
        ld      a, 'r'
        call    09004h
        jr      c, fr_fail
        call    09007h
        call    swap_out
        or      a
        ret

; foreign_write: cfio_name + staging text (cfio_len).
; The caller has already confirmed a foreign kind.
foreign_write:
        call    swap_in
        ld      hl, cfio_name
        ld      a, 'w'
        call    09004h                  ; cf_open (CP/M gate)
        jr      c, fr_fail
        ld      de, CFIO_STAGE
        call    emm_seek
        ld      hl, (cfio_len)
        ld      (cfio_rem), hl
fw_l:
        ld      hl, (cfio_rem)
        ld      a, h
        or      l
        jr      z, fw_done
        dec     hl
        ld      (cfio_rem), hl
        ld      bc, 00d03h
        in      a, (c)
        call    0900dh                  ; cf_putc
        jr      c, fw_err
        jr      fw_l
fw_done:
        call    09007h                  ; cf_close
        jr      c, fr_fail
        call    swap_out
        or      a
        ret
fw_err:
        call    09007h
        jp      fr_fail

; foreign_loadbuf: hl = STR name, de = cap ->
; tscm_loadbuf + (tscm_filelen).  carry = failure.
foreign_loadbuf:
        ld      (cfio_cap), de
        call    name_to_cfio
        ret     c
        call    foreign_read
        ret     c
        ld      hl, (cfio_len)
        ld      (tscm_filelen), hl
        ld      hl, tscm_loadbuf
        ld      de, CFIO_STAGE
        ld      bc, (cfio_len)
        jp      emm_read

