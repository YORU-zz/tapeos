; minfo.inc - IOCS MINFO (31): device descriptor query
; (spec 3.6, roadmap 79). Shared by all machines; include
; after the media IOCS (needs i_dread / i_rread, which
; preserve hl, and rd_blocks) and after data_*.inc's
; dir_magic. Machine constants DATAREC0 / MAXREC apply.
;
;   in:  a = drive (0 = FD, 1 = RAMDISK), hl = buffer (256 B)
;   out: the directory sector is read into the buffer and the
;        header (+0..15) is completed in place to the
;        effective descriptor: a descriptor disk (+4 >= 2,
;        invariants sane) keeps its stored fields; a legacy
;        disk gets +8..15 filled with the drive's
;        conventional values (data start / total / no free
;        index / no flags). carry = error (bad drive, read
;        error, RAMDISK not configured, no "TOSD" magic,
;        broken descriptor invariants).
;   bc / de / hl preserved. Read-only: never writes.
; The drive number is kept in b throughout.

i_minfo:
        push    bc
        push    de
        push    hl
        ld      b, a                    ; b = drive
        ld      de, 32                  ; FD directory record
        or      a
        jr      z, mn_rd
        cp      1
        jr      nz, mn_fail
        ld      de, 0                   ; RAMDISK block 0
        call    i_rread
        jr      mn_got
mn_rd:
        call    i_dread
mn_got:
        jr      c, mn_fail
        ld      de, dir_magic           ; "TOSD"
        ld      c, 4
mn_mg:
        ld      a, (de)
        cp      (hl)
        jr      nz, mn_fail
        inc     de
        inc     hl
        dec     c
        jr      nz, mn_mg
        ; hl = buffer + 4: descriptor generation
        ld      a, (hl)
        cp      2
        jr      nc, mn_desc             ; +4 >= 2: descriptor
        ; fall through: legacy disk

; legacy disk: fill +8..15 with conventional values
mn_legacy:
        inc     hl
        inc     hl
        inc     hl
        inc     hl                      ; hl -> +8
        ld      a, b
        or      a
        jr      z, mn_lfd
        ld      de, 1                   ; RAMDISK data start
        ld      bc, (rd_blocks)         ; total = RINIT value
        jr      mn_lst
mn_lfd:
        ld      de, DATAREC0            ; FD data start (48)
        ld      bc, MAXREC              ; FD total (1280)
mn_lst:
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      (hl), c
        inc     hl
        ld      (hl), b
        inc     hl
        xor     a
        ld      b, 4
mn_lz:
        ld      (hl), a                 ; +12..15 = 0
        inc     hl
        djnz    mn_lz
        jr      mn_ok
mn_fail:
        scf
        jr      mn_pop
mn_ok:
        or      a
mn_pop:
        pop     hl
        pop     de
        pop     bc
        ret

; descriptor disk: validate the invariants (spec 3.6)
mn_desc:
        ld      a, b
        or      a
        ld      de, 33                  ; FD: directory end
        jr      z, mn_dm
        ld      de, 1                   ; RAMDISK: dir end
mn_dm:
        ld      (mn_min), de
        inc     hl
        inc     hl
        inc     hl
        inc     hl                      ; hl -> +8
        ld      de, mn_ds
        ld      bc, 6
        ldir                            ; ds / total / pos
        ld      hl, (mn_ds)
        ld      de, (mn_min)
        or      a
        sbc     hl, de
        jr      c, mn_fail              ; data start < dir end
        ld      hl, (mn_ds)
        ld      de, (mn_tot)
        or      a
        sbc     hl, de
        jr      nc, mn_fail             ; total <= data start
        ld      hl, (mn_pos)
        ld      a, h
        or      l
        jr      z, mn_ok                ; no free index: fine
        ld      de, (mn_min)
        or      a
        sbc     hl, de
        jr      c, mn_fail              ; index pos < dir end
        ld      hl, (mn_pos)
        ld      de, (mn_tot)
        or      a
        sbc     hl, de
        jr      nc, mn_fail             ; index pos >= total
        jr      mn_ok

mn_ds:
        dw      0
mn_tot:
        dw      0
mn_pos:
        dw      0
mn_min:
        dw      0
